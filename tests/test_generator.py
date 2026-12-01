import tempfile
import unittest
from pathlib import Path
from marlinspike_cli.cli import new

class GeneratorTest(unittest.TestCase):
    def test_generates_standalone_project(self):
        with tempfile.TemporaryDirectory() as root:
            project = new("star-tracker", Path(root))
            self.assertTrue((project / "CMakeLists.txt").is_file())
            self.assertTrue((project / "src/main.cpp").is_file())
            self.assertTrue((project / "src/counter.hpp").is_file())
            self.assertTrue((project / "tests/counter_test.cpp").is_file())
            self.assertTrue((project / "web/index.html").is_file())
            self.assertTrue((project / ".gitignore").is_file())
            self.assertIn('project(star_tracker', (project / 'CMakeLists.txt').read_text())
            self.assertIn('star-tracker', (project / 'web/index.html').read_text())
            with self.assertRaises(FileExistsError):
                new("star-tracker", Path(root))

    def test_container_scaffold_serves_on_12333(self):
        with tempfile.TemporaryDirectory() as root:
            project = new("wasm-hello", Path(root))
            dockerfile = (project / "Dockerfile").read_text()
            compose = (project / "compose.yaml").read_text()
            nginx = (project / "nginx.conf").read_text()
            readme = (project / "README.md").read_text()
            self.assertTrue((project / ".dockerignore").is_file())
            self.assertIn("emcmake cmake", dockerfile)
            self.assertIn("nginx:stable-bookworm", dockerfile)
            self.assertIn("COPY --from=build", dockerfile)
            self.assertIn("EXPOSE 12333", dockerfile)
            self.assertIn('"12333:12333"', compose)
            self.assertIn("listen 12333;", nginx)
            self.assertIn("http://localhost:12333/", readme)
            for content in (dockerfile, compose, nginx, readme):
                self.assertNotIn("8080", content)

    def test_invalid_project_names_do_not_write_files(self):
        with tempfile.TemporaryDirectory() as root:
            for invalid in ("../oops", "BadName", "x;rm", "9start", "-x"):
                with self.assertRaises(ValueError):
                    new(invalid, Path(root))
            self.assertEqual(list(Path(root).iterdir()), [])

if __name__ == "__main__":
    unittest.main()
