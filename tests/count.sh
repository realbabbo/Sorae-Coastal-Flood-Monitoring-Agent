#!/bin/sh
set -eu
export LC_ALL=C
printf 'group,file,lines,bytes\n'
find src tests web vendor Verification -type f \( -name '*.c' -o -name '*.h' -o -name '*.sh' -o -name '*.js' -o -name '*.mjs' -o -name '*.css' -o -name '*.html' \) -print | sort | while read -r f; do
 case "$f" in
 src/*) g=core_c;;
 tests/*.c) g=test_c;;
 Verification/*) g=study_checks;;
 tests/*) g=test_scripts;;
 web/*) g=web;;
 vendor/*) g=third_party_c;;
 esac
 printf '%s,%s,%s,%s\n' "$g" "$f" "$(wc -l < "$f")" "$(wc -c < "$f")"
done
for f in Makefile LIVE_RUN.cmd REPLAY.cmd VERIFY.cmd;do
 printf 'build,%s,%s,%s\n' "$f" "$(wc -l < "$f")" "$(wc -c < "$f")"
done
