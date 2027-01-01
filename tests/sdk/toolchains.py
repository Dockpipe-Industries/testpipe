"""Prepare pinned Lua and Kotlin tools in the hosted job's scratch directory."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
from zipfile import ZipFile


def fetch(url, digest, path):
    subprocess.run(["curl", "--retry", "3", "-fsSL", url, "-o", path], check=True, timeout=300)
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise RuntimeError(f"Digest mismatch for {path.name}")


work = Path(os.environ["RUNNER_TEMP"]) / "testpipe-tools"
work.mkdir()
lua = work / "lua.tgz"
fetch("https://www.lua.org/ftp/lua-5.4.8.tar.gz",
      "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae", lua)
with tarfile.open(lua) as archive:
    archive.extractall(work, filter="data")
sources = sorted(p.name for p in (work / "lua-5.4.8/src").glob("*.c") if p.name != "luac.c")
compiler = shutil.which("gcc") or "clang"
subprocess.run([compiler, "-O1", "-DLUA_USE_POSIX" if os.name != "nt" else "-DLUA_USE_WINDOWS", *sources, "-o", work / ("lua.exe" if os.name == "nt" else "lua"), "-lm"],
               cwd=work / "lua-5.4.8/src", check=True, timeout=180)
with open(os.environ["GITHUB_PATH"], "a", encoding="utf-8") as paths:
    print(work, file=paths)

kotlin = work / "kotlin.zip"
fetch("https://github.com/JetBrains/kotlin/releases/download/v2.3.0/kotlin-compiler-2.3.0.zip",
      "ea16ab1cab29d419bf41b60ecc0e305d449fa661d9c05fbcc5b2a6672505456a", kotlin)
with ZipFile(kotlin) as archive:
    archive.extractall(work)
tool = work / "kotlinc/bin" / ("kotlinc.bat" if os.name == "nt" else "kotlinc")
tool.chmod(0o755)
with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as env:
    print(f"KOTLINC={tool}", file=env)
