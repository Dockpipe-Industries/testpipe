# Native PipeKit actions

TestPipe imports PipeKit.Controls from [PipeKit #24](https://github.com/Dockpipe-Industries/pipekit/pull/24)
at `6116b57f65ddcc24ebc226600ea5f74f5df392a2`. Use a clean copy of that
candidate. There is no registry release. The rehearsal script pins its SDK
in a temporary copy, creates disposable local identities, compares the SDK
lock and restores offline. Never distribute the rehearsal registry or keys.

Generate on Linux x64 with the [PipeLang SDK](https://github.com/Dockpipe-Industries/pipelang/releases/tag/sdk-dev-609e5fa16998c6a57675cdeb1cd05e7b8aab96f6).
Use Bash, jq, OpenSSL, CMake 3.22+, Qt 6, SDL2 2.26+, Cairo and C++20.
From the TestPipe root, set SDK to the extracted sdk directory and KIT to
packages/PipeKit.Controls. Use a fresh working directory outside source.

```sh
work=$(mktemp -d)
bash native/restore.sh "$SDK" "$KIT" "$work/install"
cmake -S native -B "$work/export" -DCMAKE_PREFIX_PATH="$SDK" -DPIPEKIT_CACHE="$work/install/cache"
cmake --build "$work/export" --target actions
cmake -S . -B build -DDASHBOARD_QT=ON -DTESTPIPE_FORM="$work/export/actions-pipeview/portable"
cmake --build build
ctest --test-dir build --output-on-failure
```

Transfer only the portable build directory for another target. Supply its path
as TESTPIPE_FORM and use local SDL2 and Cairo development libraries. Cross-host
renderer validation is pending. The CLI, browser and compatibility Qt build
without TESTPIPE_FORM do not load native forms.

Actions.pview and Actions.pipe own the six commands. Native Input.pipe and
Draw.pipe from the SDK process events and render to a Cairo image owned by the
host. The standalone bridge is header-only. With TESTPIPE_WIDGETS the build
uses PipeViewSurface.h from the extended Dockpipe display SDK instead.
The generated SDL entry is renamed in one translation unit so the application
retains the event loop. Keep each generated form's C symbols private to its
module. Only the toolbar uses this renderer. The tree, evidence, matrix and
compact dashboard views are Qt surfaces pending richer PipeView primitives.
