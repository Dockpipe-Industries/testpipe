# TestPipe SDK v1

Build a report offline, then pass it to TestPipe as a schema 1 results file.
The SDK records outcomes. It never launches tests, reads project configuration
or sends evidence over the network. Use the same project name as the
configuration and redact sensitive output before including it.

[Report.pipe](pipelang/Report.pipe) owns report construction, validation,
assertions and campaign metadata. The [ABI description](abi-v1.json) drives
generation of the C interface, native marshalling and move-only C++ wrapper.
All bindings use the same native library. The existing standalone Go, Python
and Playwright reporters remain available for lightweight integrations.

## Build a candidate

Use a Linux x64 export host with Python 3.10+, CMake 3.21+ and a C++20
compiler. Start in a clean TestPipe checkout with fresh build directories.
The [hosted build](../.github/workflows/sdk.yml) pins the same compiler and
translates both the SDK and its PipeLang example. No local kit is needed.

```sh
set -euo pipefail
mkdir -p build/compiler
curl -fsSL https://codeload.github.com/Dockpipe-Industries/pipelang/tar.gz/8376a39f23c046d5e2547b0d4e285c3b6b933541 |
  tar -xz --strip-components=1 -C build/compiler
cmake -S build/compiler/sdk/pipeview/model -B build/tools
cmake --build build/tools --target pipelang-objectc --parallel 2
python3 sdk/tools/export.py build/tools/sdk-tools/pipelang-objectc build/compiler translated
```

Transfer only `translated` alongside the matching TestPipe checkout to each
64-bit target. Use a native compiler and CMake. On Windows use the x64 MSVC
generator. In these commands substitute `python` for `python3` when needed.

```sh
cmake -S translated -B native -DCMAKE_BUILD_TYPE=Release
cmake --build native --config Release --parallel 2
ctest --test-dir native -C Release --output-on-failure
cmake --install native --config Release --prefix stage
python3 sdk/tools/package.py stage testpipe-sdk.tar.gz
tar -xzf testpipe-sdk.tar.gz
python3 tests/sdk/verify.py testpipe-sdk proof native
```

The tarball contains the platform library, generated headers, CMake target,
examples, binding sources, schema and a versioned SHA-256 file manifest.
The manifest detects damage. Authenticate the archive separately. Native
consumer builds use `find_package(TestPipe CONFIG REQUIRED)` and link
`TestPipe::testpipe_sdk`. Point CMAKE_PREFIX_PATH at the extracted prefix.
For runtime discovery use its lib directory on Linux and macOS or bin on
Windows. For dynamic bindings set TESTPIPE_SDK_LIBRARY to the absolute
path to libtestpipe_sdk.so, libtestpipe_sdk.dylib or testpipe_sdk.dll.

## Using a report

The [shared example](examples/thermal.json) records two results. The second
assertion fails deliberately. Compare the [expected document](../tests/sdk/expected.json).
A failed assertion records evidence and makes the active result failed.
It returns API success. A later success cannot erase the earlier failure.

| Consumer | Entry point |
| --- | --- |
| PipeLang | [Thermal.pipe](pipelang/Thermal.pipe) accepts a borrowed handle from the generated entry host |
| C | Installed include/testpipe.h and share/testpipe/examples/thermal.c |
| C++ | Installed include/testpipe.hpp and share/testpipe/examples/thermal.cpp, with RAII and typed exceptions |
| C# | [SafeHandle and IDisposable](csharp/README.md) |
| Java | [Foreign Function and Memory API](java/README.md) |
| Kotlin | [JVM wrapper](kotlin/README.md) |
| Rust | [Owned report and Result](rust/README.md) |
| Swift | [SwiftPM and Clang module](swift/README.md) |
| Go | [Opt-in cgo binding](go/native/README.md) |
| Python | [ctypes context manager](python/example.py) |
| Node.js and TypeScript | [Typed Koffi wrapper](typescript/README.md) |
| Ruby | [Fiddle](ruby/README.md) |
| PHP | [FFI](php/README.md) |
| R | [Report closures](r/example.R) |
| Lua | [Lua report builder](lua/example.lua) |
| Bash | [Operation pipeline](shell/example.sh) |

For R, Lua and Bash set PYTHONPATH to the installed share/testpipe/sdk/python
directory and run the example in its own folder. These three adapters submit
a batch to `python3 -m testpipe_native` (python on Windows). Only operation
names and hex-encoded UTF-8 fields travel over stdin. The driver checks
arity, delegates to the C ABI and emits a single JSON document on success.
R returns the JSON string, Lua and Bash write it to stdout. Errors are
reported when the batch finishes. Use standard Lua 5.4 with io.popen enabled.

On Linux, if R loads a different libpython from the one used by python3,
set TESTPIPE_PYTHON_LIBRARY_PATH to the Python runtime library search path
before launching R. Only the child process uses that override.

Run additional installed tests by passing `go rust managed jvm typescript scripts swift`
as groups to tests/sdk/verify.py. Requirements and pinned setup steps are
in the SDK workflow. Use scratch copies for package managers. The SDK archive
is a native candidate, with no registry publication.

## ABI and ownership

Version 1 uses cdecl, 32-bit status codes and an opaque tp_report handle.
Check tp_v1_version() == 1 before use. All text arguments are borrowed
NUL-terminated UTF-8 strings valid for the call. Do not pass embedded NULs.
Create writes a new owned handle on success or null on failure. Do not share
a handle concurrently. Destroy it once, including on errors. Destroying null
is safe. Never pass stale pointers.

Use tp_v1_context for unique string metadata. tp_v1_campaign reserves the
campaign and revision keys together. This identifies a campaign in a report,
without scheduling work or mutating Explorer history. Call tp_v1_result with
a unique target/test pair and a schema outcome. Evidence and assertions apply
to that current result. Finish seals the report and returns a borrowed JSON
string valid until destroy. Repeated finish returns the same snapshot. Copy
the bytes before destruction. Never free the snapshot separately.

| Status | Meaning |
| --- | --- |
| 0 | Success |
| 1 | Invalid field, text, pointer or outcome |
| 2 | Missing current result or mutation after finish |
| 3 | Duplicate key or target/test pair |
| 4 | Capacity exceeded |
| 5 | Internal failure, discard the handle |

Identifiers and labels are limited to 4,096 bytes, individual text values
to 65,536 bytes, total report text to 4 MiB. Each report accepts 4,096
results, 256 context keys, 256 evidence items per result and 16,384 evidence
items overall. These are SDK limits. Imported reports must independently
satisfy the reader's constraints.
