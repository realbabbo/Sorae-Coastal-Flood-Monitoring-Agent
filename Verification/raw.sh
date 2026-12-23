#!/bin/sh
set -eu
if [ ! -f data/kma_202408.tar.xz ]; then
    exec bin/verify_aws --reference
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tar -xJf data/kma_202408.tar.xz -C "$work"
(cd "$work" && sha256sum --quiet -c -) < results/kma_raw.sha256
bin/verify_aws "$work" > "$work/recomputed.csv"
cmp results/kma_check.csv "$work/recomputed.csv"
echo 'PASS archived minute reports and RN60 reference.'
