#!/usr/bin/env bash
set -euo pipefail
: "${DOCKPIPE_BIN:?select the absolute Dockpipe binary}"
[[ $DOCKPIPE_BIN = /* ]]
root=$(cd "$(dirname "$0")/.." && pwd)
binary=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
unset DOCKPIPE_PACKAGES_ROOT
export XDG_STATE_HOME="$work/state"
export XDG_CACHE_HOME="$work/cache"
export DOCKPIPE_GLOBAL_ROOT="$work/global"
mkdir workflows
echo '{"compile":{"workflows":["workflows"]}}' > dockpipe.config.json
source_dir="$work/workflows/qualification-dashboard"
python3 "$root/packaging/stage.py" "$binary" "$source_dir"
"$DOCKPIPE_BIN" package test --workdir "$work" --only qualification-dashboard
"$DOCKPIPE_BIN" package compile workflow --workdir "$work" --from "$source_dir"
config="$root/fixtures/project.json"
if "$DOCKPIPE_BIN" package launch --config "$config" --allow host-exec qualification-dashboard cli; then
    echo "Missing read grant accepted" >&2
    exit 1
fi
"$DOCKPIPE_BIN" package launch --config "$config" --allow host-exec,read-report qualification-dashboard cli > managed.json
"$binary" inspect "$config" > direct.json
cmp managed.json direct.json
export DASHBOARD_CONFIG="$config"
export DASHBOARD_ALLOW=host-exec,read-report
"$DOCKPIPE_BIN" --workflow-file "$source_dir/config.yml" > workflow.json
cmp workflow.json direct.json
echo 'changed' >> "$source_dir/assets/testpipe"
if "$DOCKPIPE_BIN" package compile workflow --force --workdir "$work" --from "$source_dir" 2>error.log; then
    echo "Modified executable accepted" >&2
    exit 1
fi
grep -q 'digest mismatch' error.log
