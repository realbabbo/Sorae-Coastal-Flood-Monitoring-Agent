#!/bin/sh
# Force a fresh read without touching the normal verified cache.
set -eu
dest=$(mktemp -d)
trap 'rm -rf "$dest"' EXIT
sha256sum --quiet -c Verification/inputs.sha256
sh Verification/download.sh "$dest"
make -s bin/verify_aws
mkdir -p "$dest/data" "$dest/results"
bin/verify_aws "$dest" "$dest"
(cd "$dest" && sha256sum --quiet -c -) < Verification/fields.sha256
echo 'PASS 316/316 RN60 from a fresh KMA download.'
