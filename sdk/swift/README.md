# TestPipe for Swift

Use Swift 5.7 or later and an installed TestPipe SDK v1. The Swift package
imports the generated `testpipe.h` through the `CTestPipe` Clang module.

## Add to a Swift package

Add `.package(name: "TestPipe", path: "../testpipe/sdk/swift")` to the package
dependencies and `.product(name: "TestPipe", package: "TestPipe")` to your
target dependencies. Adjust the local path to your checkout.

```swift
import TestPipe

func runCase(actual: String) throws -> String {
    let report = try Report(project: "Thermal Ω")
    try report.campaign(name: "Smoke", revision: "rev-1")
    try report.result(target: "cpu", test: "boil", outcome: .passed)
    try report.assertEqual(expected: "100", actual: actual, label: "degrees")
    return try report.finish()
}
```

Set `SDK` to the absolute SDK installation prefix. On Linux or macOS, build
your application with `swift build -Xcc "-I$SDK/include" -Xlinker "-L$SDK/lib"`.
For execution, add `$SDK/lib` to `LD_LIBRARY_PATH` on Linux or
`DYLD_LIBRARY_PATH` on macOS. On Windows, add the SDK's `bin` directory to
`PATH` and use the directory containing `testpipe_sdk.lib` as the library
search path.

## Run the standalone checks and example

From this directory, compile the binding alongside each consumer. These
two consumers use the same Swift module as the binding, so they omit the
package import.

```sh
swiftc -I CTestPipe -I "$SDK/include" -L "$SDK/lib" -ltestpipe_sdk \
    TestPipe/Report.swift Tests/main.swift -o report-checks
./report-checks
swiftc -I CTestPipe -I "$SDK/include" -L "$SDK/lib" -ltestpipe_sdk \
    TestPipe/Report.swift Examples/main.swift -o thermal
./thermal > results.json
```

`Report` owns its handle until the last reference is released. Keep calls
on one thread or actor. `finish()` seals the report and returns a Swift
string that remains valid after the report is released. An assertion mismatch
records a failed result. API errors throw `TestPipeError`. For example, catch
`TestPipeError.duplicate` for a repeated target and test pair, or
`TestPipeError.invalidInput` for an embedded NUL.
