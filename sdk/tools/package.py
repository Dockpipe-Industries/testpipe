"""Stage a relocatable SDK with generated interfaces, wrappers and licenses."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import tarfile


SDK = Path(__file__).resolve().parents[1]
BINDINGS = ("pipelang", "csharp", "go", "java", "kotlin", "lua", "php",
            "python", "r", "ruby", "rust", "shell", "swift", "typescript")
IGNORE = shutil.ignore_patterns("node_modules", "dist", "__pycache__", "*.pyc",
                                "target", ".build", "bin", "obj", ".gitignore")


def package(prefix, archive):
    root = prefix / "share/testpipe"
    if not (prefix / "include/testpipe.h").is_file():
        raise ValueError("Install the native SDK first")
    destination = root / "sdk"
    destination.mkdir()
    for name in BINDINGS:
        shutil.copytree(SDK / name, destination / name, ignore=IGNORE)
    shutil.copytree(SDK / "examples", destination / "examples")
    reports = root / "tests/sdk"
    reports.mkdir(parents=True)
    shutil.copyfile(SDK.parent / "tests/sdk/expected.json", reports / "expected.json")
    for name in ("abi-v1.json", "README.md"):
        shutil.copyfile(SDK / name, destination / name)
    for name in ("LICENSE", "results.schema.json"):
        shutil.copyfile(SDK.parent / name, root / name)
    files = {}
    for file in sorted(prefix.rglob("*")):
        if file.is_symlink() and not file.resolve(strict=True).is_relative_to(prefix):
            raise ValueError("An SDK link points outside the installation")
        if file.is_file():
            files[file.relative_to(prefix).as_posix()] = hashlib.sha256(file.read_bytes()).hexdigest()
    manifest = {"schema": 1, "abi": 1, "version": "1.0.0", "files": files}
    (root / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    with tarfile.open(archive, "x:gz") as output:
        output.add(prefix, arcname="testpipe-sdk")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("prefix", type=Path)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    package(args.prefix.resolve(), args.archive.resolve())
