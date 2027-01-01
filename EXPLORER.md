# Test Explorer and campaigns

Use `testpipe-native explore tests.json` or run `testpipe serve-explorer tests.json`
on a trusted, single-user host. Through Dockpipe use the installed `testpipe`
package's **explorer** entry for the native host or **web-explorer** for the browser.
Both require host-exec, read-report, run-tests and write-history. Browser
hosting additionally requires loopback. The legacy report viewer stays read-only.

A local project can mix explicitly configured commands and native suites.
Use absolute executable paths for the current machine. Change revision
whenever the source, test selection, toolchain or test configuration changes.
This is an operator-supplied identifier. TestPipe does not inspect Git.

```json
{
  "schema": 1,
  "project": "Calculator",
  "revision": "candidate-1",
  "adapters": [
    {"id":"math","kind":"go","argv":["/usr/local/go/bin/go"],"package":"./math","seconds":60},
    {"id":"native","kind":"ctest","argv":["/usr/bin/ctest","--test-dir","build"],"seconds":60},
    {"id":"spec","kind":"pytest","argv":["/usr/bin/python3"],"path":"tests","seconds":30},
    {"id":"unit","kind":"unittest","argv":["/usr/bin/python3"],"seconds":30},
    {"id":"ui","kind":"playwright","argv":["/usr/bin/node","node_modules/@playwright/test/cli.js"],"seconds":90},
    {"id":"policy","kind":"pipelang","argv":["/opt/example/policy-case"],"cases":["retry","revision"],"seconds":10}
  ]
}
```

Keep only the suites your project uses. Go discovers one package per adapter.
Register C++ tests with CTest, including GoogleTest or Catch2 integrations.
A PipeLang suite uses a compiled consumer that accepts a stable case ID as its
final argument and returns its exit status. Omit cases to discover an existing
CTest-registered PipeLang suite instead. The Playwright adapter uses the JSON
reporter and selects by location, title and project, with one worker and no
dependency projects. Configure your runner to retain diagnostic artifacts.
Output contains references and text. It does not bundle trace files.

**Discover** executes collection under the same per-command limits as tests.
Each collector can return up to 64 KiB. Split projects that exceed 4,096
catalog entries across all adapters and explicit commands. Truncated listings
are rejected. A single campaign can contain up to 1,024 cases. Select cases and
choose **Run selected**, or **New campaign** to save the selection without
starting it. Choose **Run remaining** to resume after a pause, **Retry failed**
to retry the current failures once, or **Cancel campaign** to keep its evidence
and stop future execution. Pause waits for the active test. Rediscover dynamic
cases after reopening a session. Results are recorded per attempt with revision,
adapter, start time, duration and output in `tests.json.explorer/history.json`
for a file named tests.json. Keep that directory private. It is capped at
24 MiB and 1,024 attempts. You can still pause or cancel at the attempt limit.
Before running a test, TestPipe estimates the compact JSON size, including escaped
text, and reserves 400 KiB for output and fixed fields plus the selected test,
campaign and revision. The estimate is conservative. A full history rejects
execution before starting the runner. Pause and cancel do not require an attempt
reservation. The size check rejects unexpected nesting beyond the evidence
schema before copying deeper values. It limits each container to 65,536 entries
and the measurement queue to 150,000 handles. Archive history while idle before approaching either limit.
An interrupted writer may leave a writer directory. Confirm there is no active
writer before moving it aside. The local campaign store is not a cluster scheduler.

## CLI and package sessions

The following commands start the same newline-delimited JSON protocol. Each
request produces one reply. Inspect the error field on every reply. Closing
standard input ends the session.

```sh
testpipe explore tests.json
"$DOCKPIPE_BIN" package launch --config tests.json --allow host-exec,read-report,run-tests,write-history testpipe explorer
```

```jsonl
{"action":"discover"}
{"action":"create","campaign":"Smoke","tests":["policy/retry","policy/revision"]}
{"action":"next","campaign":"Smoke"}
{"action":"pause","campaign":"Smoke"}
{"action":"view","campaign":"Smoke"}
{"action":"next","campaign":"Smoke"}
{"action":"run","id":"policy/revision"}
```

Each next request starts one remaining case. Retry takes a campaign and id.
Cancel takes a campaign. A view response contains the catalog, campaigns,
latest results and history for the selected campaign. History never supplies
executable arguments. Inspect and export accept saved schema 1 reports.

## Native desktop packages

The two cards and Files action are declared in [display.json.in](display.json.in).
The host builds its display module from the same native export and matching
Qt SDK. The installed module uses the workspace root and the trusted CLI
selected by DockPipe. The package's [Workspace entry](src/Workspace.pipe)
selects a configuration and suggests a filter. Opening a project does not
discover or run its tests. The standalone desktop needs no display module.
