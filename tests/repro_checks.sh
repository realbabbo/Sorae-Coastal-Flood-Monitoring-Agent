#!/bin/sh
# Regression tests use private temporary files and never call a remote service.
set -eu
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
trap 'exit 2' HUP INT TERM
mkdir "$tmp/bin" "$tmp/data" "$tmp/results" "$tmp/Verification" "$tmp/tests" "$tmp/.kma-cache"
cp bin/scenarios bin/verify_aws bin/sorae bin/unit bin/feedback_test bin/check_sorae bin/conflict_case bin/study "$tmp/bin/"
cp data/forecast.csv data/photos.csv data/aws_precip.csv "$tmp/data/"
cp results/kma_raw.sha256 "$tmp/results/"
cp Verification/*.sh Verification/*.sha256 Verification/observations.csv Verification/synthetic.csv "$tmp/Verification/"
cp tests/integration.sh "$tmp/tests/"
cd "$tmp"
# Do not copy replay, minute, kma_check, compare, orders or runs.
sh Verification/reproduce.sh offline full >good.log 2>&1 || { cat good.log; exit 1; }
test -f reproduced/offline/PASS
echo 'PASS fresh build without replay.csv, minute.csv, kma_check.csv or prior agent outputs.'
reject(){
    if sh Verification/reproduce.sh "$1" full >bad.log 2>&1; then
        echo "Unexpected success: $2" >&2; exit 1
    fi
    test ! -f "reproduced/$1/PASS"
    grep -q "$3" bad.log || { cat bad.log; exit 1; }
    echo "PASS rejected $2."
}
sed 's/^202408230645,565,0.5,0.5,/202408230645,565,0.5,0,/' "$root/data/aws_precip.csv" > data/aws_precip.csv
reject offline 'a changed RN60' 'FAILED'
sed '2d' "$root/data/aws_precip.csv" > data/aws_precip.csv
reject offline 'a missing station' 'station or timestamp mismatch'
cp "$root/data/aws_precip.csv" data/
printf 'altered\n' > .kma-cache/202408220529.html
reject online 'a damaged KMA page, without falling back to a CSV' 'Cached report differs'
sed '2d' "$root/results/kma_raw.sha256" > results/kma_raw.sha256
reject online 'a missing KMA timestamp' 'FAILED'
