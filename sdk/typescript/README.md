# TestPipe for TypeScript and Node.js

Use Node 22 or newer and the native SDK for your Node architecture.
Set `SDK` to the absolute install directory. The ESM module loads the
trusted library named by `TESTPIPE_SDK_LIBRARY` when imported.

| Host | Command |
| --- | --- |
| Linux | `export TESTPIPE_SDK_LIBRARY="$SDK/lib/libtestpipe_sdk.so"` |
| macOS | `export TESTPIPE_SDK_LIBRARY="$SDK/lib/libtestpipe_sdk.dylib"` |
| Windows PowerShell | `$env:TESTPIPE_SDK_LIBRARY = "$env:SDK\bin\testpipe_sdk.dll"` |

From this directory, install the locked dependencies including the optional
Koffi binary for your platform. Compile with strict type checking, test the
native API and print the schema 1 report.

```sh
npm ci --ignore-scripts --no-audit --no-fund
npm run build
node dist/example.js --test
node dist/example.js
```

To use the local package in another ESM project, build it as above and
install the built package directory with `npm install ./path/to/sdk/typescript`.
Import `Report`, `TestPipeError` and `ErrorCode` from `@dockpipe/testpipe`.
[The example](example.ts) uses TypeScript's `using` declaration to close
the handle. JavaScript callers can call `close()` in a `finally` block.
Use one caller per report. `finish()` seals the report and copies the JSON
to a JS string. Assertion mismatches mark the current result failed.
Native API errors throw `TestPipeError` with a typed `code`. Embedded NULs
and malformed Unicode throw `TypeError`.
