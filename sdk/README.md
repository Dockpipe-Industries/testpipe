# TestPipe reporters

Use the same project name in the report and the configuration file. Each
target and test pair must be unique. Emit schema 1, keep evidence small and
redact sensitive output before saving. Inspect the configuration with
`testpipe inspect project.json` to check compatibility.

- Python users can add sdk/python to the import path and serialize the result
  of `testpipe.report(project, results)` with json.dump. See tests/report.py.
- C++ suites can register with CTest or emit results.schema.json directly.
- Copy go/report.go into a testpipe package in your Go module. Update the
  import path in go/example to match your module. The example writes to stdout.
- Playwright accepts the path to playwright/reporter.cjs in its reporter list,
  with options `{project: "Thermal", outputFile: "results.json"}`. A retry
  replaces the last outcome for its test ID.
- PipeLang supplies a campaign policy example. The PipeLang adapter runs
  compiled cases by ID or via CTest. Producers can emit the same schema 1
  document as other language clients.
