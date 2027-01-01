"""Exercise the exported PipeLang application against a disposable project."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def run(*arguments, expected=0):
    completed = subprocess.run(
        [binary, *arguments, config], capture_output=True, text=True, timeout=10
    )
    if completed.returncode != expected:
        raise AssertionError((completed.returncode, completed.stderr))
    if expected == 2:
        assert not completed.stdout
        return None
    return json.loads(completed.stdout)


def save():
    config.write_text(json.dumps(project), encoding="utf-8")


binary = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    config = root / "example Ω.json"
    marker = root / "marker"
    case = dict(id="run-me", seconds=3, argv=[
        sys.executable, "-c",
        "from pathlib import Path; Path('marker').write_text('ok'); print('proof')"
    ])
    project = dict(schema=1, project="Inventory", tests=[case], defaultTest="run-me")
    save()
    assert run("inspect")["results"] == []
    run("unknown", expected=2)
    run("run", "missing", expected=2)
    run("run-default", "unexpected", expected=2)
    assert not marker.exists()

    # Empty arguments are valid. The bound includes the executable.
    original = case["argv"]
    at_limit = original + [""] * (128 - len(original))
    case["argv"] = at_limit
    save()
    assert run("inspect")["results"] == []
    for invalid in ([], ["relative"], original + [None], original + ["a\0b"], at_limit + [""]):
        case["argv"] = invalid
        save()
        run("run-default", expected=2)
        assert not marker.exists()
    case["argv"] = original
    save()
    report = run("run-default")
    assert marker.read_text() == "ok"
    assert report["results"][0]["outcome"] == "passed"
    assert "proof" in report["results"][0]["evidence"][0]["text"]
    marker.unlink()
    project["report"] = "results.json"
    evidence = root / "results.json"
    evidence.write_text(json.dumps(report))
    save()
    assert run("inspect") == report
    assert not marker.exists()
    assert len(run("run", "run-me")["results"]) == 1
    marker.unlink()
    # These pairs would collide if the index joined the two IDs with a slash.
    local = report["results"][0]
    imported = [
        dict(local, target="lab/Ω", test="unit"),
        dict(local, target="lab", test="Ω/unit"),
        dict(local, target="other", test="run-me"),
    ]
    report["results"] = [*imported, dict(local, outcome="failed")]
    evidence.write_text(json.dumps(report), encoding="utf-8")
    updated = run("run-default")["results"]
    assert updated[:-1] == imported
    assert updated[-1]["target"] == "local"
    assert updated[-1]["outcome"] == "passed"
    marker.unlink()
    report["results"].append(report["results"][0])
    evidence.write_text(json.dumps(report))
    run("run-default", expected=2)
    assert not marker.exists()
    project.pop("report")
    project["tests"].append(case)
    save()
    run("run-default", expected=2)
    project["tests"].pop()
    case["seconds"] = 301
    save()
    run("run-default", expected=2)
    assert not marker.exists()
    case["seconds"] = 1
    case["argv"] = [sys.executable, "-c", "import time; time.sleep(5)"]
    save()
    assert run("run-default", expected=1)["results"][0]["outcome"] == "timeout"
    case["argv"] = [sys.executable, "-c", "raise SystemExit(4)"]
    save()
    assert run("run-default", expected=1)["results"][0]["outcome"] == "failed"

    # A session accepts only catalog identifiers. Reject a stale project,
    # malformed state and competing writers before starting a child.
    case["argv"] = [sys.executable, "-c", "from pathlib import Path; Path('marker').touch()"]
    # Discovery appends a CTest flag. Reject the expanded command before spawning.
    project["adapters"] = [
        dict(id="overflow", kind="ctest", argv=at_limit, seconds=3)
    ]
    project["revision"] = "one"
    save()
    directory = Path(str(config) + ".explorer")
    history = directory / "history.json"
    with subprocess.Popen([binary, "explore", config], text=True, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, encoding="utf-8") as session:
        def request(action, **fields):
            print(json.dumps(dict(action=action, **fields)), file=session.stdin, flush=True)
            return json.loads(session.stdout.readline())

        initial = request("view")
        assert initial["history"] == []
        assert [entry["id"] for entry in initial["catalog"]] == ["run-me"]
        assert not directory.exists()
        assert "error" in request("discover")
        assert not marker.exists()
        assert request("view") == initial
        assert "error" in request("run", id="not-a-test", argv=case["argv"])
        assert "error" in request("create", campaign="broken", tests=["run-me", "run-me"])
        assert not history.exists()
        writer = directory / "writer"
        writer.mkdir()
        assert "error" in request("run", id="run-me")
        writer.rmdir()
        history.write_text('{"unrelated": true}')
        assert "error" in request("run", id="run-me")
        assert json.loads(history.read_text()) == {"unrelated": True}
        history.unlink()
        request("create", campaign="sample", tests=["run-me"])
        assert "error" in request("next", campaign="sample", id=123)
        project["revision"] = "two"
        save()
        assert "error" in request("next", campaign="sample")
        assert not marker.exists()
        session.stdin.close()
        assert session.wait(timeout=5) == 0

    # A later duplicate must roll back the entire discovery, including
    # entries accepted earlier in that same request.
    suite = dict(id="suite", kind="pipelang", argv=case["argv"], seconds=3)
    for adapters in (
        [dict(suite, cases=["new", "new"])],
        [dict(suite, cases=["first"]), dict(suite, cases=["second"])],
    ):
        project["adapters"] = adapters
        save()
        actions = ["view", "discover", "view"]
        requests = "".join(json.dumps({"action": action}) + "\n" for action in actions)
        output = subprocess.check_output(
            [binary, "explore", config], input=requests, encoding="utf-8", timeout=10
        )
        before, rejected, after = map(json.loads, output.splitlines())
        assert [entry["id"] for entry in before["catalog"]] == ["run-me"]
        assert "error" in rejected
        assert after == before
        assert not marker.exists()
