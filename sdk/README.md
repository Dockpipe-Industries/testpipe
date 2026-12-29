# TestPipe reporters

Use the same project name in the report and the configuration file. Each
target and test pair must be unique. Emit schema 1, keep evidence small and
redact sensitive output before saving. Inspect the configuration with
`testpipe inspect project.json` to check compatibility.

- Python users can add sdk/python to the import path and serialize the result
  of `testpipe.report(project, results)` with json.dump. See tests/report.py.
- C++17 consumers include cpp/report.hpp and nlohmann/json. See tests/report.cpp.
- Copy go/report.go into a testpipe package in your Go module. Update the
  import path in go/example to match your module. The example writes to stdout.
- Playwright accepts the path to playwright/reporter.cjs in its reporter list,
  with options `{project: "Thermal", outputFile: "results.json"}`. A retry
  replaces the last outcome for its test ID.
- PipeLang supplies the campaign policy and native action model. For now its
  compiled cases can use the C++ reporter through their native consumer.
  A standalone PipeLang JSON writer remains open.
