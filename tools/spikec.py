#!/usr/bin/env python3
"""Deterministic .spike compiler. Emits C++ source/header + scoped CSS."""
import argparse
from dataclasses import dataclass, field
from html.parser import HTMLParser
from pathlib import Path
import json
import re
import sys

BLOCK = re.compile(r'<(template|script|style)\b([^>]*)>(.*?)</\1\s*>', re.S | re.I)
ATTR = re.compile(r'([\w-]+)\s*=\s*["\']([^"\']*)["\']')
NAME = re.compile(r'^[A-Za-z_]\w*$')
QUALIFIED = re.compile(r'^[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*$')
BINDING = re.compile(r'\{\{\s*([A-Za-z_]\w*)\s*\}\}')


class CompileError(ValueError):
    pass


@dataclass
class Node:
    tag: str
    attrs: dict = field(default_factory=dict)
    children: list = field(default_factory=list)
    text: str = ''


class TemplateParser(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.roots = []
        self.stack = []

    def handle_starttag(self, tag, attrs):
        node = Node(tag, dict(attrs))
        (self.stack[-1].children if self.stack else self.roots).append(node)
        self.stack.append(node)

    def handle_startendtag(self, tag, attrs):
        node = Node(tag, dict(attrs))
        (self.stack[-1].children if self.stack else self.roots).append(node)

    def handle_endtag(self, tag):
        if not self.stack or self.stack[-1].tag != tag:
            raise CompileError(f'unexpected closing tag </{tag}>')
        self.stack.pop()

    def handle_data(self, data):
        if self.stack:
            self.stack[-1].children.append(Node('#text', text=data))
        elif data.strip():
            raise CompileError('text outside template root')


def haml_to_html(text):
    """Small, explicitly bounded Haml-shaped structural syntax; not arbitrary Haml Ruby."""
    output, stack = [], []
    for lineno, line in enumerate(text.splitlines(), 1):
        if not line.strip() or line.lstrip().startswith('-#'):
            continue
        indent = len(line) - len(line.lstrip(' '))
        if indent % 2:
            raise CompileError(f'haml:{lineno}: indentation must use multiples of two spaces')
        depth = indent // 2
        if depth > len(stack):
            raise CompileError(f'haml:{lineno}: invalid indentation jump')
        while len(stack) > depth:
            output.append(f'</{stack.pop()}>')
        body = line.strip()
        match = re.fullmatch(r'%([a-zA-Z][\w-]*)((?:[.#][\w-]+)*)(?:\(([^)]*)\))?(?:\s+(.*))?', body)
        if not match:
            raise CompileError(f'haml:{lineno}: unsupported syntax {body!r}')
        tag, suffix, raw_attrs, content = match.groups()
        attrs = []
        classes = re.findall(r'\.([\w-]+)', suffix)
        ids = re.findall(r'#([\w-]+)', suffix)
        if classes:
            attrs.append(f'class="{" ".join(classes)}"')
        if ids:
            attrs.append(f'id="{ids[-1]}"')
        if raw_attrs:
            parts = re.findall(r'([@\w:.-]+)\s*=\s*(["\'])(.*?)\2', raw_attrs)
            if not parts or not re.fullmatch(r'\s*(?:[@\w:.-]+\s*=\s*["\'].*?["\']\s*)+', raw_attrs):
                raise CompileError(f'haml:{lineno}: attributes must use quoted key=value pairs')
            attrs.extend(f'{key}="{value}"' for key, _, value in parts)
        output.append(f'<{tag}{" " + " ".join(attrs) if attrs else ""}>')
        if content:
            if content.startswith('= '):
                expression = content[2:].strip()
                if not NAME.fullmatch(expression):
                    raise CompileError(f'haml:{lineno}: binding must be a Signal identifier')
                output.append('{{ ' + expression + ' }}')
            else:
                output.append(content)
        stack.append(tag)
    while stack:
        output.append(f'</{stack.pop()}>')
    return ''.join(output)


def cpp_string(value):
    return json.dumps(value, ensure_ascii=True)


def scope_css(css, scope):
    if not css.strip():
        return ''
    blocks = re.findall(r'([^{}]+)\{([^{}]*)\}', css)
    if not blocks or re.sub(r'[^{}]+\{[^{}]*\}', '', css).strip():
        raise CompileError('scoped CSS currently supports simple selector blocks (no nested at-rules)')
    scoped = []
    for selector, body in blocks:
        selectors = []
        for item in selector.split(','):
            item = item.strip()
            if item.startswith('@'):
                raise CompileError('scoped CSS at-rules are not supported yet')
            selectors.append(f'[data-spike-{scope}] {item}')
            selectors.append(f'[data-spike-{scope}]{item}')
        scoped.append(', '.join(selectors) + ' {' + body + '}')
    return '\n'.join(scoped) + '\n'


def compile_component(source: Path, out: Path):
    text = source.read_text(encoding='utf8')
    blocks = {}
    for block in BLOCK.finditer(text):
        kind, attrs, content = block.groups()
        kind = kind.lower()
        if kind in blocks:
            raise CompileError(f'{source}: duplicate <{kind}> block')
        blocks[kind] = (dict(ATTR.findall(attrs)), content.strip())
    if not {'template', 'script'} <= blocks.keys():
        raise CompileError(f'{source}: requires <template> and <script lang="cpp" model="..."><...>')
    template_attrs, template = blocks['template']
    script_attrs, code = blocks['script']
    if script_attrs.get('lang') != 'cpp' or not QUALIFIED.fullmatch(script_attrs.get('model', '')):
        raise CompileError(f'{source}: <script> requires lang="cpp" model="fully::qualified::Type"')
    if template_attrs.get('lang', 'html') == 'haml':
        template = haml_to_html(template)
    elif template_attrs.get('lang', 'html') != 'html':
        raise CompileError(f'{source}: template lang must be html or haml')
    parser = TemplateParser()
    parser.feed(template)
    parser.close()
    if parser.stack or len(parser.roots) != 1:
        raise CompileError(f'{source}: template must contain exactly one balanced root element')
    model = script_attrs['model']
    stem = source.stem
    if not NAME.fullmatch(stem):
        raise CompileError(f'{source}: component filename must be a C++ identifier')
    scope = stem.lower()
    header = out / f'{stem}.gen.hpp'
    impl = out / f'{stem}.gen.cpp'
    cssfile = out / f'{stem}.css'
    lines = []
    includes = set()
    root = dict(index=0, nodes='nodes_', subs='subscriptions_', scope='mount_scope', parent='parent', before='before', suffix='')
    branch_number = 0
    slot_names = set()
    has_keyed = False
    ref_names = set()

    binding_keys = {}

    def bind_signal(signal, callback, ctx):
        if not NAME.fullmatch(signal):
            raise CompileError(f'{source}: bindings must reference a named Signal<T>')
        identity = (ctx['scope'], callback)
        key = binding_keys.setdefault(identity, len(binding_keys))
        lines.append(f'  {ctx["subs"]}.push_back(model_.{signal}.subscribe([{callback}, scope_ptr = &{ctx["scope"]}](const auto&) {{ scope_ptr->updates.enqueue({key}, {callback}); }}, false));')

    def attach(i, parent_index, ctx):
        nodes = ctx['nodes']
        if parent_index is None:
            lines.append(f'  if ({ctx["before"]}) {nodes}[{i}].insert_before(*{ctx["before"]});')
            lines.append(f'  else {nodes}[{i}].append_to({ctx["parent"]});')
        else:
            lines.append(f'  {nodes}[{i}].append_to({nodes}[{parent_index}]);')

    def emit(node, parent_index=None, ctx=root):
        nonlocal branch_number, has_keyed
        nodes, subs, owner, suffix = ctx['nodes'], ctx['subs'], ctx['scope'], ctx['suffix']
        if node.tag == '#text' and not node.text.strip():
            return
        if 'm-for' in node.attrs:
            name = node.attrs.get('is') or ''
            collection = node.attrs.get('m-for') or ''
            key = node.attrs.get('key') or ''
            if (parent_index is None or node.tag != 'm-component' or node.children
                or set(node.attrs) != {'is', 'm-for', 'key'}
                or not all(NAME.fullmatch(value) for value in (name, collection, key))
                or name == stem):
                raise CompileError(f'{source}: m-for requires a non-root empty m-component with is, m-for and key identifiers')
            has_keyed = True
            includes.add(name)
            anchor = ctx['index']
            ctx['index'] += 1
            branch_number += 1
            n = branch_number
            lines.append(f'  {nodes}.push_back(marlinspike::dom::Element::create_comment());')
            attach(anchor, parent_index, ctx)
            lines.append(f'  using Rows_{n} = std::remove_cvref_t<decltype(model_.{collection}.get())>;')
            lines.append(f'  auto key_{n} = [](const auto& row) {{ return row.{key}; }};')
            lines.append(f'  auto& list_{n} = {owner}.children.emplace<marlinspike::dom::KeyedView<{name}View, Rows_{n}, decltype(key_{n})>>(context_, component_context_.providers());')
            lines.append(f'  auto refresh_for_{n} = [this, &{nodes}, &list_{n}, key_{n}] {{')
            lines.append(f'    list_{n}.reconcile(model_.{collection}.get(), key_{n}, {nodes}[{anchor}]);')
            lines.append('  };')
            bind_signal(collection, f'refresh_for_{n}', ctx)
            lines.append(f'  refresh_for_{n}();')
            return
        if 'm-if' in node.attrs:
            if parent_index is None and ctx is root:
                raise CompileError(f'{source}: m-if requires a non-root element')
            condition = node.attrs['m-if']
            if not NAME.fullmatch(condition or ''):
                raise CompileError(f'{source}: m-if must name Signal<bool>')
            if 'm-show' in node.attrs or node.tag == 'slot':
                raise CompileError(f'{source}: m-if cannot be combined with m-show or slot')
            anchor = ctx['index']
            ctx['index'] += 1
            branch_number += 1
            n = branch_number
            branch = dict(index=0, nodes=f'nodes_b{n}', subs=f'subs_b{n}', scope=f'scope_b{n}', parent=f'parent_b{n}', before=f'before_b{n}', suffix=f'b{n}_')
            lines.append(f'  {nodes}.push_back(marlinspike::dom::Element::create_comment());')
            attach(anchor, parent_index, ctx)
            lines.append(f'  auto& conditional_{n} = {owner}.children.emplace<marlinspike::Conditional<marlinspike::dom::MountScope>>();')
            lines.append(f'  auto refresh_if_{n} = [this, &{nodes}, &conditional_{n}] {{')
            lines.append(f'    conditional_{n}.update(model_.{condition}.get(), [this, &{nodes}] {{')
            lines.append(f'      auto branch_{n} = std::make_unique<marlinspike::dom::MountScope>();')
            lines.append(f'      [[maybe_unused]] auto& {branch["scope"]} = *branch_{n};')
            lines.append(f'      [[maybe_unused]] auto& {branch["nodes"]} = branch_{n}->nodes;')
            lines.append(f'      [[maybe_unused]] auto& {branch["subs"]} = branch_{n}->subscriptions;')
            lines.append(f'      auto& {branch["parent"]} = {nodes}[{parent_index if parent_index is not None else anchor}];')
            lines.append(f'      auto* {branch["before"]} = &{nodes}[{anchor}];')
            attrs = dict(node.attrs)
            del attrs['m-if']
            emit(Node(node.tag, attrs, node.children, node.text), None, branch)
            lines.append(f'      return branch_{n};')
            lines.append('    });')
            lines.append('  };')
            bind_signal(condition, f'refresh_if_{n}', ctx)
            lines.append(f'  refresh_if_{n}();')
            return
        if node.tag == 'm-teleport':
            target = node.attrs.get('to')
            if (ctx is root and parent_index is None) or set(node.attrs) != {'to'} or not target or not target.strip():
                raise CompileError(f'{source}: m-teleport requires a non-root static to selector')
            branch_number += 1
            n = branch_number
            portal = dict(index=0, nodes=f'nodes_t{n}', subs=f'subs_t{n}', scope=f'scope_t{n}', parent=f'parent_t{n}', before=f'before_t{n}', suffix=f't{n}_')
            lines.append(f'  auto {portal["parent"]} = marlinspike::dom::Element::query({cpp_string(target)});')
            lines.append(f'  if (!{portal["parent"]}) throw std::logic_error("missing teleport target");')
            lines.append(f'  auto& {portal["scope"]} = {owner}.children.emplace<marlinspike::dom::MountScope>(true);')
            lines.append(f'  [[maybe_unused]] auto& {portal["nodes"]} = {portal["scope"]}.nodes;')
            lines.append(f'  [[maybe_unused]] auto& {portal["subs"]} = {portal["scope"]}.subscriptions;')
            lines.append(f'  [[maybe_unused]] const marlinspike::dom::Element* {portal["before"]} = nullptr;')
            for content in node.children:
                emit(content, None, portal)
            return
        if node.tag == 'm-component':
            name = node.attrs.get('is') or ''
            if (parent_index is None and ctx is root) or not NAME.fullmatch(name) or name == stem:
                raise CompileError(f'{source}: m-component requires a non-root element with a different component name in is')
            includes.add(name)
            parent_expr = ctx['parent'] if parent_index is None else f'{nodes}[{parent_index}]'
            before_expr = ctx['before'] if parent_index is None else 'nullptr'
            bindings = [(k, v) for k, v in node.attrs.items() if k != 'is']
            if not bindings and not node.children:
                lines.append(f'  {owner}.children.emplace<{name}View>(context_, component_context_.providers()).mount({parent_expr}, {before_expr});')
                return
            branch_number += 1
            child = f'child_{branch_number}'
            lines.append(f'  auto& {child} = {owner}.children.emplace<{name}View>(context_, component_context_.providers());')
            for key, value in bindings:
                if not NAME.fullmatch(value or ''):
                    raise CompileError(f'{source}: component bindings require identifiers')
                if key == 'm-model':
                    if ':value' in node.attrs or '@update' in node.attrs:
                        raise CompileError(f'{source}: m-model conflicts with value/update')
                    lines.append(f'  {subs}.push_back(marlinspike::bind_prop({child}.model().value, model_.{value}));')
                    lines.append(f'  {subs}.push_back(marlinspike::bind_model(model_.{value}, {child}.model().update));')
                elif key.startswith(':') and NAME.fullmatch(key[1:]):
                    lines.append(f'  {subs}.push_back(marlinspike::bind_prop({child}.model().{key[1:]}, model_.{value}));')
                elif key.startswith('@') and NAME.fullmatch(key[1:]):
                    lines.append(f'  {subs}.push_back({child}.model().{key[1:]}.subscribe([this](const auto&... args) {{ model_.{value}(args...); }}));')
                else:
                    raise CompileError(f'{source}: unsupported component binding {key!r}')
            # Slot content is authored in the parent model's lexical context.
            # The receiving child owns the content's independent mount scope.
            groups = {}
            for content in node.children:
                if content.tag == '#text' and not content.text.strip():
                    continue
                if content.tag == 'm-slot':
                    slot_name = content.attrs.get('name', 'default')
                    if set(content.attrs) - {'name'} or not NAME.fullmatch(slot_name or '') or slot_name in groups:
                        raise CompileError(f'{source}: invalid or duplicate m-slot')
                    groups[slot_name] = list(content.children)
                else:
                    groups.setdefault('default', []).append(content)
            for slot_name, contents in groups.items():
                branch_number += 1
                n = branch_number
                supplied = dict(index=0, nodes=f'nodes_p{n}', subs=f'subs_p{n}', scope=f'scope_p{n}', parent=f'parent_p{n}', before=f'before_p{n}', suffix=f'p{n}_')
                lines.append(f'  {child}.set_scoped_slot({cpp_string(slot_name)}, [this](const auto& {supplied["parent"]}, auto&, marlinspike::dom::MountScope& slot_owner) {{')
                lines.append(f'  auto& {supplied["scope"]} = slot_owner.children.emplace<marlinspike::dom::MountScope>(true);')
                lines.append(f'  [[maybe_unused]] auto& {supplied["nodes"]} = {supplied["scope"]}.nodes;')
                lines.append(f'  [[maybe_unused]] auto& {supplied["subs"]} = {supplied["scope"]}.subscriptions;')
                lines.append(f'  [[maybe_unused]] const marlinspike::dom::Element* {supplied["before"]} = nullptr;')
                for content in contents:
                    emit(content, None, supplied)
                lines.append('  });')
            lines.append(f'  {child}.mount({parent_expr}, {before_expr});')
            return
        if node.tag == 'm-slot':
            raise CompileError(f'{source}: m-slot must be a direct child of m-component')
        if node.tag == 'slot':
            if ctx is not root or parent_index is None or set(node.attrs) - {'name'}:
                raise CompileError(f'{source}: slot must be non-root and outside conditional subtrees')
            name = node.attrs.get('name', 'default')
            if not NAME.fullmatch(name or '') or name in slot_names:
                raise CompileError(f'{source}: invalid or duplicate slot {name!r}')
            slot_names.add(name)
            lines.append(f'  if (auto scoped = scoped_slots_.find({cpp_string(name)}); scoped != scoped_slots_.end()) scoped->second({nodes}[{parent_index}], model_, {owner});')
            lines.append(f'  else if (auto it = slots_.find({cpp_string(name)}); it != slots_.end()) it->second({nodes}[{parent_index}]);')
            if node.children:
                lines.append('  else {')
                # Fallback nodes need independent indices: later siblings must not
                # depend on whether the slot renderer was provided.
                branch_number += 1
                n = branch_number
                fallback = dict(index=0, nodes=f'nodes_s{n}', subs=f'subs_s{n}', scope=f'scope_s{n}', parent=f'parent_s{n}', before=f'before_s{n}', suffix=f's{n}_')
                lines.append(f'  auto& {fallback["scope"]} = {owner}.children.emplace<marlinspike::dom::MountScope>(true);')
                lines.append(f'  [[maybe_unused]] auto& {fallback["nodes"]} = {fallback["scope"]}.nodes;')
                lines.append(f'  [[maybe_unused]] auto& {fallback["subs"]} = {fallback["scope"]}.subscriptions;')
                lines.append(f'  auto& {fallback["parent"]} = {nodes}[{parent_index}];')
                lines.append(f'  const marlinspike::dom::Element* {fallback["before"]} = nullptr;')
                for content in node.children:
                    emit(content, None, fallback)
                lines.append('  }')
            return
        i = ctx['index']
        ctx['index'] += 1
        if node.tag == '#text':
            lines.append(f'  {nodes}.push_back(marlinspike::dom::Element::create_text());')
            text = node.text
            matches = list(BINDING.finditer(text))
            remainder = BINDING.sub('', text)
            if '{{' in remainder or '}}' in remainder:
                raise CompileError(f'{source}: bindings currently accept Signal<T> identifiers only')
            if matches:
                parts = []
                offset = 0
                for match in matches:
                    if match.start() > offset:
                        parts.append(cpp_string(text[offset:match.start()]))
                    parts.append(f'marlinspike::to_text(model_.{match.group(1)}.get())')
                    offset = match.end()
                if offset < len(text):
                    parts.append(cpp_string(text[offset:]))
                expression = ' + '.join(parts)
                lines.append(f'  auto refresh_{suffix}{i} = [this, &{nodes}] {{ {nodes}[{i}].text({expression}); }};')
                for signal in dict.fromkeys(match.group(1) for match in matches):
                    bind_signal(signal, f'refresh_{suffix}{i}', ctx)
                lines.append(f'  refresh_{suffix}{i}();')
            else:
                lines.append(f'  {nodes}[{i}].text({cpp_string(text)});')
        else:
            lines.append(f'  {nodes}.push_back(marlinspike::dom::Element::create({cpp_string(node.tag)}));')
            if parent_index is None and ctx is root:
                lines.append(f'  {nodes}[{i}].attribute("data-spike-{scope}", "");')
            model_binding = node.attrs.get('m-model')
            deferred_handlers = []
            if 'm-model' in node.attrs:
                input_type = node.attrs.get('type', 'text')
                checkbox = node.tag == 'input' and input_type == 'checkbox'
                if (not NAME.fullmatch(model_binding or '')
                    or node.tag not in ('input', 'textarea', 'select')
                    or (node.tag == 'input' and input_type not in ('text', 'search', 'email', 'password', 'tel', 'url', 'checkbox'))
                    or any(k in node.attrs for k in ('multiple', ':multiple', ':type', ':value', ':checked', 'value', 'checked'))):
                    raise CompileError(f'{source}: unsupported or conflicting m-model binding')
            for key, value in node.attrs.items():
                if key == 'm-model':
                    continue
                if key == 'ref':
                    if not NAME.fullmatch(value or '') or value in ref_names:
                        raise CompileError(f'{source}: invalid or duplicate template ref')
                    ref_names.add(value)
                    lines.append(f'  {subs}.push_back(model_.{value}.bind({nodes}[{i}]));')
                    continue
                if key.startswith('@'):
                    event, *modifiers = key[1:].split('.')
                    if event not in ('click', 'input', 'change', 'submit', 'keydown', 'keyup', 'focus', 'blur', 'focusin', 'focusout', 'pointerdown', 'pointerup') or not NAME.fullmatch(value or '') or set(modifiers) - {'prevent', 'stop', 'once', 'capture'} or len(set(modifiers)) != len(modifiers):
                        raise CompileError(f'{source}: unsupported event handler {key}={value!r}')
                    handler = f'  {subs}.push_back({nodes}[{i}].on({cpp_string(event)}, [this] {{ model_.{value}(); }}));'
                    if modifiers:
                        options = ', '.join('.' + mod + ' = true' for mod in ('prevent', 'stop', 'once', 'capture') if mod in modifiers)
                        handler = handler[:-3] + ', marlinspike::dom::EventOptions{' + options + '}));'
                    if 'm-model' in node.attrs:
                        deferred_handlers.append(handler)
                    else:
                        lines.append(handler)
                elif key == 'm-show':
                    if not NAME.fullmatch(value or ''):
                        raise CompileError(f'{source}: m-show must name Signal<bool>')
                    lines.append(f'  auto refresh_show_{suffix}{i} = [this, &{nodes}] {{ {nodes}[{i}].boolean_property("hidden", !model_.{value}.get()); }};')
                    bind_signal(value, f'refresh_show_{suffix}{i}', ctx)
                    lines.append(f'  refresh_show_{suffix}{i}();')
                elif key.startswith(':'):
                    property_name = key[1:]
                    if not re.fullmatch(r'[a-zA-Z][\w-]*', property_name) or not NAME.fullmatch(value or ''):
                        raise CompileError(f'{source}: invalid reactive attribute {key}={value!r}')
                    callback_name = property_name.replace('-', '_')
                    if property_name in ('disabled', 'checked', 'required', 'readOnly', 'multiple'):
                        lines.append(f'  auto refresh_attr_{suffix}{i}_{callback_name} = [this, &{nodes}] {{ {nodes}[{i}].boolean_property({cpp_string(property_name)}, model_.{value}.get()); }};')
                    elif property_name in ('value',):
                        lines.append(f'  auto refresh_attr_{suffix}{i}_{callback_name} = [this, &{nodes}] {{ {nodes}[{i}].property({cpp_string(property_name)}, marlinspike::to_text(model_.{value}.get())); }};')
                    else:
                        lines.append(f'  auto refresh_attr_{suffix}{i}_{callback_name} = [this, &{nodes}] {{ {nodes}[{i}].attribute({cpp_string(property_name)}, marlinspike::to_text(model_.{value}.get())); }};')
                    bind_signal(value, f'refresh_attr_{suffix}{i}_{callback_name}', ctx)
                    lines.append(f'  refresh_attr_{suffix}{i}_{callback_name}();')
                else:
                    if not re.fullmatch(r'[\w:-]+', key) or value is None or '{{' in value:
                        raise CompileError(f'{source}: unsupported attribute {key!r}')
                    lines.append(f'  {nodes}[{i}].attribute({cpp_string(key)}, {cpp_string(value)});')
        attach(i, parent_index, ctx)
        for child in node.children:
            emit(child, i, ctx)
        if node.tag != '#text' and 'm-model' in node.attrs:
            prop = 'checked' if checkbox else 'value'
            setter = 'boolean_property' if checkbox else 'property'
            getter = 'boolean_property' if checkbox else 'string_property'
            event = 'change' if checkbox or node.tag == 'select' else 'input'
            callback = f'refresh_model_{suffix}{i}'
            lines.append(f'  auto {callback} = [this, &{nodes}] {{ if ({nodes}[{i}].{getter}("{prop}") != model_.{model_binding}.get()) {nodes}[{i}].{setter}("{prop}", model_.{model_binding}.get()); }};')
            bind_signal(model_binding, callback, ctx)
            lines.append(f'  {callback}();')
            lines.append(f'  {subs}.push_back({nodes}[{i}].on("{event}", [this, &{nodes}] {{ model_.{model_binding}.set({nodes}[{i}].{getter}("{prop}")); }}));')
            lines.extend(deferred_handlers)

    if parser.roots[0].tag == '#text':
        raise CompileError(f'{source}: root must be an element')
    emit(parser.roots[0])
    lines = (['#include ' + cpp_string(header.name), '#include <string>']
             + (['#include <marlinspike/keyed_view.hpp>'] if has_keyed else [])
             + ['#include ' + cpp_string(name + '.gen.hpp') for name in sorted(includes)]
             + ['', f'void marlinspike::generated::{stem}View::mount(const marlinspike::dom::Element& parent, const marlinspike::dom::Element* before) {{',
                '  if (scope_) throw std::logic_error("component already mounted");',
                '  scope_ = std::make_unique<marlinspike::dom::MountScope>();',
                '  try {',
                '  [[maybe_unused]] auto& mount_scope = *scope_;',
                '  [[maybe_unused]] auto& nodes_ = scope_->nodes;',
                '  [[maybe_unused]] auto& subscriptions_ = scope_->subscriptions;']
             + lines + ['  marlinspike::notify_mounted(model_, *scope_);', '  lifecycle_active_ = true;', '  } catch (...) { unmount(); throw; }', '}'])
    header_text = f'''#pragma once
#include <marlinspike/mount_scope.hpp>
#include <marlinspike/app_context.hpp>
#include <marlinspike/component.hpp>
#include <marlinspike/composition.hpp>
#include <marlinspike/lifecycle.hpp>
#include <marlinspike/template_ref.hpp>
#include <marlinspike/signal.hpp>
#include <marlinspike/to_text.hpp>
#include <stdexcept>
#include <vector>
#include <utility>
#include <functional>
#include <map>
#include <memory>
#include <string>

#line 1 "{source.as_posix()}"
{code}

namespace marlinspike::generated {{
class {stem}View {{
public:
    using Slot = std::function<void(const marlinspike::dom::Element&)>;
    using ScopedSlot = std::function<void(const marlinspike::dom::Element&, {model}&, marlinspike::dom::MountScope&)>;
    {stem}View() : {stem}View(std::make_shared<marlinspike::AppContext>()) {{}}
    explicit {stem}View(std::shared_ptr<marlinspike::AppContext> context,
                        std::shared_ptr<marlinspike::ProviderScope> parent = {{}})
        : context_(std::move(context)), component_context_(context_, std::move(parent)),
          model_(marlinspike::make_model<{model}>(component_context_)) {{}}
    marlinspike::ComponentContext& component_context() noexcept {{ return component_context_; }}
    marlinspike::AppContext& context() noexcept {{ return *context_; }}
    {stem}View(const {stem}View&) = delete;
    {stem}View& operator=(const {stem}View&) = delete;
    void set_slot(std::string name, Slot render) {{
        if (scope_) throw std::logic_error("slots must be set before mount");
        if (!render) throw std::invalid_argument("empty slot renderer");
        scoped_slots_.erase(name);
        slots_.insert_or_assign(std::move(name), std::move(render));
    }}
    void set_scoped_slot(std::string name, ScopedSlot render) {{
        if (scope_) throw std::logic_error("slots must be set before mount");
        if (!render) throw std::invalid_argument("empty slot renderer");
        slots_.erase(name);
        scoped_slots_.insert_or_assign(std::move(name), std::move(render));
    }}
    {model}& model() noexcept {{ return model_; }}
    const {model}& model() const noexcept {{ return model_; }}
    void mount(const marlinspike::dom::Element& parent, const marlinspike::dom::Element* before = nullptr);
    bool mounted() const noexcept {{ return static_cast<bool>(scope_); }}
    const marlinspike::dom::Element& root() const {{
        if (!scope_ || scope_->nodes.empty()) throw std::logic_error("component not mounted");
        return scope_->nodes.front();
    }}
    void unmount() {{
        if (std::exchange(lifecycle_active_, false)) marlinspike::notify_unmounting(model_);
        scope_.reset();
        slots_.clear();
        scoped_slots_.clear();
    }}
    ~{stem}View() {{ unmount(); }}
private:
    std::shared_ptr<marlinspike::AppContext> context_;
    marlinspike::ComponentContext component_context_;
    {model} model_;
    std::map<std::string, Slot> slots_;
    std::map<std::string, ScopedSlot> scoped_slots_;
    std::unique_ptr<marlinspike::dom::MountScope> scope_;
    bool lifecycle_active_ = false;
}};
}}
'''
    css_attrs, css = blocks.get('style', ({}, ''))
    if css_attrs and set(css_attrs) != {'scoped'}:
        raise CompileError(f'{source}: only scoped CSS supported')
    out.mkdir(parents=True, exist_ok=True)
    for path, content in [(header, header_text), (impl, '\n'.join(lines) + '\n'), (cssfile, scope_css(css, scope))]:
        if not path.exists() or path.read_text(encoding='utf8') != content:
            path.write_text(content, encoding='utf8')


def main(argv=None):
    cli = argparse.ArgumentParser()
    cli.add_argument('--input', type=Path)
    cli.add_argument('--out', type=Path)
    cli.add_argument('--bundle', nargs='+', type=Path)
    cli.add_argument('--output', type=Path)
    args = cli.parse_args(argv)
    try:
        if args.bundle is not None:
            if args.output is None:
                cli.error('--bundle needs --output')
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text('\n'.join(p.read_text(encoding='utf8') for p in args.bundle), encoding='utf8')
        elif args.input and args.out:
            compile_component(args.input.resolve(), args.out.resolve())
        else:
            cli.error('provide --input/--out or --bundle/--output')
    except (CompileError, OSError) as exc:
        print(f'spikec: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
