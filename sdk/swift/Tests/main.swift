func expect(_ expected: TestPipeError, _ operation: () throws -> Void) throws {
    do {
        try operation()
        fatalError("Expected \(expected)")
    } catch let error as TestPipeError {
        precondition(error == expected, "Unexpected SDK error: \(error)")
    }
}

func makeReport() throws -> String {
    let report = try Report(project: "Thermal")
    try expect(.invalidInput) {
        try report.context(key: "os", value: "a\0b")
    }
    try expect(.invalidState) {
        try report.evidence(label: "log", text: "early")
    }
    try report.result(target: "cpu", test: "freeze", outcome: .passed)
    try expect(.duplicate) {
        try report.result(target: "cpu", test: "freeze", outcome: .skipped)
    }
    try report.assertTrue(false, label: "cold")
    let json = try report.finish()
    let repeated = try report.finish()
    precondition(json == repeated)
    try expect(.invalidState) {
        try report.evidence(label: "log", text: "late")
    }
    return json
}

try expect(.invalidInput) {
    _ = try Report(project: "bad\0name")
}
try expect(.invalidInput) {
    _ = try Report(project: "")
}
let json = try makeReport()
let second = try Report(project: "Second")
try second.result(target: "cpu", test: "freeze", outcome: .blocked)
let otherJSON = try second.finish()
precondition(otherJSON.split(separator: "\"").contains("Second"))
precondition(json.split(separator: "\"").contains("Thermal"))
precondition(json.split(separator: "\"").contains("failed"))
