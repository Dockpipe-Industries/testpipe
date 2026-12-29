#!/usr/bin/env bash
set -euo pipefail
assets=$(cd "$(dirname "$0")/.." && pwd)
project=$(mktemp)
trap 'rm -f "$project"' EXIT
echo '{"schema":1,"project":"smoke"}' > "$project"
program="$assets/testpipe"
if [[ -f "$program.exe" ]]; then
    program="$program.exe"
fi
"$program" inspect "$project" | grep -q '"project": "smoke"'
