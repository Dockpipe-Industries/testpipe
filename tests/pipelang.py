"""Exercise a compiled PipeLang policy consumer through the real case adapter."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as directory:
    config = Path(directory) / "project.json"
    cases = ["retry", "revision"]
    suite = dict(id="policy", kind="pipelang", argv=[str(Path(sys.argv[2]).resolve())],
                 seconds=10, cases=cases)
    config.write_text(json.dumps(dict(schema=1, project="Policy", adapters=[suite])))
    requests = [dict(action="discover")] + [dict(action="run", id="policy/" + name) for name in cases]
    result = subprocess.check_output([sys.argv[1], "explore", config], text=True, timeout=25,
                                     input="".join(json.dumps(request) + "\n" for request in requests))
    replies = [json.loads(line) for line in result.splitlines()]
    assert len(replies) == 3
    assert [row["outcome"] for row in replies[-1]["results"]] == ["passed", "passed"]
