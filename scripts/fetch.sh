#!/bin/bash
# Fetches one sample file and its checksum file from Nasdaq's sample directory (DATA.md).
# Usage: scripts/fetch.sh development   (into $ITCH_DATA)
#        scripts/fetch.sh final         (into $ITCH_FINAL; only after the development file passed)
# Each file is one whole-file HTTPS request: no range requests, no retry loop. Any refusal stops the
# script. If the MD5 differs from the checksum file, the data file is deleted and fetched once
# more; if it differs again, the script stops.
set -euo pipefail

BASE=https://emi.nasdaq.com/ITCH
case "${1:-}" in
  development)
    DIR=${ITCH_DATA:?set ITCH_DATA}
    NAME=20191230.BX_ITCH_50.gz
    URL="$BASE/Nasdaq%20BX%20ITCH/$NAME"
    SIZE=390561039
    ;;
  final)
    DIR=${ITCH_FINAL:?set ITCH_FINAL}
    NAME=12302019.NASDAQ_ITCH50.gz
    URL="$BASE/Nasdaq%20ITCH/$NAME"
    SIZE=3524013057
    DEV=${ITCH_DATA:?set ITCH_DATA}/20191230.BX_ITCH_50.gz.fetch.txt
    grep -q '^md5: match$' "$DEV" 2>/dev/null || { echo "fetch the development file first" >&2; exit 1; }
    ;;
  *)
    echo "usage: fetch.sh development|final" >&2
    exit 2
    ;;
esac

mkdir -p "$DIR"
cd "$DIR"
get() { curl --fail --silent --show-error --proto '=https' --output "$2" "$1"; }

[ -s "$NAME.md5sum" ] || get "$URL.md5sum" "$NAME.md5sum"
EXPECTED=$(grep -oE '\b[0-9a-fA-F]{32}\b' "$NAME.md5sum" | head -1 | tr A-F a-f)
[ -n "$EXPECTED" ] || { echo "no MD5 in $NAME.md5sum" >&2; exit 1; }

for attempt in 1 2; do
  [ -s "$NAME" ] || get "$URL" "$NAME"
  ACTUAL=$(md5sum "$NAME" | cut -d' ' -f1)
  [ "$ACTUAL" = "$EXPECTED" ] && break
  echo "MD5 mismatch on attempt $attempt: expected $EXPECTED, got $ACTUAL" >&2
  rm -f "$NAME"
  [ "$attempt" = 2 ] && exit 1
done

BYTES=$(stat -c %s "$NAME")
{
  echo "file: $NAME"
  echo "url: $URL"
  echo "checked_utc: $(date -u +%FT%TZ)"
  echo "bytes: $BYTES (directory listing: $SIZE)"
  echo "md5: match"
  echo "md5_value: $ACTUAL"
  echo "sha256: $(sha256sum "$NAME" | cut -d' ' -f1)"
  echo "sha256_first_mib: $(head -c 1048576 "$NAME" | sha256sum | cut -d' ' -f1)"
} > "$NAME.fetch.txt"
cat "$NAME.fetch.txt"
[ "$BYTES" = "$SIZE" ] || { echo "size differs from the directory listing" >&2; exit 1; }
