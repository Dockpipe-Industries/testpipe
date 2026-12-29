"""Exercise the native package compiler and launcher without requiring a shell."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import urllib.request

root = Path(__file__).resolve().parents[1]
binary = Path(sys.argv[1]).resolve()
dockpipe = Path(sys.argv[2])
if not dockpipe.is_absolute():
    raise ValueError("Supply the absolute DockPipe executable")

with tempfile.TemporaryDirectory() as temporary:
    work = Path(temporary)
    env = dict(os.environ, DOCKPIPE_PACKAGES_ROOT=str(work / "store"),
               DOCKPIPE_GLOBAL_ROOT=str(work / "global"), XDG_STATE_HOME=str(work / "state"),
               XDG_CACHE_HOME=str(work / "cache"))
    package = "qualification-dashboard"
    source = work / package
    project = work / "example Ω"
    config = project / "project.json"

    def invoke(*args):
        return subprocess.check_output(args, cwd=work, env=env, timeout=30)

    invoke(sys.executable, root / "fixtures/configure.py", project)
    invoke(sys.executable, root / "packaging/stage.py", binary, source)
    invoke(dockpipe, "package", "compile", "workflow", "--workdir", work, "--from", source)
    entries = json.loads(invoke(dockpipe, "package", "launch", "--describe", package))["entries"]
    assert entries["cli"]["surface"] == "qt-results-v1"
    assert entries["interactive"]["surface"] == "web"
    launch = [dockpipe, "package", "launch", "--config", config, "--allow"]
    read = "host-exec,read-report"
    run = read + ",run-tests"
    direct = json.loads(invoke(binary, "run", "freezing-point", config))
    assert json.loads(invoke(*launch, read, package, "cli")) == json.loads(invoke(binary, "inspect", config))
    assert json.loads(invoke(*launch, run, package, "run")) == direct
    denied = subprocess.run([*launch, read, package, "run"], cwd=work, env=env,
                            capture_output=True, timeout=10)
    assert denied.returncode and b"run-tests" in denied.stderr

    server = subprocess.Popen([*launch, run + ",loopback", "--watch-stdin", package, "interactive"],
                              cwd=work, env=env, stdout=subprocess.PIPE, stdin=subprocess.PIPE)
    try:
        address = server.stdout.readline().decode().strip()
        assert address.startswith("http://127.0.0.1:")
        request = urllib.request.Request(address + "run", b"freezing-point",
                                         {"Origin": address.rstrip("/"), "X-Dashboard": "run"})
        with urllib.request.urlopen(request, timeout=10) as response:
            assert json.load(response) == direct
    finally:
        server.stdin.close()
        server.wait(timeout=10)
