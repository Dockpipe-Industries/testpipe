import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "sdk/python"))
from testpipe import Evidence, Result, report

expected = report("Thermal", [Result("local", "freeze", "passed", [Evidence("output", "0 C")])])
assert json.loads(subprocess.check_output([sys.argv[2]])) == expected
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    if shutil.which("go"):
        env = dict(os.environ, GOWORK="off", GOPROXY="off")
        consumer = work / "consumer"
        shutil.copytree(root / "sdk/go", consumer)
        subprocess.run(["go", "mod", "init", "github.com/Dockpipe-Industries/testpipe/sdk/go"],
                       cwd=consumer, env=env, check=True, timeout=10)
        raw = subprocess.check_output(["go", "run", "./example"], cwd=consumer, env=env, timeout=90)
        assert json.loads(raw) == expected
    project = work / "project.json"
    project.write_text(json.dumps(dict(schema=1, project="Thermal", report="results.json")))
    results = work / "results.json"
    results.write_text(json.dumps(expected))
    inspected = json.loads(subprocess.check_output([sys.argv[1], "inspect", project]))
    assert inspected["results"][0]["evidence"] == expected["results"][0]["evidence"]
    if shutil.which("node"):
        subprocess.run(["node", root / "tests/reporter.cjs", results], check=True)
        inspected = json.loads(subprocess.check_output([sys.argv[1], "inspect", project]))
        assert inspected["results"][0]["outcome"] == "timeout"
