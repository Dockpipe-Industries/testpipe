# TestPipe for Rust

Use Rust 1.70 or later and the matching TestPipe SDK v1 shared library.
The crate has no Cargo dependencies. To use it in another crate, add a
local dependency under `[dependencies]` in its Cargo.toml.

```toml
testpipe = { path = "../testpipe/sdk/rust" }
```

Set `SDK` to the absolute installation prefix. From this directory on Linux,
run the tests and write a schema 1 report.

```sh
export TESTPIPE_LIB_DIR="$SDK/lib"
export LD_LIBRARY_PATH="$SDK/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
cargo test --offline --locked
cargo run --quiet --offline --locked --example thermal > results.json
```

On macOS use `DYLD_LIBRARY_PATH` in place of `LD_LIBRARY_PATH`. On Windows
use the MSVC Rust target, set `TESTPIPE_LIB_DIR` to the directory containing
`testpipe_sdk.lib` and add the SDK's `bin` directory to `PATH`.

[The example](examples/thermal.rs) uses `Report::new`, attaches evidence and
checks both temperatures. An assertion mismatch records a failed test. Use
`?` to propagate API errors such as `Error::Duplicate` or `Error::InvalidState`.
All inputs reject embedded NULs. Each report stays on its creating thread.
`finish()` seals it and returns an owned JSON string. Dropping the report
releases the handle even on an early return.
