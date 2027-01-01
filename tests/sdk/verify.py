"""Compile and run consumers against a relocated, installed SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys


here = Path(__file__).resolve().parent
expected = json.loads((here / "expected.json").read_text(encoding="utf-8"))
windows = os.name == "nt"
mac = sys.platform == "darwin"
suffix = ".exe" if windows else ""


def run(*command, cwd=None, example=False):
    args = list(map(str, command))
    if not Path(args[0]).is_absolute():
        args[0] = shutil.which(args[0]) or args[0]
    result = subprocess.run(args, cwd=cwd, check=True, timeout=300,
                            stdout=subprocess.PIPE if example else None)
    if example:
        actual = json.loads(result.stdout)
        if actual != expected:
            raise ValueError(f"Unexpected report from {command[0]}: {actual}")


def verify_files(prefix):
    manifest = json.loads((prefix / "share/testpipe/manifest.json").read_text())
    assert manifest["abi"] == 1
    for relative, digest in manifest["files"].items():
        path = (prefix / relative).resolve(strict=True)
        if not path.is_relative_to(prefix) or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Invalid SDK file: {relative}")


def native():
    run("cmake", "-S", here, "-B", out / "consumer", f"-DSDK_ROOT={prefix}",
        f"-DCMAKE_PREFIX_PATH={prefix}", "-DCMAKE_BUILD_TYPE=Release")
    run("cmake", "--build", out / "consumer", "--config", "Release")
    folder = out / "consumer"
    if windows:
        folder /= "Release"
    for language in ("c", "cpp", "pipe"):
        run(folder / (language + "_report" + suffix), example=True)
    run(sys.executable, here / "contract.py", prefix)
    run(sys.executable, sdk / "python/example.py", example=True)
    run("bash", "example.sh", cwd=sdk / "shell", example=True)


def rust():
    os.environ["CARGO_TARGET_DIR"] = str(out / "cargo")
    run("cargo", "test", "--locked", "--offline", "--tests", cwd=sdk / "rust")
    run("cargo", "run", "--locked", "--offline", "--quiet", "--example", "thermal",
        cwd=sdk / "rust", example=True)


def go():
    include = (prefix / "include").as_posix()
    directory = library.parent.as_posix()
    os.environ.update(CGO_ENABLED="1", CGO_CFLAGS=f'"-I{include}"',
                      CGO_LDFLAGS=f'"-L{directory}" -ltestpipe_sdk', GOWORK="off")
    run("go", "test", "-tags", "testpipe_sdk", "./native", cwd=sdk / "go")
    run("go", "run", "-tags", "testpipe_sdk", "./native/example", cwd=sdk / "go", example=True)


def swift():
    for target in ("Tests", "Examples"):
        program = out / ("swift-" + target + suffix)
        run("swiftc", "-I", "CTestPipe", "-I", prefix / "include", "-L", prefix / "lib",
            "-ltestpipe_sdk", "TestPipe/Report.swift", f"{target}/main.swift",
            "-o", program, cwd=sdk / "swift")
        run(program, example=target == "Examples")


def managed():
    destination = out / "dotnet"
    run("dotnet", "build", sdk / "csharp/Example", "-c", "Release", "-o", destination)
    run("dotnet", destination / "Example.dll", "--test")
    run("dotnet", destination / "Example.dll", example=True)


def jvm():
    classes = out / "java"
    run("javac", "--release", "22", "-encoding", "UTF-8", "-d", classes,
        "--source-path", sdk / "java/src", sdk / "java/Example.java")
    java = ["java", "--enable-native-access=ALL-UNNAMED", "-cp"]
    run(*java, classes, "Example", "--test")
    run(*java, classes, "Example", example=True)
    jar = out / "kotlin.jar"
    compiler = os.environ.get("KOTLINC", "kotlinc")
    run(compiler, sdk / "kotlin/TestPipe.kt", sdk / "kotlin/Example.kt",
        "-cp", classes, "-include-runtime", "-d", jar)
    classpath = str(jar) + os.pathsep + str(classes)
    run(*java, classpath, "ExampleKt", "--test")
    run(*java, classpath, "ExampleKt", example=True)


def typescript():
    folder = sdk / "typescript"
    run("npm", "ci", "--ignore-scripts", "--no-audit", "--no-fund", cwd=folder)
    run("npm", "run", "build", cwd=folder)
    run("node", "dist/example.js", "--test", cwd=folder)
    run("node", "dist/example.js", cwd=folder, example=True)


def scripts():
    run("ruby", sdk / "ruby/test.rb")
    run("ruby", sdk / "ruby/example.rb", example=True)
    run("php", "-d", "ffi.enable=true", sdk / "php/test.php")
    run("php", "-d", "ffi.enable=true", sdk / "php/example.php", example=True)
    if sys.platform == "linux":
        os.environ["TESTPIPE_PYTHON_LIBRARY_PATH"] = os.environ["LD_LIBRARY_PATH"]
    run("Rscript", "--vanilla", "example.R", cwd=sdk / "r", example=True)
    run("lua", "example.lua", cwd=sdk / "lua", example=True)


groups = {"native": native, "go": go, "rust": rust, "swift": swift, "managed": managed,
          "jvm": jvm, "typescript": typescript, "scripts": scripts}
parser = argparse.ArgumentParser()
parser.add_argument("prefix", type=Path)
parser.add_argument("out", type=Path)
parser.add_argument("groups", nargs="+", choices=groups)
args = parser.parse_args()
prefix = args.prefix.resolve(strict=True)
sdk = prefix / "share/testpipe/sdk"
out = args.out.resolve()
out.mkdir(parents=True, exist_ok=True)
library = prefix / "lib/libtestpipe_sdk.so"
if mac:
    library = prefix / "lib/libtestpipe_sdk.dylib"
if windows:
    library = prefix / "bin/testpipe_sdk.dll"
os.environ.update(TESTPIPE_SDK_LIBRARY=str(library), TESTPIPE_LIB_DIR=str(prefix / "lib"),
                  PYTHONUTF8="1", PYTHONPATH=str(sdk / "python"))
for key in ("PATH", "DYLD_LIBRARY_PATH", "LD_LIBRARY_PATH"):
    os.environ[key] = str(library.parent) + os.pathsep + os.environ.get(key, "")
verify_files(prefix)
for name in args.groups:
    groups[name]()
    print(f"PASS {name}", flush=True)
