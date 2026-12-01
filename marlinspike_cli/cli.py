"""Generate standalone CMake projects that consume the Marlinspike library."""

import argparse
from importlib import resources
from pathlib import Path
import re
import sys

_NAME = re.compile(r"^[a-z][a-z0-9]*(?:[-_][a-z0-9]+)*$")


def new(name: str, destination: Path) -> Path:
    if not _NAME.fullmatch(name):
        raise ValueError("project name must start with a lowercase letter and contain only a-z, 0-9, '-' or '_'")
    project_dir = destination.expanduser().resolve() / name
    if project_dir.exists():
        raise FileExistsError(f"refusing to overwrite existing path: {project_dir}")

    slug = name.replace("-", "_")
    replacements = {"__APP_NAME__": name, "__APP_TARGET__": slug}
    source = resources.files("marlinspike_cli").joinpath("templates")
    rendered = []
    for item in source.rglob("*"):
        if not item.is_file():
            continue
        relative = item.relative_to(source)
        relative_name = str(relative).replace("dot_gitignore", ".gitignore").replace("dot_dockerignore", ".dockerignore")
        content = item.read_text(encoding="utf-8")
        for key, value in replacements.items():
            content = content.replace(key, value)
        rendered.append((Path(relative_name), content))
    if not rendered:
        raise RuntimeError("scaffold templates are missing from installation")

    project_dir.mkdir(parents=True)
    try:
        for path, content in rendered:
            output = project_dir / path
            output.parent.mkdir(parents=True, exist_ok=True)
            output.write_text(content, encoding="utf-8")
    except BaseException:
        import shutil
        shutil.rmtree(project_dir)
        raise
    return project_dir


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="marlinspike", description="C++20 browser project generator")
    actions = parser.add_subparsers(dest="command", required=True)
    command = actions.add_parser("new", help="create a new standalone CMake/WebAssembly app")
    command.add_argument("name", help="lowercase project name, e.g. hello-browser")
    command.add_argument("--path", type=Path, default=Path.cwd(), help="parent directory (defaults to current directory)")
    args = parser.parse_args(argv)
    try:
        if args.command == "new":
            created = new(args.name, args.path)
            print(f"Created {created}")
            print(f"Next: cd {created.name} && docker compose up --build")
            print("Native tests: cmake -S . -B build/native && cmake --build build/native && ctest --test-dir build/native --output-on-failure")
            print("Browser: http://localhost:12333/")
    except (ValueError, FileExistsError, RuntimeError, OSError) as exc:
        print(f"marlinspike: {exc}", file=sys.stderr)
        return 1
    return 0
