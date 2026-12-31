# TestPipe

TestPipe runs local tests, tracks campaigns and compares evidence across
targets. The CLI, standalone PipeKit desktop, browser server and DockPipe
package use the same [project file](fixtures/project.json). See
[Test Explorer and campaigns](EXPLORER.md) for multi-language suites.

## Developer SDK

Build schema 1 reports in 16 languages with the [TestPipe SDK](sdk/README.md).
The versioned C ABI and generated C++ interface use the same PipeLang core.

## Source and toolchain

The application, adapters, workspace selection and views live in [src](src).
[Build.pipe](Build.pipe) declares the target graph and [Package.pipe](Package.pipe)
creates the DockPipe manifest and workflow. TestPipe has no handwritten C++
or project-specific native build scripts. The PipeView SDK supplies the native
runtime, translation and platform compiler driver. Its generated C++ stays in
the output directory. The optional browser pages, language reporter examples,
test harnesses and sample programs retain their own languages.

The [CI workflow](.github/workflows/ci.yml) pins the SDK release, both
compiler revisions and PipeKit.Controls. Use trusted sources only. Export
executes the compiled project plan. Keep the disposable registry and local
build keys private. Transfer only the portable directory to other hosts.

### Export once

Use Linux x64 with Bash, OpenSSL, curl, jq, coreutils, tar, CMake and a
C++20 compiler. Run from a clean checkout with a new build directory.

```sh
set -euo pipefail
mkdir -p .ci/{compiler,forms,controls}
curl -fsSL https://codeload.github.com/Dockpipe-Industries/pipelang/tar.gz/01ec84beda3d7102f083844b190686315ffa0453 | tar -xz --strip-components=1 -C .ci/compiler
curl -fsSL https://codeload.github.com/Dockpipe-Industries/pipelang/tar.gz/22cfb6794ed0db8ba3ee3bbcc08300214287a750 | tar -xz --strip-components=1 -C .ci/forms
curl -fsSL https://codeload.github.com/Dockpipe-Industries/pipekit/tar.gz/f4b8d6ce8658158aa0f9b4886658e6e59b06c73a | tar -xz --strip-components=1 -C .ci/controls
mkdir .ci/inputs
base=https://github.com/Dockpipe-Industries/pipelang/releases/download/sdk-dev-609e5fa16998c6a57675cdeb1cd05e7b8aab96f6
curl -fsSL --retry 3 "$base/pipelang-sdk-linux-x64.tar.gz" -o .ci/sdk.tar.gz
echo "9059677cb30ede3c180b3a18ef467e9816daef6b5724dfa1c589d9d5b6c9df83  .ci/sdk.tar.gz" | sha256sum -c -
tar -C .ci -xzf .ci/sdk.tar.gz sdk
curl -fsSL --retry 3 https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.20.1/httplib.h -o .ci/inputs/httplib.h
curl -fsSL --retry 3 https://raw.githubusercontent.com/nothings/stb/f0569113c93ad095470c54bf34a17b36646bbbb5/stb_truetype.h -o .ci/inputs/stb_truetype.h
curl -fsSL --retry 3 https://codeload.github.com/vercel/geist-font/tar.gz/d07fbc10040381664adb11ca590ba9402ee1914c -o .ci/inputs/fonts.tgz
bash .ci/compiler/sdk/pipeview/project/build . .ci/sdk .ci/controls/packages/PipeKit.Controls .ci/inputs .ci/forms build
grep -qx 'downloads=0' build/generated/project/.pipelang/install.receipt
```

### Build on the target

Copy build/portable to each target. Install SDL2 development files and
use CMake 3.21 or newer and a C++20 compiler. On Linux with libsdl2-dev
run the following.

```sh
cmake -S build/portable -B native -DCMAKE_BUILD_TYPE=Release
cmake --build native --config Release --parallel 2
cmake --build native --config Release --target stage-package
```

On macOS set SDL_ROOT to the absolute directory containing SDL2.framework
and copy the framework beside the executables. On Windows use the Visual
Studio x64 generator and set SDL_ROOT to the extracted SDL VC directory.
Windows executables are in native/Release and have the .exe suffix.
The managed package is in native/slice. Use a fresh destination when staging.

## Try a project

```sh
python3 fixtures/configure.py build/example
bin=native
config=build/example/project.json
"$bin/testpipe" inspect "$config"
"$bin/testpipe-native" "$config"
"$bin/testpipe-native" explore "$config"
"$bin/testpipe" run freezing-point "$config"
"$bin/testpipe" serve "$config"
```

Select a matrix cell to inspect evidence. Hover to see test names. Use the
outcome totals and search to filter. A dash indicates no matching result.
The standalone desktop also accepts testpipe.results and testpipe.campaigns
in place of explore for the compact views.
The example setup creates a new directory with the absolute interpreter
path for this machine. Use a fresh directory for each setup. The checked-in
fixture alone assumes /usr/bin/python3. Test commands are native executables.
On Windows, supply python.exe, pwsh.exe or another actual program as argv[0].
Pass each argument separately without shell quoting.

With Playwright and Chromium available, run `node tests/browser.cjs native/testpipe`
to check the live and offline browser views.

Open the printed loopback URL or the exported offline HTML. Search evidence,
filter by outcome and target, expand a result, or save a JSON snapshot.
Both modes are read-only. The server reads one snapshot at startup and
uses an ephemeral IPv4 port. Stop it with Ctrl+C. All local users who can
connect may read the snapshot. Keep private evidence off shared machines.

## Running trusted local tests

```sh
native/testpipe run freezing-point build/example/project.json > updated.json
native/testpipe serve-local build/example/project.json
```

Use `run-default CONFIG` to run the single ID explicitly named by the
optional `defaultTest` field. Missing and unknown defaults fail closed.
The run commands, serve-local and the explicit explorer sessions enable execution.
The interactive server exposes a test picker
and confirmation button. The server checks host, origin, a custom request
header and the configured test ID. Local programs can still issue requests.
Use interactive mode only on a trusted single-user machine.

The [project file](fixtures/project.json) uses schema 1, a project name,
an optional report path and optional tests with unique IDs. Paths and test
working directories are relative to the project file. Each argv starts with
an absolute executable. Each trusted command inherits the current environment
and has no interactive input. Use reviewed test programs. The runner serializes
requests, limits each to 1–300 seconds, stops its process group (Linux/macOS)
or Job Object (Windows) on timeout,
and retains the first 64 KiB of combined stdout and stderr. It provides no
container isolation or protection against programs escaping the process group.
The UI waits during execution. CLI run exits 0 for pass, 1 for other test
outcomes and 2 for errors. Runs replace the matching local row in memory.
Save the output explicitly to persist changes. Review logs before sharing.

## Results and adapters

A [version 1 report](results.schema.json) like the [fixture](fixtures/results.json) contains schema, matching project,
optional string-valued context and a results array unique by (target, test).
Each result has a target, test, outcome, optional detail and an evidence array
of label/text pairs. Outcomes are passed, failed, skipped, blocked, timeout
and unknown. Each input JSON file is limited to 32 MiB. Evidence is inert
text. Test definitions are read only from the trusted project file.

The optional [PipeLang adapter](src/PipeLangReport.pipe) accepts a completed
[offline dashboard](https://github.com/Dockpipe-Industries/pipelang/pull/423)
or its impact.json. A directory selects impact.json. Run upstream archive
verification before conversion. This viewer checks matrix structure and
the embedded snapshot digest for HTML. It does not certify a gate, fetch
linked receipts or execute embedded scripts. It retains the original status,
ownership, profile, story titles, evidence records and available snapshot
context. Simulation failure maps to failed, unmet prerequisites map to
blocked, and partial or untested results map to unknown.

```sh
native/testpipe-import /path/to/index.html > results.json
echo '{"schema":1,"project":"PipeLang","report":"results.json"}' > project.json
native/testpipe export project.json > offline.html
```

## Optional DockPipe integration

Use a CLI and desktop with the standalone application and PipeView contracts.
Install only trusted packages. The CLI package contains a single native command
and eight named entries. Use a separate store per target architecture.

```sh
dockpipe package compile workflow --from native/slice --workdir .
dockpipe package launch --config build/example/project.json --allow host-exec,read-report testpipe cli
dockpipe package launch --config build/example/project.json --allow host-exec,read-report,run-tests testpipe run
```

To stage a fresh package from the current binary use
`native/testpipe-package native/testpipe build/another-slice`.
The packager refuses existing destinations and verifies the copied executable.
Running it without arguments prints the compiled build graph.

In DockPipe open **Packages → Installed → TestPipe → Open package**.
Select the configured project and entry. The native host uses the matching
PipeView export. The display module also supplies the Files action and
dashboard cards. The optional workflow wrapper uses Bash and expects
DOCKPIPE_BIN, DASHBOARD_CONFIG and DASHBOARD_ALLOW. Direct package launch
works without Bash.

## Verification

Run the following after building. Supply the absolute DockPipe CLI path for
managed tests. The browser checks require Playwright and its Chromium runtime.

```sh
python3 tests/register_native.py native/testpipe native/qualification
ctest --test-dir native/qualification --no-tests=error --output-on-failure
python3 tests/managed.py native/testpipe "$DOCKPIPE_BIN"
python3 tests/explorer.py native/testpipe "$DOCKPIPE_BIN"
node tests/browser.cjs native/testpipe
node tests/explorer.cjs native/testpipe
```

Explorer exercises CTest and Go when installed. Set TEST_PYTEST=1 and
PLAYWRIGHT_CLI to the installed playwright/cli.js to exercise both adapters.
Make playwright resolvable by Node from the temporary project via NODE_PATH.
