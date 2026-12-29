# TestPipe

Read CONTRIBUTING.md, SECURITY.md and EXPLORER.md. Keep this repository
independently buildable. Dockpipe owns its generic native host contract.
TestPipe owns the widgets, adapters and reporting contract. Treat projects as
trusted code only after explicit selection. Never derive commands from imported
reports or history. Keep discovery explicit, bounded and independently testable.
Use CTest for native changes and the local Chromium checks for browser changes.
Avoid accessing live projects, production accounts or hardware in tests.
