#!/bin/sh
set -eu
# Run from the project root. Optional network operation, no private key.
dest=$(mktemp -d)
trap 'rm -rf "$dest"' EXIT
awk -F, 'FNR>1 {print $1}' data/origins.csv data/minute.csv | sort -u > "$dest/stamps"
while read -r ts; do
 curl --fail --silent --show-error --retry 2 --max-time 40 "https://www.weather.go.kr/cgi-bin/aws/nph-aws_txt_min?$ts&0&MINDB_01M&0&0&K" -o "$dest/$ts.html"
 sleep 1
done < "$dest/stamps"
make bin/verify_aws
./bin/verify_aws "$dest" > "$dest/parsed.csv"
diff results/kma_check.csv "$dest/parsed.csv"
(cd "$dest" && sha256sum -c -) < results/kma_raw.sha256
