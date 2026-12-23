#!/bin/sh
set -eu
root=$PWD
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
mkdir "$temp/results"
cp -R data "$temp/data"
if [ "$#" = 0 ]; then make bin/feedback_test; fi
bindir=${1:-$root/bin}
cd "$temp"
"$bindir/feedback_test"
unset KMA_AUTH_KEY KHOA_SERVICE_KEY OPENAI_API_KEY
status=0
"$bindir/sorae" --live > empty.txt 2>msg.txt || status=$?
test "$status" = 2 && test ! -s empty.txt && grep -q KMA_AUTH_KEY msg.txt || exit 1
echo "PASS no credentials: exit 2, no live output"
"$bindir/sorae" --compare
cmp "$root/results/compare.csv" results/compare.csv
"$bindir/sorae" --export > runs.json
cmp runs.json "$root/results/runs.json"
echo "PASS exact reproduction of all comparison rows and traces"
mv data/minute.csv data/hold.csv
if "$bindir/sorae" --compare >/dev/null 2>&1; then exit 1; fi
echo "PASS missing source data rejected"
