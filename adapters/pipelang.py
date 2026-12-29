"""Convert a rendered offline snapshot or impact.json. Never execute the HTML."""
import base64
import collections
import hashlib
import json
from pathlib import Path
import re
import sys

OUTCOMES = {
    "partial": "unknown",
    "untested on this candidate": "unknown",
    "failed in simulation": "failed",
    "physical evidence required": "blocked",
    "test host requires JavaScript": "blocked",
    "passed": "passed",
    "blocked": "blocked",
}


def unpack(html, name):
    pattern = rb'<script type="application/octet-stream" id="' + name + rb'">\s*([^<]+)</script>'
    matches = re.findall(pattern, html)
    if len(matches) != 1:
        raise ValueError("Missing or duplicate snapshot section")
    return base64.b64decode(matches[0].strip(), validate=True)


def convert(file):
    if file.is_dir():
        file = file / "impact.json"
    if file.stat().st_size > 32 * 1024 * 1024:
        raise ValueError("Snapshot exceeds 32 MiB")
    raw = file.read_bytes()
    metadata = {}
    if file.suffix == ".html":
        metadata = json.loads(unpack(raw, b"metadata"))
        raw = unpack(raw, b"snapshot")
        if hashlib.sha256(raw).hexdigest() != metadata["digest"]:
            raise ValueError("Snapshot digest mismatch")
    matrix = json.loads(raw)
    targets = {}
    for row in matrix["targets"]:
        target = row["target"]
        if not all(isinstance(target[key], str) for key in ("id", "owner", "profile")):
            raise ValueError("Invalid target")
        targets[target["id"]] = target
    if len(targets) != 35 or len(matrix["targets"]) != 35:
        raise ValueError("Expected 35 distinct targets")
    if not isinstance(matrix["promotion"], bool) or not isinstance(matrix["sourceRevision"], str):
        raise ValueError("Missing revision or promotion disposition")

    results = []
    seen = set()
    desktop = collections.Counter()
    for item in matrix["operations"]:
        target = item["target"]
        test = item["operation"]
        if (target, test) in seen or not isinstance(item["open"], bool):
            raise ValueError("Duplicate or invalid operation")
        seen.add((target, test))
        if test.startswith("desktop-story-"):
            desktop[test] += 1
        if not all(isinstance(item[key], list) for key in ("candidate", "earlier")):
            raise ValueError("Invalid evidence")
        evidence = [
            {"label": key, "text": json.dumps(item[key], indent=2)}
            for key in ("candidate", "reviewEvidence", "earlier", "baselineDisposition")
            if key in item
        ]
        story = metadata.get("stories", {}).get(test, "")
        disposition = "open" if item["open"] else "closed"
        detail = " · ".join(filter(None, [
            item["status"], disposition, story, targets[target]["profile"], targets[target]["owner"]
        ]))
        results.append(dict(target=target, test=test, outcome=OUTCOMES[item["status"]],
                            detail=detail, evidence=evidence))
    if len(results) != 1158 or {target for target, _ in seen} != targets.keys():
        raise ValueError("Incomplete operation matrix")
    if sum(desktop.values()) != 371 or set(desktop.values()) != {7}:
        raise ValueError("Incomplete desktop matrix")
    context = {key: metadata[key] for key in ("workers", "checks", "time", "digest") if key in metadata}
    context.update(revision=matrix["sourceRevision"], promotion=matrix["promotion"])
    return dict(schema=1, project="PipeLang", context={key: json.dumps(value, indent=2) for key, value in context.items()}, results=results)


if __name__ == "__main__":
    report = json.dumps(convert(Path(sys.argv[1])), ensure_ascii=False)
    if len(report.encode()) >= 32 * 1024 * 1024:
        raise ValueError("Converted report exceeds 32 MiB")
    print(report)
