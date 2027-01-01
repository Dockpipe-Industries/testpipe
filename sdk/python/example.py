import sys

from testpipe_native import Report

with Report("Thermal Ω") as report:
    report.context("os", "local")
    report.campaign("Smoke", "rev-1")
    report.result("cpu", "freeze", "passed")
    report.evidence("log", "0 °C")
    report.assert_true("cold", True)
    report.result("cpu", "boil", "passed")
    report.assert_equal("degrees", "100", "99")
    sys.stdout.buffer.write(report.finish().encode("utf-8") + b"\n")
