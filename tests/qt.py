import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
probe, binary = sys.argv[1:3]
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", TEST_PROGRAM=binary,
               TEST_CONFIG=str(work / "example/project.json"), TEST_PACKAGE="",
               DOCKPIPE_PACKAGES_ROOT=str(work / "store"), DOCKPIPE_GLOBAL_ROOT=str(work / "global"))

    def run(*args):
        return subprocess.check_output(args, cwd=work, env=env, timeout=25)

    run(sys.executable, root / "fixtures/configure.py", work / "example")
    subprocess.run([probe], cwd=work, env=env, timeout=25, check=True)
    if len(sys.argv) > 3:
        cli = sys.argv[3]
        run(sys.executable, root / "packaging/stage.py", binary, work / "source")
        run(cli, "package", "compile", "workflow", "--from", "source", "--workdir", ".")
        packages = json.loads(run(cli, "package", "list", "--format", "json"))["packages"]
        package = next(item for item in packages if item.get("standalone") and item["source"] == "Project")
        env.update(TEST_PROGRAM=cli, TEST_PACKAGE=package["name"], TEST_ARCHIVE=package["path"])
        subprocess.run([probe], cwd=work, env=env, timeout=25, check=True)
