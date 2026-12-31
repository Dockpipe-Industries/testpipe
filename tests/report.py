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
if shutil.which("go"):
    env = dict(os.environ, GOWORK="off", GOPROXY="off")
    raw = subprocess.check_output(["go", "run", "./example"], cwd=root / "sdk/go", env=env, timeout=90)
    assert json.loads(raw) == expected
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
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

    row = expected["results"][0]
    row["evidence"][0]["text"] = "left\x00right"
    results.write_text(json.dumps(expected))
    inspected = json.loads(subprocess.check_output([sys.argv[1], "inspect", project]))
    assert inspected["results"][0]["evidence"] == row["evidence"]

    for invalid in (dict(expected, context=[]), dict(expected, context={"key": 1}),
                    dict(expected, results=[dict(row, detail=123)]),
                    dict(expected, results=[dict(row, evidence=[dict(label="log", text=None)])])):
        results.write_text(json.dumps(invalid))
        assert subprocess.run([sys.argv[1], "inspect", project], timeout=10).returncode != 0
