"""Write an example project with this host's absolute Python executable."""
import json
from pathlib import Path
import shutil
import sys

source = Path(__file__).resolve().parent
destination = Path(sys.argv[1])
destination.mkdir(parents=True)
for filename in ("results.json", "converter.py"):
    shutil.copyfile(source / filename, destination / filename)
project = json.loads((source / "project.json").read_text())
project["tests"][0]["argv"][0] = sys.executable
(destination / "project.json").write_text(json.dumps(project, indent=2), encoding="utf-8")
