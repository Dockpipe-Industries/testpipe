"""Stage an isolated workflow source for the existing package compiler."""
import hashlib
from pathlib import Path
import shutil
import sys

source = Path(__file__).parent
binary = Path(sys.argv[1])
destination = Path(sys.argv[2])
destination.mkdir()
scripts = destination / "assets" / "scripts"
scripts.mkdir(parents=True)
legacy = destination.name == "qualification-dashboard"
package = "qualification-dashboard" if legacy else "testpipe"


def stage_text(filename, folder):
    template = source / filename
    output = folder / filename
    output.write_text(template.read_text().replace("testpipe", package))
    shutil.copymode(template, output)


stage_text("inspect.sh", scripts)
shutil.copy2(source / "test.sh", scripts)
stage_text("config.yml", destination)
name = "testpipe.exe" if binary.suffix.lower() == ".exe" else "testpipe"
payload = destination / "assets" / name
shutil.copy2(binary, payload)
digest = hashlib.sha256(payload.read_bytes()).hexdigest()
manifest = (source / "package.yml.in").read_text().replace("name: testpipe", "name: " + package)
manifest = manifest.replace("@EXECUTABLE@", name)
(destination / "package.yml").write_text(manifest.replace("@SHA256@", digest))
