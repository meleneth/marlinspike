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
            self.assertIn('nodes_[2].append_to(nodes_[0])', impl)
            self.assertIn('[data-spike-counter].counter', css)
            self.assertNotIn('{{', impl)
            self.assertEqual(spikec.main(['--bundle', str(output / 'Counter.css'), '--output', str(output / 'components.css')]), 0)
            self.assertEqual(css, (output / 'components.css').read_text())

    def test_html_and_multiple_bindings(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Greeting.spike'
            source.write_text('''<template><div class="box"><p>Hello {{ name }} from {{ city }}</p></div></template>
<script lang="cpp" model="app::Greeting">struct Dummy {};</script>
<style scoped>.box {display: flex;}</style>''')
            spikec.compile_component(source, Path(base) / 'gen')
            generated = (Path(base) / 'gen/Greeting.gen.cpp').read_text()
            self.assertIn('model_.name.subscribe', generated)
            self.assertIn('model_.city.subscribe', generated)

    def test_invalid_markup_is_not_silently_accepted(self):
        with tempfile.TemporaryDirectory() as base:
            source = Path(base) / 'Bad.spike'
            source.write_text('''<template><div><span>broken</div></template><script lang="cpp" model="app::Bad">struct Bad{};</script>''')
            with self.assertRaises(spikec.CompileError):
                spikec.compile_component(source, Path(base) / 'gen')
            source.write_text('''<template><div>{{ a + b }}</div></template><script lang="cpp" model="app::Bad">struct Bad{};</script>''')
            with self.assertRaises(spikec.CompileError):
                spikec.compile_component(source, Path(base) / 'gen')
