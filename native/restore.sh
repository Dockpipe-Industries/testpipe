#!/usr/bin/env bash
# Rehearse an unpublished PipeKit candidate in an isolated, local registry.
set -euo pipefail
umask 077
source_root=$(cd "$(dirname "$0")" && pwd)
sdk=$(realpath "$1")
candidate=$(realpath "$2")
mkdir "$3"
cd "$3"
work=$PWD
cli="$sdk/bin/pipelang"
sha=fba28b0404371fe5b1da64ea4a4670aaea69515468f798a4d1e0275d7535e51b
echo "$sha  $sdk/share/pipelang-model/sdk-manifest.json" | sha256sum -c -
mkdir controls desktop desktop/src
cp -R "$candidate/src" "$candidate/README.md" controls/
jq --arg sdk "$sha" '.sdk_sha256 = $sdk' "$candidate/pipelang.json" > controls/pipelang.json
cp "$source_root/pipelang.json" desktop/
"$cli" package pack --project-root "$work/controls" --publisher pipekit
trap 'rm -f "$work/controls.key" "$work/admin/signing.key"' EXIT
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out controls.key
openssl pkey -in controls.key -pubout -out controls.pem
"$cli" package init-registry --registry local --admin "$work/admin"
"$cli" package sign --project-root "$work/controls" --publisher pipekit --key "$work/controls.key"
"$cli" package authorize --registry local --admin "$work/admin" --name PipeKit.Controls \
    --publisher pipekit --public-key "$work/controls.pem"
"$cli" package publish --registry local --admin "$work/admin" --project-root "$work/controls" \
    --identity PipeKit.Controls@0.1.0 --primary "$work/registry" --mirror "$work/mirror"
cp admin/local.pem admin/local.floor desktop/
"$cli" package update --project-root "$work/desktop" --origin "$work/registry"
cmp "$source_root/pipelang.lock.json" desktop/pipelang.lock.json
"$cli" package install --project-root "$work/desktop" --cache "$work/cache" --origin "$work/registry"
"$cli" package install --project-root "$work/desktop" --cache "$work/cache" --offline
grep -qx 'downloads=0' desktop/.pipelang/install.receipt
