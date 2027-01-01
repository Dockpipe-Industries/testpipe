"""Check ownership, rollback, boundaries and the installed C ABI."""
from ctypes import byref, c_char_p, c_void_p
import json
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(sys.argv[1]).resolve() / "share/testpipe/sdk/python"))
from testpipe_native import Report, ReportError, load


def rejects(status, operation, *args):
    try:
        operation(*args)
    except ReportError as error:
        assert error.status == status, error.status
    else:
        raise AssertionError(f"Expected status {status}")


api = load(os.environ["TESTPIPE_SDK_LIBRARY"])
owner = c_void_p(1)
assert api.tp_v1_create(None, byref(owner)) == 1 and not owner
assert api.tp_v1_create(b"\xff", byref(owner)) == 1 and not owner
assert api.tp_v1_create(b"X", None) == 1
assert api.tp_v1_create(b"X", byref(owner)) == 0 and owner
output = c_char_p(b"old")
assert api.tp_v1_finish(None, byref(output)) == 1 and output.value is None
assert api.tp_v1_finish(owner, None) == 1
assert api.tp_v1_assert_true(owner, b"bad", 2) == 1
assert api.tp_v1_finish(owner, byref(output)) == 0
saved = output.value
api.tp_v1_destroy(owner)
api.tp_v1_destroy(None)
assert json.loads(saved)["results"] == []

rejects(1, Report, "")
rejects(4, Report, "x" * 4097)
with Report("Unicode Ω") as report:
    rejects(2, report.evidence, "before", "a")
    rejects(1, report.result, "cpu", "a", "maybe")
    rejects(1, report.context, "x\0y", "a")
    report.context("campaign", "first")
    rejects(3, report.campaign, "duplicate", "rev")
    report.context("revision", "independent")
    report.result("a/b", "c", "passed")
    rejects(3, report.result, "a/b", "c", "failed")
    report.assert_true("fails", False)
    report.assert_equal("matches", "", "")
    report.result("a", "b/c", "passed")
    rejects(4, report.evidence, "large", "x" * 65537)
    report.evidence("limit", "x" * 65536)
    for index in range(255):
        report.evidence("line", str(index))
    rejects(4, report.evidence, "excess", "")
    snapshot = report.finish()
    assert snapshot == report.finish()
    rejects(2, report.context, "late", "ignored")
report.close()
rejects(2, report.finish)
rows = json.loads(snapshot)["results"]
assert [row["outcome"] for row in rows] == ["failed", "passed"]
assert len(rows[1]["evidence"]) == 256

with Report("assertion evidence") as report:
    report.result("cpu", "boundary", "passed")
    rejects(4, report.assert_equal, "oversized", "x" * 32759, "y" * 32759)
    report.assert_equal("exact", "x" * 32759, "x" * 32758)
    row = json.loads(report.finish())["results"][0]
    assert len(row["evidence"]) == 1
    assert len(row["evidence"][0]["text"].encode("utf-8")) == 65536

with Report("capacity") as report:
    for index in range(4096):
        report.result("target", str(index), "unknown")
    rejects(4, report.result, "target", "overflow", "blocked")
    assert len(json.loads(report.finish())["results"]) == 4096
