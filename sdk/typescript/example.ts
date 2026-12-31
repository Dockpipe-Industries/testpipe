import assert from "node:assert/strict";
import { ErrorCode, Report, TestPipeError } from "./index.js";

function thermal(): string {
    using report = new Report("Thermal Ω");
    report.context("os", "local");
    report.campaign("Smoke", "rev-1");
    report.result("cpu", "freeze", "passed");
    report.evidence("log", "0 °C");
    report.assertTrue("cold", true);
    report.result("cpu", "boil", "passed");
    report.assertEqual("degrees", "100", "99");
    return report.finish();
}

function expectStatus(code: ErrorCode, operation: () => void): void {
    assert.throws(operation, (error: unknown) => error instanceof TestPipeError && error.code === code);
}

function testContract(): void {
    assert.throws(() => new Report("cut\0off").close(), TypeError);
    assert.throws(() => new Report("\uD800").close(), TypeError);
    expectStatus(ErrorCode.Invalid, () => new Report("").close());
    expectStatus(ErrorCode.Capacity, () => new Report("x".repeat(4097)).close());

    const report = new Report("Independent");
    let json: string;
    {
        using owned = report;
        expectStatus(ErrorCode.State, () => owned.evidence("early", "log"));
        assert.throws(() => owned.context("key", "a\0b"), TypeError);
        owned.result("unit", "check", "passed");
        expectStatus(ErrorCode.Duplicate, () => owned.result("unit", "check", "passed"));
        owned.assertTrue("expected failure", false);
        json = owned.finish();
        assert.equal(owned.finish(), json);
        expectStatus(ErrorCode.State, () => owned.result("unit", "late", "passed"));
    }

    assert.throws(() => report.finish(), /closed/);
    report.close();
    assert.equal(JSON.parse(json).results[0].outcome, "failed");
}

if (process.argv[2] === "--test")
    testContract();
else
    process.stdout.write(thermal());
