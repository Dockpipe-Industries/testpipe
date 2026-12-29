const fs = require("node:fs");

const outcomes = new Map([
    ["passed", "passed"],
    ["failed", "failed"],
    ["skipped", "skipped"],
    ["timedOut", "timeout"],
    ["interrupted", "blocked"],
]);

class TestPipeReporter {
    constructor({project, outputFile}) {
        if (!project || !outputFile)
            throw new Error("Specify a project and outputFile");
        this.project = project;
        this.outputFile = outputFile;
        this.latest = new Map();
    }

    onTestEnd(test, result) {
        const target = test.parent.project()?.name || "playwright";
        const evidence = result.errors.map(error => ({
            label: "error",
            text: error.message ?? error.value ?? "Unknown error",
        }));
        this.latest.set(test.id, {
            target,
            test: test.id,
            detail: test.titlePath().join(" / "),
            outcome: outcomes.get(result.status) ?? "unknown",
            evidence,
        });
    }

    onEnd() {
        const report = {schema: 1, project: this.project, results: [...this.latest.values()]};
        fs.writeFileSync(this.outputFile, JSON.stringify(report));
    }
}

module.exports = TestPipeReporter;
