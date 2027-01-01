# TestPipe for Go with cgo

Requires Go 1.20 or later, a C compiler and TestPipe SDK v1. The
`testpipe_sdk` tag opts into the native API. Existing users of the
dependency-free Go writer can leave the tag off.

Set `SDK` to the absolute installation prefix. From `sdk/go` on Linux, run
the tests and the [example](example/main.go).

```sh
export CGO_ENABLED=1
export CGO_CFLAGS="-I$SDK/include"
export CGO_LDFLAGS="-L$SDK/lib -ltestpipe_sdk"
export LD_LIBRARY_PATH="$SDK/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
go test -tags testpipe_sdk ./native/...
go run -tags testpipe_sdk ./native/example > results.json
```

On macOS use `DYLD_LIBRARY_PATH` in place of `LD_LIBRARY_PATH`. On Windows
with MinGW, add the SDK's `bin` directory to `PATH` and use that directory
for `-L` to link against `testpipe_sdk.dll`.

Import `github.com/Dockpipe-Industries/testpipe/sdk/go/native` alongside
the parent Go package for its `testpipe.Outcome` constants. Call
`defer report.Close()` immediately after a successful `native.New`. Copies
share one handle. Keep the calls for a result and its evidence in order.
`Finish` returns a Go string valid after closing the report. A failed assertion
records a failed result, while an API failure returns an error. Use
`errors.Is(err, native.ErrDuplicate)` to handle a duplicate result. Invalid
UTF-8 and embedded NULs return `native.ErrInvalidInput`.
