import tempfile
import unittest
from pathlib import Path
from marlinspike_cli.cli import new

class GeneratorTest(unittest.TestCase):
    def test_generates_standalone_project(self):
        with tempfile.TemporaryDirectory() as root:
            project = new("star-tracker", Path(root))
            for path in ("CMakeLists.txt", "src/main.cpp", "src/counter.hpp", "src/components/Counter.spike", "tests/counter_test.cpp", "web/index.html", ".gitignore", "Dockerfile", "compose.yaml", "nginx.conf", ".dockerignore"):
                self.assertTrue((project / path).is_file(), path)
            self.assertIn('project(star_tracker', (project / 'CMakeLists.txt').read_text())
            self.assertIn('marlinspike_add_application(', (project / 'CMakeLists.txt').read_text())
            self.assertIn('Counter.spike', (project / 'CMakeLists.txt').read_text())
            self.assertIn('star-tracker', (project / 'web/index.html').read_text())
            self.assertIn('components.css', (project / 'web/index.html').read_text())
            with self.assertRaises(FileExistsError):
                new("star-tracker", Path(root))

    def test_container_scaffold_serves_on_12333(self):
        with tempfile.TemporaryDirectory() as root:
            project = new("wasm-hello", Path(root))
            dockerfile = (project / "Dockerfile").read_text()
            compose = (project / "compose.yaml").read_text()
            nginx = (project / "nginx.conf").read_text()
            self.assertIn("emcmake cmake", dockerfile)
            self.assertIn("nginx:stable-bookworm", dockerfile)
            self.assertIn("COPY --from=build", dockerfile)
            self.assertIn("EXPOSE 12333", dockerfile)
            self.assertIn('"12333:12333"', compose)
            self.assertIn("listen 12333;", nginx)
            self.assertNotIn("listen [::]", nginx)

    def test_invalid_project_names_do_not_write_files(self):
        with tempfile.TemporaryDirectory() as root:
            for invalid in ("../oops", "BadName", "x;rm", "9start", "-x"):
                with self.assertRaises(ValueError):
                    new(invalid, Path(root))
            self.assertEqual(list(Path(root).iterdir()), [])
