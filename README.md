# TestPipe

Explore native tests, run local campaigns and compare evidence across targets.
For native rendering follow the [PipeKit build](native/README.md).
Start with [Test Explorer and campaigns](EXPLORER.md). The standalone CLI,
Qt frontend, browser server, optional native widget module and Dockpipe package
share one project format. The legacy dashboard binary is also installed.


Build this directory independently on Linux, macOS or Windows 10+ with
CMake 3.18+, a C++17 compiler and nlohmann_json 3.10+ (CMake config package).
The browser page and HTTP server are part of the executable. Neither a
DockPipe install nor an internet connection is required at runtime.

CMake downloads the pinned cpp-httplib 0.20.1 header during configuration.
For an offline build, pass `-DHTTPLIB_HEADER=/absolute/path/to/httplib.h`
with that exact version. Tests, the example setup, staging and the optional
importer use Python 3. Pass `-DBUILD_TESTING=OFF` for a binary-only build.
When distributing binaries include the MIT notices for nlohmann/json and
cpp-httplib. Build and stage separately for each OS and architecture.

## Linux and macOS

Use GCC or Clang on Linux and Apple Clang on macOS. Install the nlohmann
JSON development package (for example nlohmann-json3-dev on Debian or
nlohmann-json via Homebrew). Run these commands from the dashboard directory.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 fixtures/configure.py build/example
build/testpipe inspect build/example/project.json
build/testpipe export build/example/project.json > build/report.html
build/testpipe serve build/example/project.json
```

## Windows PowerShell

Use Visual Studio 2022 with the C++ workload and Windows SDK, or recent
MinGW-w64 with afunix.h. This example uses the Visual Studio generator.
When using vcpkg, install nlohmann-json and supply its CMake toolchain file
at configure time. The executable uses the static MSVC runtime.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python fixtures/configure.py build/example
$dashboard = ".\build\Release\testpipe.exe"
& $dashboard inspect build/example/project.json
& $dashboard run freezing-point build/example/project.json
& $dashboard serve-local build/example/project.json
```

The example setup creates a new directory with the absolute interpreter
path for this machine. Use a fresh directory for each setup. The checked-in
fixture alone assumes /usr/bin/python3. Test commands are native executables.
On Windows, supply python.exe, pwsh.exe or another actual program as argv[0].
Pass each argument separately without shell quoting.

With Playwright and Chromium available, run `node tests/browser.cjs build/testpipe`
to check the live and offline browser views.

Open the printed loopback URL or the exported offline HTML. Search evidence,
filter by outcome and target, expand a result, or save a JSON snapshot.
Both modes are read-only. The server reads one snapshot at startup and
uses an ephemeral IPv4 port. Stop it with Ctrl+C. All local users who can
connect may read the snapshot. Keep private evidence off shared machines.

## Running trusted local tests

```sh
build/testpipe run freezing-point build/example/project.json > updated.json
build/testpipe serve-local build/example/project.json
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

The optional [PipeLang adapter](adapters/pipelang.py) accepts a completed
[offline dashboard](https://github.com/Dockpipe-Industries/pipelang/pull/423)
or its impact.json. A directory selects impact.json. Run upstream archive
verification before conversion. This viewer checks matrix structure and
the embedded snapshot digest for HTML. It does not certify a gate, fetch
linked receipts or execute embedded scripts. It retains the original status,
ownership, profile, story titles, evidence records and available snapshot
context. Simulation failure maps to failed, unmet prerequisites map to
blocked, and partial or untested results map to unknown.

```sh
python3 adapters/pipelang.py /path/to/index.html > results.json
echo '{"schema":1,"project":"PipeLang","report":"results.json"}' > project.json
build/testpipe export project.json > offline.html
```

## Optional DockPipe integration

Use a Dockpipe build supporting standalone package launch. Staging into a
directory named `qualification-dashboard` preserves the former package name.

Use an absolute reviewed DockPipe binary with package launch support.
Configure CMake with `-DDOCKPIPE_BIN=/absolute/path/to/dockpipe` (including
.exe on Windows) to also run the native managed CLI and HTTP checks in
CTest. They compile a temporary package, compare direct and managed results
and check that a missing run-tests grant blocks execution. No Bash is
needed for the package launcher or CTest.

For Linux or macOS, set DOCKPIPE_BIN to the absolute CLI path.

```sh
python3 packaging/stage.py build/testpipe build/testpipe
"$DOCKPIPE_BIN" package compile workflow --from "$PWD/build/testpipe" --workdir "$PWD"
"$DOCKPIPE_BIN" package launch --config build/example/project.json --allow host-exec,read-report testpipe cli
"$DOCKPIPE_BIN" package launch --config build/example/project.json --allow host-exec,read-report,run-tests testpipe run
"$DOCKPIPE_BIN" package launch --config build/example/project.json --allow host-exec,read-report,loopback,run-tests testpipe interactive
```

On Windows, use the PowerShell build above and set $env:DOCKPIPE_BIN to
the absolute path of dockpipe.exe.

```powershell
python packaging/stage.py $dashboard build/testpipe
& $env:DOCKPIPE_BIN package compile workflow --from build/testpipe --workdir .
& $env:DOCKPIPE_BIN package launch --config build/example/project.json --allow "host-exec,read-report,run-tests" testpipe run
& $env:DOCKPIPE_BIN package launch --config build/example/project.json --allow "host-exec,read-report,loopback,run-tests" testpipe interactive
```

The stage destination must be new. Keep each platform in its own package
store because the package identity is shared. The cli entry inspects reports,
ui serves read-only with host-exec,read-report,loopback, run invokes
run-default, and interactive serves the test picker. Grants authorize native
execution for one invocation. Install only trusted archives for your host.

The separate Bash smoke test and inspect workflow use the existing DockPipe
script runtime. The wrapper expects DOCKPIPE_BIN, DASHBOARD_CONFIG and
DASHBOARD_ALLOW. On Windows these optional scripts require Git Bash.

## Native Qt desktop

Set `-DDASHBOARD_QT=ON` when configuring with Qt 6 Widgets installed.
Enable Qt Test for the desktop checks. The optional `testpipe-qt` program
sits beside `testpipe`. Launch it with a project file or choose one with
Browse. After loading a report, use **Project** to change the configuration.
Inspect results, filter rows, select evidence or choose **Run default
test** and confirm. The selected test comes from the trusted project's
`defaultTest`. Deploy the usual Qt runtime and platform plugins when moving
the desktop frontend to another computer.

**Matrix** puts targets down the left and tests across the top. Wider reports
use numbered columns. Hover for test names or select a cell with the mouse
or arrow keys to inspect its evidence. A dash means no matching result.
For repeated runs the cell shows the last matching record in report order.
**Results** lists every matching run. Select a count to filter by outcome or
**All results** to clear that filter. Search also matches evidence text.
Filtering and selecting cells never start a test.

For the embedded view, use the launcher and CLI built with standalone
support. Open **Packages → Installed → TestPipe → Open
package** in the project containing the compiled archive. Choose the cli
entry to inspect, or run to execute the configured default test. Both
render natively in the same Qt widget. The ui and interactive entries open
the browser. Use Stop to close a managed server. With DOCKPIPE_BIN set in
CMake, CTest exercises the Qt widget with both launch paths offscreen.
