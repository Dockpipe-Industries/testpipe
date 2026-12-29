import base64
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request

binary = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parents[1]



def command(*args, code=0):
    result = subprocess.run(args, capture_output=True, timeout=10)
    assert result.returncode == code, (args, result.stderr)
    return result.stdout


def snapshot(directory):
    ids = [f"target-{i}" for i in range(35)]
    targets = [{"target": dict(id=name, owner="team", profile="ci")} for name in ids]
    operations = []
    for index in range(1158):
        name = f"case-{index}"
        if index < 371:
            name = f"desktop-story-{index // 7}"
        operations.append(dict(target=ids[index % 35], operation=name,
                               status="physical evidence required", open=True,
                               candidate=["log.txt"], earlier=[]))
    raw = json.dumps(dict(targets=targets, operations=operations, sourceRevision="demo",
                          promotion=False)).encode()
    meta = json.dumps({"digest": hashlib.sha256(raw).hexdigest(), "checks": 42}).encode()
    html = directory / "index.html"
    html.write_text("".join(
        f'<script type="application/octet-stream" id="{name}">\n{base64.b64encode(data).decode()}</script>'
        for name, data in [("snapshot", raw), ("metadata", meta)]
    ))
    adapter = root / "adapters/pipelang.py"
    report = directory / "results.json"
    report.write_bytes(command(sys.executable, adapter, html))
    project = directory / "project.json"
    project.write_text(json.dumps(dict(schema=1, project="PipeLang", report=report.name)))
    data = json.loads(command(binary, "inspect", project))
    assert len(data["results"]) == 1158 and data["context"]["checks"] == "42"
    assert data["results"][0]["outcome"] == "blocked"
    matrix_file = directory / "impact.json"
    matrix_file.write_bytes(raw)
    direct = json.loads(command(sys.executable, adapter, directory))
    assert data["results"] == direct["results"]
    invalid = json.loads(raw)
    invalid["operations"][-1] = invalid["operations"][0]
    matrix_file.write_text(json.dumps(invalid))
    command(sys.executable, adapter, matrix_file, code=1)
    html.write_text(html.read_text().replace(base64.b64encode(raw).decode(), "e30="))
    command(sys.executable, adapter, html, code=1)


def server(mode, fixture, cli):
    with subprocess.Popen([binary, mode, fixture], stdout=subprocess.PIPE, text=True) as process:
        try:
            url = process.stdout.readline().strip()
            assert url.startswith("http://127.0.0.1:")
            page = urllib.request.urlopen(url, timeout=5).read()
            assert b"@REPORT@" not in page
            headers = {"Origin": url.rstrip("/"), "X-Dashboard": "run"}

            def post(test, expected, fields):
                request = urllib.request.Request(url + "run", test.encode(), fields)
                try:
                    with urllib.request.urlopen(request, timeout=8) as response:
                        assert expected == response.status
                        return json.load(response)
                except urllib.error.HTTPError as error:
                    assert expected == error.code

            post("freezing-point", 403, {})
            post("freezing-point", 403, dict(headers, Origin="https://example.org"))
            if mode == "serve":
                post("freezing-point", 403, headers)
            else:
                post("unknown", 400, headers)
                assert post("freezing-point", 200, headers) == cli
        finally:
            process.terminate()
            process.wait(timeout=5)


with tempfile.TemporaryDirectory() as name:
    directory = Path(name)
    example = directory / "sample Ω"
    command(sys.executable, root / "fixtures/configure.py", example)
    fixture = example / "project.json"
    cli = json.loads(command(binary, "run", "freezing-point", fixture))
    assert cli == json.loads(command(binary, "run-default", fixture))
    assert cli["results"][-1]["outcome"] == "passed"
    assert len(json.loads(command(binary, "inspect", fixture))["results"]) == 2
    command(binary, "run", "not-configured", fixture, code=2)
    assert b"@REPORT@" not in command(binary, "export", fixture)
    snapshot(directory)
    arguments = ["$(exit 1)", "", 'a "quoted" value', "end" + chr(92), "Ω"]
    config = directory / "test.json"
    config.write_text(json.dumps(dict(schema=1, project="demo", tests=[
        dict(id="timeout", argv=[sys.executable, "-c", "import time; time.sleep(20)"], seconds=1),
        dict(id="failure", argv=[sys.executable, "-c", "raise SystemExit(3)"], seconds=1),
        dict(id="verbose", argv=[sys.executable, "-c", "print('x' * 100000)"], seconds=5),
        dict(id="literal", argv=[sys.executable, "-c", "import sys, json; print(json.dumps(sys.argv[1:]))", *arguments], seconds=1),
    ])))
    verbose = json.loads(command(binary, "run", "verbose", config))
    log = verbose["results"][0]["evidence"][0]["text"]
    assert log == "x" * 65536 + "\n[output truncated]"
    literal = json.loads(command(binary, "run", "literal", config))
    assert json.loads(literal["results"][0]["evidence"][0]["text"]) == arguments
    for test, expected in [("timeout", "timeout"), ("failure", "failed")]:
        report = json.loads(command(binary, "run", test, config, code=1))
        assert report["results"][0]["outcome"] == expected
    for invalid in [
        dict(id="relative", argv=["python3"], seconds=1),
        dict(id="unbounded", argv=[sys.executable], seconds=0),
        dict(id="slow", argv=[sys.executable], seconds=301),
    ]:
        config.write_text(json.dumps(dict(schema=1, project="demo", tests=[invalid])))
        command(binary, "inspect", config, code=2)
    config.write_text('{"schema":2,"project":"demo"}')
    command(binary, "inspect", config, code=2)
    server("serve", fixture, cli)
    server("serve-local", fixture, cli)
