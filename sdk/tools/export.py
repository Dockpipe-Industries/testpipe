"""Translate the PipeLang core once for the portable native SDK build."""
import argparse
from pathlib import Path
import shutil
import subprocess

from bindings import ABI, SDK, generate


def translate(compiler, source, entry, symbol, output):
    subprocess.run([
        compiler, "--source", source, "--entry", entry, "--target", "linux-x64",
        "--c-interop-emit-cxx", "--c-interop-symbol", symbol,
        "--profile", "release", "--output", output
    ], check=True)


def export(compiler, source, out):
    out.mkdir(parents=True)
    generate(out)
    translate(compiler, SDK / "pipelang/Report.pipe",
              ABI["module"] + "." + ABI["class"] + ".Apply", "tp_apply", out / "report.cpp")
    translate(compiler, SDK / "pipelang/Thermal.pipe",
              "TestPipe.Examples.Thermal.Run", "tp_thermal", out / "example.cpp")
    include = source / "sdk/pipeview/model/native/include/pipelang"
    (out / "pipelang").mkdir()
    shutil.copyfile(include / "native_document.hpp", out / "pipelang/native_document.hpp")
    shutil.copytree(source / "src/native/third_party/nlohmann", out / "nlohmann")
    shutil.copyfile(SDK / "tools/CMakeLists.txt", out / "CMakeLists.txt")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    export(args.compiler.resolve(), args.source.resolve(), args.out.resolve())
