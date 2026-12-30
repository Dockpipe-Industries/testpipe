"""Exercise read-only widget projections against local history in an isolated project."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()


def read(action, expected=0):
    completed = subprocess.run(
        [binary, action, config], text=True, capture_output=True, timeout=5, encoding="utf-8"
    )
    assert completed.returncode == expected, completed.stderr
    if expected:
        assert not completed.stdout
        return None
    assert "argv" not in completed.stdout and "hidden detail" not in completed.stdout
    return json.loads(completed.stdout)


with tempfile.TemporaryDirectory() as root:
    project = Path(root)
    config = project / "tests.json"
    marker = project / "marker"
    case = dict(id="example", seconds=2, argv=[
        sys.executable, "-c", "from pathlib import Path; Path('marker').touch()"
    ])
    config.write_text(json.dumps(dict(schema=1, project="Inventory", tests=[case])))
    folder = project / "tests.json.explorer"
    for action in ("recent", "campaigns"):
        assert read(action)["results"] == []
    assert not folder.exists()
    folder.mkdir()
    file = folder / "history.json"
    attempts = [
        dict(result=dict(test=f"suite/{index}", outcome="passed", detail="hidden detail"))
        for index in range(7)
    ]
    groups = {"Single": dict(status="ready", tests=["a"]), "Two": dict(status="paused", tests=["b", "c"])}
    state = dict(schema=1, project="Inventory", history=attempts, campaigns=groups)
    file.write_text(json.dumps(state))
    original = file.read_bytes()
    assert [row["test"] for row in read("recent")["results"]] == [f"suite/{i}" for i in range(6, 1, -1)]
    assert [row["test"] for row in read("campaigns")["results"]] == ["Single  ·  1 test", "Two  ·  2 tests"]
    assert file.read_bytes() == original
    file.write_text(json.dumps(dict(state, project="Different")))
    read("recent", 2)
    read("campaigns", 2)
    file.write_text(json.dumps(dict(state, history=[{}])))
    read("recent", 2)
    assert not marker.exists()
