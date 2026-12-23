#!/bin/sh
set -eu
export LC_ALL=C
root=$PWD
mode=$1
stage=$2
out=reproduced/$mode
if [ "$stage" = raw ]; then out=reproduced/raw; fi
mkdir -p "$out"
# Only a complete, current run writes a success marker. Build in a clean folder.
rm -f "$out/PASS"
tmp=$(mktemp -d .verify-work.XXXXXXXX)
trap 'rm -rf "$tmp"' EXIT
trap 'exit 2' HUP INT TERM
sh Verification/raw.sh "$mode" "$tmp"
if [ "$stage" = full ]; then
  (
    cd "$tmp"
    unset KMA_AUTH_KEY KHOA_SERVICE_KEY OPENAI_API_KEY
    KMA_AUTH_KEY=unit-key KHOA_SERVICE_KEY=unit-key OPENAI_API_KEY=unit-key "$root/bin/unit"
    "$root/bin/sorae" --compare
    "$root/bin/sorae" --export > results/runs.json
    sh "$root/tests/integration.sh" "$root/bin"
    "$root/bin/check_sorae" memory > results/observations.csv
    "$root/bin/check_sorae" synthetic > results/synthetic.csv
    "$root/bin/conflict_case"
    "$root/bin/study"
    KMA_AUTH_KEY=fixture-kma KHOA_SERVICE_KEY=fixture-khoa OPENAI_API_KEY=fixture-secret OPENAI_MODEL=gpt-4.1-mini "$root/bin/scenarios"
    rm -f results/live.jsonl results/feedback.csv
    sha256sum --quiet -c "$root/Verification/outputs.sha256"
  )
  for f in compare.csv runs.json orders.csv mock.json outage.json; do
    if [ -f "results/$f" ]; then cmp "$tmp/results/$f" "results/$f"; fi
  done
  cmp "$tmp/results/observations.csv" Verification/observations.csv
  cmp "$tmp/results/synthetic.csv" Verification/synthetic.csv
  echo 'PASS regenerated outputs: compare.csv, runs.json, orders.csv, observations.csv, synthetic.csv, mock.json, outage.json.'
fi
mkdir -p "$out/data" "$out/results"
cp "$tmp"/data/* "$out/data/"
cp "$tmp"/results/* "$out/results/"
printf '%s %s\n' "$mode" "$stage" > "$out/PASS"
echo "PASS $mode $stage: $out/"
