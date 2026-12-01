import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / 'tools' / 'spikec.py'
spec = importlib.util.spec_from_file_location('spikec', SCRIPT)
spikec = importlib.util.module_from_spec(spec)
sys.modules['spikec'] = spikec
spec.loader.exec_module(spikec)

class SpikeCompilerTest(unittest.TestCase):
    def test_haml_component_compiles_to_cpp_and_scoped_css(self):
        with tempfile.TemporaryDirectory() as base:
            output = Path(base) / 'out'
            source = Path(__file__).resolve().parents[1] / 'marlinspike_cli/templates/src/components/Counter.spike'
            spikec.compile_component(source, output)
            header = (output / 'Counter.gen.hpp').read_text()
            impl = (output / 'Counter.gen.cpp').read_text()
            css = (output / 'Counter.css').read_text()
            self.assertIn('class CounterView', header)
            self.assertIn('model_.value.subscribe', impl)
            self.assertIn('scope_ptr = &mount_scope', impl)
            self.assertIn('scope_ptr->updates.enqueue(', impl)
            self.assertIn('model_.increment()', impl)
            self.assertIn('model_.reset()', impl)
            self.assertIn('model_.show_hint.subscribe', impl)
            self.assertIn('boolean_property("hidden", !model_.show_hint.get())', impl)
            self.assertIn('boolean_property("disabled", model_.reset_disabled.get())', impl)
            self.assertIn('model_.reset_disabled.subscribe', impl)
            self.assertIn('create_text()', impl)
            self.assertIn('nodes_[2].append_to(nodes_[1])', impl)
            self.assertIn('[data-spike-counter].counter', css)
            self.assertNotIn('{{', impl)
            self.assertEqual(spikec.main(['--bundle', str(output / 'Counter.css'), '--output', str(output / 'components.css')]), 0)
            self.assertEqual(css, (output / 'components.css').read_text())

    def test_html_mixed_children_and_multiple_bindings(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Greeting.spike'
            source.write_text('''<template><div class="box">Before <strong>{{ name }}</strong> after {{ city }}</div></template>
<script lang="cpp" model="app::Greeting">struct Dummy {};</script>
<style scoped>.box {display: flex;}</style>''')
            spikec.compile_component(source, Path(base) / 'gen')
            generated = (Path(base) / 'gen/Greeting.gen.cpp').read_text()
            self.assertIn('model_.name.subscribe', generated)
            self.assertIn('model_.city.subscribe', generated)
            self.assertIn('nodes_[1].append_to(nodes_[0])', generated)
            self.assertIn('nodes_[2].append_to(nodes_[0])', generated)
            self.assertIn('nodes_[3].append_to(nodes_[2])', generated)

    def test_dynamic_regular_attribute_and_event(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Sample.spike'
            source.write_text('''<template><div><input :value="query" @change="submit"/><p :title="tooltip">Ready</p></div></template>
<script lang="cpp" model="app::Sample">struct Sample {};</script>''')
            spikec.compile_component(source, Path(base) / 'gen')
            generated = (Path(base) / 'gen/Sample.gen.cpp').read_text()
            self.assertIn('property("value", marlinspike::to_text(model_.query.get()))', generated)
            self.assertIn('attribute("title", marlinspike::to_text(model_.tooltip.get()))', generated)
            self.assertIn('nodes_[1].on("change"', generated)
            self.assertIn('model_.submit()', generated)

    def test_invalid_markup_is_not_silently_accepted(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Bad.spike'
            source.write_text('''<template><div><span>broken</div></template><script lang="cpp" model="app::Bad">struct Bad{};</script>''')
            with self.assertRaises(spikec.CompileError):
                spikec.compile_component(source, Path(base) / 'gen')
            source.write_text('''<template><div>{{ a + b }}</div></template><script lang="cpp" model="app::Bad">struct Bad{};</script>''')
            with self.assertRaises(spikec.CompileError):
                spikec.compile_component(source, Path(base) / 'gen')

    def test_named_and_default_slots(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Card.spike'
            source.write_text('<template><article><header><slot name="title"/></header><slot/><footer>End</footer></article></template><script lang="cpp" model="Card">struct Card {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Card.gen.cpp').read_text()
            self.assertIn('slots_.find("title")', impl)
            self.assertIn('it->second(nodes_[1])', impl)
            self.assertIn('slots_.find("default")', impl)
            self.assertNotIn('create("slot")', impl)
            self.assertIn('void set_slot', (out / 'Card.gen.hpp').read_text())
            for markup in ['<slot/>', '<div><slot/><slot/></div>']:
                source.write_text(f'<template>{markup}</template><script lang="cpp" model="Card">struct Card {{}};</script>')
                with self.assertRaises(spikec.CompileError):
                    spikec.compile_component(source, out)

    def test_slot_fallback_and_typed_renderer(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Card.spike'
            source.write_text('<template><article><slot name="title"><h2>{{ title }}</h2><p>Default</p></slot><footer>{{ tail }}</footer></article></template><script lang="cpp" model="Card">struct Card {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Card.gen.cpp').read_text()
            header = (out / 'Card.gen.hpp').read_text()
            self.assertIn('set_scoped_slot', header)
            self.assertIn('scoped->second(nodes_[0], model_, mount_scope)', impl)
            self.assertIn('children.emplace<marlinspike::dom::MountScope>(true)', impl)
            self.assertIn('model_.title.subscribe', impl)
            self.assertIn('nodes_[1].append_to(nodes_[0])', impl)
            self.assertIn('model_.tail.subscribe', impl)

    def test_hyphenated_reactive_attribute(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Button.spike'
            source.write_text('<template><button :aria-label="label">Go</button></template><script lang="cpp" model="Button">struct Button {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Button.gen.cpp').read_text()
            self.assertIn('refresh_attr_0_aria_label', impl)
            self.assertIn('attribute("aria-label"', impl)

    def test_conditional_child_and_nested_subtree(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Parent.spike'
            source.write_text('<template><div><p>Before</p><section m-if="visible"><m-component is="Child"/><button m-if="enabled" @click="act">{{ label }}</button></section><footer>After</footer></div></template><script lang="cpp" model="Parent">struct Parent {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Parent.gen.cpp').read_text()
            self.assertIn('#include "Child.gen.hpp"', impl)
            self.assertEqual(impl.count('create_comment()'), 2)
            self.assertIn('scope_b1.children.emplace<ChildView>(context_, component_context_.providers())', impl)
            self.assertIn('model_.visible.subscribe', impl)
            self.assertIn('scope_ptr = &mount_scope', impl)
            self.assertIn('scope_ptr = &scope_b1', impl)
            self.assertIn('model_.enabled.subscribe', impl)
            self.assertIn('nodes_b1[0].insert_before(*before_b1)', impl)
            self.assertIn('subs_b2.push_back(model_.label.subscribe', impl)
            self.assertNotIn('attribute("m-if"', impl)

    def test_invalid_conditional_and_child_markup(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Parent.spike'
            for markup in ['<div m-if="visible"/>', '<div><p m-if="a+b"/></div>', '<div><p m-if="visible" m-show="visible"/></div>', '<div><m-component is="Parent"/></div>', '<div><m-slot name="x"/></div>', '<div><p m-if="visible"><slot/></p></div>']:
                source.write_text(f'<template>{markup}</template><script lang="cpp" model="Parent">struct Parent {{}};</script>')
                with self.assertRaises(spikec.CompileError):
                    spikec.compile_component(source, Path(base) / 'gen')

    def test_component_contracts(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Form.spike'
            source.write_text('<template><div><m-component is="Field" m-model="name" :disabled="enabled" @submit="save"/></div></template><script lang="cpp" model="Form">struct Form {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Form.gen.cpp').read_text()
            self.assertIn('marlinspike::bind_prop(child_1.model().disabled, model_.enabled)', impl)
            self.assertIn('marlinspike::bind_model(model_.name, child_1.model().update)', impl)
            self.assertIn('model_.save(args...)', impl)

    def test_native_model_bindings(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Form.spike'
            source.write_text('<template><div><input m-model="name" @input="changed"/><input type="checkbox" m-model="enabled"/><select m-model="choice"><option value="a">A</option></select></div></template><script lang="cpp" model="Form">struct Form {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Form.gen.cpp').read_text()
            self.assertIn('model_.name.set(nodes_[1].string_property("value"))', impl)
            self.assertIn('model_.enabled.set(nodes_[2].boolean_property("checked"))', impl)
            self.assertIn('model_.choice.set(nodes_[3].string_property("value"))', impl)
            self.assertLess(impl.index('model_.name.set('), impl.index('model_.changed()'))
            for markup in ['<input type="number" m-model="n"/>', '<select multiple="multiple" m-model="n"/>', '<input m-model="n" :value="other"/>', '<div m-model="n"/>']:
                source.write_text(f'<template>{markup}</template><script lang="cpp" model="Form">struct Form {{}};</script>')
                with self.assertRaises(spikec.CompileError):
                    spikec.compile_component(source, out)

    def test_declarative_slots_and_lifecycle(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Parent.spike'
            source.write_text('<template><div><m-component is="Card"><m-slot name="title"><h2>{{ title }}</h2></m-slot><p>{{ body }}</p></m-component><footer>End</footer></div></template><script lang="cpp" model="Parent">struct Parent {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Parent.gen.cpp').read_text()
            self.assertIn('set_scoped_slot("title"', impl)
            self.assertIn('set_scoped_slot("default"', impl)
            self.assertIn('model_.title.subscribe', impl)
            self.assertIn('model_.body.subscribe', impl)
            self.assertIn('notify_mounted(model_, *scope_)', impl)
            self.assertIn('notify_unmounting(model_)', (out / 'Parent.gen.hpp').read_text())
            for markup in ['<div><m-slot/></div>', '<div><m-component is="Card"><m-slot name="title"/><m-slot name="title"/></m-component></div>']:
                source.write_text(f'<template>{markup}</template><script lang="cpp" model="Parent">struct Parent {{}};</script>')
                with self.assertRaises(spikec.CompileError):
                    spikec.compile_component(source, out)

    def test_teleport_refs_and_modifiers(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Dialog.spike'
            source.write_text('<template lang="haml">%div\n  %m-teleport(to="body")\n    %section(m-if="visible" ref="dialog")\n      %button(@click.prevent.stop.once="close") Close</template><script lang="cpp" model="Dialog">struct Dialog {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Dialog.gen.cpp').read_text()
            self.assertIn('Element::query("body")', impl)
            self.assertIn('model_.dialog.bind(', impl)
            self.assertIn('EventOptions{.prevent = true, .stop = true, .once = true}', impl)
            self.assertIn('children.emplace<marlinspike::dom::MountScope>(true)', impl)

    def test_keyed_component_iteration(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'List.spike'
            source.write_text('<template><ul><m-component is="Row" m-for="rows" key="id"/></ul></template><script lang="cpp" model="List">struct List {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'List.gen.cpp').read_text()
            self.assertIn('KeyedView<RowView, Rows_1', impl)
            self.assertIn('return row.id;', impl)
            self.assertIn('model_.rows.subscribe', impl)
            self.assertIn('list_1.reconcile(model_.rows.get()', impl)
            self.assertIn('create_comment()', impl)
            self.assertIn('const marlinspike::dom::Element& root()', (out / 'List.gen.hpp').read_text())
            for markup in ['<m-component is="Row" m-for="rows" key="id"/>', '<ul><m-component is="Row" m-for="rows"/></ul>', '<ul><li m-for="rows" key="id"/></ul>', '<ul><m-component is="Row" m-for="rows" key="id" m-if="visible"/></ul>']:
                source.write_text(f'<template>{markup}</template><script lang="cpp" model="List">struct List {{}};</script>')
                with self.assertRaises(spikec.CompileError):
                    spikec.compile_component(source, out)
