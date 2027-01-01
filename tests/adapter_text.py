"""Exercise generated adapter commands against predictable native process output."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


GO_NAME = "TestMath.A+B[0]"
CPP_NAME = "suite.Ω (x+y) [a] ^$|{}*?\\"
PYTHON_NAME = "C:/tests/test_math.py::TestMath::test_scale[Ω]"
BROWSER_NAME = "Checkout (cart) adds [1]+"
BROWSER_FILE = "ui/cart.spec.ts"


def emit(value):
    sys.stdout.buffer.write(value.encode("utf-8"))


def runner(kind, args):
    if kind == "go":
        if "-list" in args:
            emit("\r\n" + GO_NAME + "\r\n\nok package")
            return
        assert args == ["test", "-json", "-count=1", "-run", r"^TestMath\.A\+B\[0\]$", "."]
        emit("not JSON\r\n\n" + json.dumps({"Test": GO_NAME, "Action": "skip"}))
    elif kind == "pytest":
        if "--collect-only" in args:
            emit("  ignored::row\r\n\n" + PYTHON_NAME + "\r\n1 test collected")
            return
        assert args[-2:] == ["--", PYTHON_NAME]
        emit("1 passed")
    elif kind == "playwright":
        if "--list" in args:
            spec = dict(file=BROWSER_FILE, line=17, title="adds [1]+", tests=[dict(projectName="Web")])
            print(json.dumps(dict(errors=[], suites=[dict(title="Checkout (cart)", specs=[spec])])))
            return
        assert args[-4:] == [
            "--grep", r"Checkout \(cart\) adds \[1\]\+(?: @.*)?$",
            r"ui/cart\.spec\.ts:17", "--project=Web",
        ]
        print(json.dumps(dict(stats=dict(skipped=0, expected=1, flaky=0))))
    elif kind in ("ctest", "pipelang"):
        if args == ["--show-only=json-v1"]:
            print(json.dumps(dict(tests=[dict(name=CPP_NAME)])))
            return
        assert args[-2:] == ["-R", r"^suite\.Ω \(x\+y\) \[a\] \^\$\|\{\}\*\?\\$"]
        emit("passed")
    else:
        raise ValueError(kind)


def verify(binary, directory):
    expected = {
        "go/" + GO_NAME: "skipped",
        "ctest/" + CPP_NAME: "passed",
        "pipelang/" + CPP_NAME: "passed",
        "pytest/" + PYTHON_NAME: "passed",
        "playwright/Web/" + BROWSER_NAME: "passed",
    }
    adapters = []
    for kind in ("go", "ctest", "pipelang", "pytest", "playwright"):
        command = [sys.executable, str(Path(__file__).resolve()), "--runner", kind]
        adapters.append(dict(id=kind, kind=kind, seconds=10, argv=command))
    project = dict(schema=1, project="Adapter records", revision="one", adapters=adapters)
    config = directory / "project.json"
    config.write_text(json.dumps(project), encoding="utf-8")
    requests = [dict(action="discover")]
    requests.extend(dict(action="run", id=name) for name in expected)
    response = subprocess.check_output(
        [binary, "explore", config],
        input="".join(json.dumps(item) + "\n" for item in requests),
        encoding="utf-8",
        timeout=40,
    )
    first, *runs = map(json.loads, response.splitlines())
    assert [entry["id"] for entry in first["catalog"]] == list(expected), first
    sources = {entry["id"]: entry["source"] for entry in first["catalog"]}
    assert sources["pytest/" + PYTHON_NAME] == "C:/tests/test_math.py"
    assert len(runs) == len(expected)
    for name, run in zip(expected, runs):
        result = run["history"][-1]["result"]
        assert result["test"] == name and result["outcome"] == expected[name], result


if __name__ == "__main__":
    if sys.argv[1] == "--runner":
        runner(sys.argv[2], sys.argv[3:])
    else:
        with tempfile.TemporaryDirectory() as temporary:
            verify(Path(sys.argv[1]).resolve(), Path(temporary))
