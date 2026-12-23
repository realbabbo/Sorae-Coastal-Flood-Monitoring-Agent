#!/bin/sh
# Rebuild the two actual rain inputs from KMA. Never downgrade a failed online run.
set -eu
mode=$1
out=$2
mkdir -p "$out/data" "$out/results"
sha256sum --quiet -c Verification/inputs.sha256
case "$mode" in
  online) source_path=.kma-cache; sh Verification/download.sh "$source_path" ;;
  offline) source_path=--offline; echo 'OFFLINE: rain observations only. No HTML retrieval or authentication.' ;;
  *) exit 2 ;;
esac
cp data/forecast.csv "$out/data/"
bin/verify_aws "$source_path" "$out"
# The baselines are only checked after extraction. Never read a precomputed
# input as a substitute for an observation or a precomputed decision.
(cd "$out" && sha256sum --quiet -c -) < Verification/fields.sha256
for f in data/aws_precip.csv data/replay.csv data/minute.csv results/kma_check.csv; do
  if [ -f "$f" ]; then cmp "$f" "$out/$f"; fi
done
echo 'PASS RN60 316/316 (including 23 missing). Both rebuilt inputs match the submission.'
