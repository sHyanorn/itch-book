#!/bin/bash
# Fetches one sample file from Nasdaq's sample directory.
# Usage: scripts/fetch.sh development   (into $ITCH_DATA)
#        scripts/fetch.sh final         (into $ITCH_FINAL; only after the development file passed)
# One whole-file HTTPS GET: no range request, no retry; any HTTP status other than 200 stops the
# script. The host answers 404 for the .md5sum files its directory lists, so they are not
# requested: the size must equal the directory listing's, `itchbook check` verifies every gzip
# member's CRC-32 and length (C2), and the MD5, SHA-256 and first-MiB SHA-256 computed here are
# recorded beside the file.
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
    grep -q '^size: match$' "$DEV" 2>/dev/null || { echo "fetch the development file first" >&2; exit 1; }
    ;;
  *)
    echo "usage: fetch.sh development|final" >&2
    exit 2
    ;;
esac

mkdir -p "$DIR"
cd "$DIR"
if [ -e "$NAME" ]; then echo "$DIR/$NAME exists; not fetching it again" >&2; exit 1; fi

START=$(date -u +%FT%TZ)
STATUS=$(curl --silent --show-error --proto '=https' --output "$NAME.part" --write-out '%{http_code}' "$URL")
if [ "$STATUS" != 200 ]; then
  rm -f "$NAME.part"
  echo "HTTP $STATUS for $URL; stopped" >&2
  exit 1
fi
mv "$NAME.part" "$NAME"

BYTES=$(stat -c %s "$NAME")
{
  echo "file: $NAME"
  echo "url: $URL"
  echo "requested_utc: $START"
  echo "http_status: $STATUS"
  echo "bytes: $BYTES (directory listing: $SIZE)"
  [ "$BYTES" = "$SIZE" ] && echo "size: match" || echo "size: MISMATCH"
  echo "md5: $(md5sum "$NAME" | cut -d' ' -f1)"
  echo "sha256: $(sha256sum "$NAME" | cut -d' ' -f1)"
  echo "sha256_first_mib: $(head -c 1048576 "$NAME" | sha256sum | cut -d' ' -f1)"
} > "$NAME.fetch.txt"
cat "$NAME.fetch.txt"
[ "$BYTES" = "$SIZE" ] || { echo "size differs from the directory listing; stopped" >&2; exit 1; }
