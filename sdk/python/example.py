from testpipe_native import Report

with Report("Thermal Ω") as report:
    report.context("os", "local")
    report.campaign("Smoke", "rev-1")
    report.result("cpu", "freeze", "passed")
    report.evidence("log", "0 °C")
    report.assert_true("cold", True)
    report.result("cpu", "boil", "passed")
    report.assert_equal("degrees", "100", "99")
    print(report.finish())
