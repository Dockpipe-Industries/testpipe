"""Run isolated native adapter and campaign checks, optionally via an installed package."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parents[1]


def verify(work, command):
    process = subprocess.Popen(command, cwd=work, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               text=True, encoding="utf-8")

    def request(action, error=False, **fields):
        print(json.dumps(dict(action=action, **fields)), file=process.stdin, flush=True)
        reply = json.loads(process.stdout.readline())
        assert ("error" in reply) == error, reply.get("error")
        return reply

    try:
        assert not request("view")["history"]
        catalog = request("discover")["catalog"]
        assert len(catalog) == len(adapters), catalog
        assert all("argv" not in case for case in catalog)
        ids = [case["id"] for case in catalog]
        campaign = "Smoke"
        view = request("create", campaign=campaign, tests=ids)
        assert not view["history"]
        request("create", campaign=campaign, tests=ids, error=True)
        request("run", id="unknown", error=True)
        request("next", campaign=campaign, id="stale", error=True)
        for index, case in enumerate(ids):
            view = request("next", campaign=campaign)
            record = view["history"][-1]
            result = record["result"]
            assert result["test"] == case, result
            assert result["outcome"] == "passed", result
            assert record["durationMs"] >= 0
            if not index:
                request("pause", campaign=campaign)
        assert view["campaigns"][campaign]["status"] == "complete"
        request("next", campaign=campaign, error=True)
        request("retry", campaign=campaign, id=ids[0], error=True)
        (work / "fail").touch()
        assert request("run", campaign=campaign, id=ids[0])["history"][-1]["result"]["outcome"] == "failed"
        (work / "fail").unlink()
        retried = request("retry", campaign=campaign, id=ids[0])
        assert retried["history"][-1]["result"]["outcome"] == "passed"
        assert len(retried["history"]) == len(ids) + 2
        request("create", campaign="Stop", tests=ids)
        request("cancel", campaign="Stop")
        request("next", campaign="Stop", error=True)
        print("Verified", ids, flush=True)
    finally:
        process.stdin.close()
        assert process.wait(timeout=8) == 0

    changed = dict(config, revision="changed")
    path.write_text(json.dumps(changed))
    response = subprocess.check_output(command, cwd=work, text=True, input='{"action":"view","campaign":"Smoke"}\n'
                                       '{"action":"run","campaign":"Smoke","id":"unit/test_math.Math.test_add"}\n')
    history, denied = map(json.loads, response.splitlines())
    assert len(history["history"]) == len(ids) + 2
    assert "Revision" in denied["error"]


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    path = work / "tests.json"
    (work / "test_math.py").write_text("""import unittest
from pathlib import Path

class Math(unittest.TestCase):
    def test_add(self):
        self.assertFalse(Path("fail").exists())
""")
    (work / "consumer.py").write_text('import sys\nassert sys.argv[1:] == ["math.add"]\n')
    adapters = [
        dict(id="unit", kind="unittest", argv=[sys.executable], seconds=10),
        dict(id="pipe", kind="pipelang", argv=[sys.executable, "consumer.py"], cases=["math.add"], seconds=10)
    ]
    if shutil.which("ctest"):
        example = os.environ.get("TESTPIPE_NATIVE_EXAMPLE", str(binary))
        args = "" if "TESTPIPE_NATIVE_EXAMPLE" in os.environ else ' "inspect" "tests.json"'
        command = f'add_test("native.case" "{Path(example).as_posix()}"{args})\n'
        (work / "CTestTestfile.cmake").write_text(command)
        adapters.append(dict(id="cpp", kind="ctest", argv=[shutil.which("ctest")], seconds=10))
    if shutil.which("go"):
        (work / "go.mod").write_text("module example.com/unit\n\ngo 1.20\n")
        (work / "math_test.go").write_text('package unit\nimport "testing"\nfunc TestAdd(t *testing.T) {}\n')
        adapters.append(dict(id="go", kind="go", argv=[shutil.which("go")], seconds=60))
    if os.environ.get("TEST_PYTEST"):
        adapters.append(dict(id="py", kind="pytest", argv=[sys.executable], seconds=20))
    if os.environ.get("PLAYWRIGHT_CLI"):
        (work / "demo.spec.js").write_text("""const {test, expect} = require("playwright/test");
test("navigation", async ({page}) => {
    await page.setContent("<p>Hello</p>");
    await expect(page.locator("p")).toHaveText("Hello");
});
""")
        adapters.append(dict(id="browser", kind="playwright", seconds=30,
                             argv=[shutil.which("node"), os.environ["PLAYWRIGHT_CLI"]]))
    config = dict(schema=1, project="Calculator", revision="demo", adapters=adapters)
    path.write_text(json.dumps(config))
    command = [binary, "explore", path]
    if len(sys.argv) > 2:
        cli = Path(sys.argv[2]).resolve()
        os.environ.update(DOCKPIPE_PACKAGES_ROOT=str(work / "store"), DOCKPIPE_GLOBAL_ROOT=str(work / "global"))
        subprocess.check_call([binary.with_name("testpipe-package" + binary.suffix), binary, work / "source"])
        subprocess.check_call([cli, "package", "compile", "workflow", "--from", "source", "--workdir", "."], cwd=work)
        command = [cli, "package", "launch", "--config", path, "--allow",
                   "host-exec,read-report,run-tests,write-history", "testpipe", "explorer"]
    verify(work, command)


def check_collector(count, accepted, padding=0):
    with tempfile.TemporaryDirectory() as directory:
        project = Path(directory) / "tests.json"
        collector = f"print(' ' * {padding})\nfor i in range({count}): print('TestCase', i, sep='')\nprint('ok example')"
        adapter = dict(id="example", kind="go", argv=[sys.executable, "-c", collector],
                       package=".", seconds=10)
        project.write_text(json.dumps(dict(schema=1, project="Boundary", adapters=[adapter])))
        output = subprocess.check_output([binary, "explore", project],
                                         input='{"action":"discover"}\n', text=True, timeout=30)
        response = json.loads(output)
        if accepted:
            assert len(response["catalog"]) == count, response.get("error")
            assert response["catalog"][-1]["id"] == f"example/TestCase{count - 1}"
        else:
            assert "error" in response, count


for case_count in (512, 513, 1024, 1025, 4096):
    check_collector(case_count, True)
check_collector(4097, False)
# Only one case, but the output limit cuts the listing before it arrives.
check_collector(1, False, padding=65536)


def dispatch(project, action, **fields):
    request = json.dumps(dict(action=action, **fields)) + "\n"
    output = subprocess.check_output([binary, "explore", project],
                                     input=request, text=True, timeout=60)
    return json.loads(output)


with tempfile.TemporaryDirectory() as directory:
    project = Path(directory) / "tests.json"
    project.write_text(json.dumps(dict(schema=1, project="History", revision="v1", tests=[
        dict(id="one", argv=[sys.executable, "-c", "print('***Skipped')"], seconds=10)
    ])))

    first = dispatch(project, "run", id="one")["history"][0]
    assert first["result"]["outcome"] == "passed"
    dispatch(project, "create", campaign="Example", tests=["one"])
    history = Path(str(project) + ".explorer") / "history.json"
    state = json.loads(history.read_text())
    state["history"] = [first] * 1024
    history.write_text(json.dumps(state))
    assert "error" in dispatch(project, "run", id="one")
    assert dispatch(project, "pause", campaign="Example")["campaigns"]["Example"]["status"] == "paused"
    assert dispatch(project, "cancel", campaign="Example")["campaigns"]["Example"]["status"] == "cancelled"


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    project = root / "tests.json"
    marker = root / "started"
    command = [sys.executable, "-c", "from pathlib import Path; Path('started').touch()"]
    project.write_text(json.dumps(dict(schema=1, project="Capacity", revision="v1", tests=[
        dict(id="one", argv=command, seconds=10)
    ])))
    dispatch(project, "create", campaign="Capacity", tests=["one"])
    history = Path(str(project) + ".explorer") / "history.json"
    state = json.loads(history.read_text())
    nested = "x" * 65536
    for _ in range(256):
        nested = [nested]
    state["metadata"] = nested
    history.write_text(json.dumps(state))
    assert "error" in dispatch(project, "run", id="one")
    assert not marker.exists()
    # A small row count can still exhaust the byte budget, including JSON escaping.
    state["metadata"] = ['"' * 32768] * 380
    history.write_text(json.dumps(state))
    assert history.stat().st_size < 24 * 1024 * 1024
    before = history.read_bytes()
    assert "error" in dispatch(project, "run", id="one")
    assert "error" in dispatch(project, "next", campaign="Capacity")
    assert not marker.exists()
    assert history.read_bytes() == before
    assert dispatch(project, "pause", campaign="Capacity")["campaigns"]["Capacity"]["status"] == "paused"
    assert dispatch(project, "cancel", campaign="Capacity")["campaigns"]["Capacity"]["status"] == "cancelled"
    state["metadata"] = ["x" * 65536] * 370
    history.write_text(json.dumps(state))
    assert dispatch(project, "run", id="one")["history"][0]["result"]["outcome"] == "passed"
    assert marker.exists()
