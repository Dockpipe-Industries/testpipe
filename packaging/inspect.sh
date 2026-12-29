#!/usr/bin/env bash
set -euo pipefail
: "${DOCKPIPE_BIN:?select the absolute Dockpipe binary}"
: "${DASHBOARD_CONFIG:?select a trusted project file}"
: "${DASHBOARD_ALLOW:?supply explicit comma-separated grants}"
case "$DOCKPIPE_BIN" in
    /*) ;;
    [A-Za-z]:[\\/]*) DOCKPIPE_BIN=$(cygpath -u "$DOCKPIPE_BIN") ;;
    *) echo "Use an absolute DockPipe path" >&2; exit 2 ;;
esac
exec "$DOCKPIPE_BIN" package launch --config "$DASHBOARD_CONFIG" --allow "$DASHBOARD_ALLOW" testpipe cli
