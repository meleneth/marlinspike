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
            for markup in ['<slot/>', '<div><slot/><slot/></div>', '<div><slot>fallback</slot></div>']:
                source.write_text(f'<template>{markup}</template><script lang="cpp" model="Card">struct Card {{}};</script>')
                with self.assertRaises(spikec.CompileError):
                    spikec.compile_component(source, out)

    def test_hyphenated_reactive_attribute(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Button.spike'
            source.write_text('<template><button :aria-label="label">Go</button></template><script lang="cpp" model="Button">struct Button {};</script>')
            out = Path(base) / 'gen'
            spikec.compile_component(source, out)
            impl = (out / 'Button.gen.cpp').read_text()
            self.assertIn('refresh_attr_0_aria_label', impl)
            self.assertIn('attribute("aria-label"', impl)
