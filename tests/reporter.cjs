const Reporter = require("../sdk/playwright/reporter.cjs");
const reporter = new Reporter({project: "Thermal", outputFile: process.argv[2]});
const test = {id: "freeze", parent: {project: () => ({name: "local"})}, titlePath: () => ["freeze"]};
reporter.onTestEnd(test, {status: "failed", errors: []});
reporter.onTestEnd(test, {status: "timedOut", errors: [{message: "clock expired"}]});
reporter.onEnd();
