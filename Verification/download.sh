#!/bin/sh
# Fetch only the 79 public minute reports in the experiment. No API account needed.
set -eu
dest=${1:-.kma-cache}
manifest=results/kma_raw.sha256
umask 077
mkdir -p "$dest"
part="$dest/.report-$$.part"
trap 'rm -f "$part"' EXIT
trap 'exit 2' HUP INT TERM
if ! awk 'NF != 2 || length($1) != 64 || $1 !~ /^[0-9a-f]+$/ || length($2) != 17 ||
  $2 !~ /^2024082[23][0-2][0-9][0-5][0-9][.]html$/ || last >= $2 { exit 1 }
  { last = $2 } END { if (NR != 79) exit 1 }' "$manifest"; then
  echo 'Invalid KMA manifest. Download a clean copy of the repository.' >&2; exit 1
fi
check() { printf '%s  %s\n' "$hash" "$1" | sha256sum --quiet -c -; }
i=0
while read -r hash file; do
  i=$((i+1))
  if [ -f "$dest/$file" ]; then
    if ! check "$dest/$file"; then
      echo "Cached report differs: $file. Move that report out of $dest and retry." >&2; exit 1
    fi
    continue
  fi
  ts=${file%.html}
  url="https://www.weather.go.kr/cgi-bin/aws/nph-aws_txt_min?$ts&0&MINDB_01M&0&0&K"
  if [ -t 2 ]; then printf '\rKMA %2d/79  KST %s' "$i" "$ts" >&2; fi
  if ! curl -q --proto '=https' -fsS --retry 3 --retry-delay 2 --max-time 60 --connect-timeout 20 --max-filesize 2097152 -o "$part" "$url"; then
    printf '\nKMA download failed at %s. Retry make verify to resume. make offline checks station data only.\n' "$ts" >&2; exit 1
  fi
  if ! check "$part"; then
    printf '\nKMA response differs from the archived original at %s. Full check stopped. See docs/VALIDATION.md.\n' "$ts" >&2; exit 1
  fi
  mv "$part" "$dest/$file"
  sleep 0.3
done < "$manifest"
if [ -t 2 ]; then printf '\n' >&2; fi
(cd "$dest" && sha256sum --quiet -c -) < "$manifest"
echo 'PASS KMA original HTML: SHA-256 79/79 (KST 2024-08-22 and 2024-08-23).'
