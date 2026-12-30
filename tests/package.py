"""Check the PipeLang staging entry using only disposable inputs."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

command = Path(sys.argv[1]).resolve()
packager = command.with_name("testpipe-package" + command.suffix)
plan = json.loads(subprocess.check_output([packager]))
assert plan["command"] == command.stem
assert plan["packager"] == packager.stem

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    for suffix in ("", ".exe"):
        payload = root / ("fixture" + suffix)
        payload.write_bytes(b"fixture payload")
        stage = root / ("stage" + suffix)
        subprocess.run([packager, payload, stage], check=True)
        installed = stage / "assets" / ("testpipe" + suffix)
        assert installed.read_bytes() == payload.read_bytes()
        manifest = (stage / "package.yml").read_text()
        assert "executable: assets/testpipe" + suffix + "\n" in manifest
        assert hashlib.sha256(payload.read_bytes()).hexdigest() in manifest
        assert (stage / "config.yml").is_file()

        payload.write_bytes(b"changed")
        attempt = subprocess.run([packager, payload, stage], capture_output=True)
        assert attempt.returncode != 0
        assert installed.read_bytes() == b"fixture payload"

    missing = subprocess.run([packager, root / "absent", root / "unused"], capture_output=True)
    assert missing.returncode != 0
    assert not (root / "unused").exists()
    assert not list(root.glob("*.pending"))
