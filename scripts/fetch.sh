#!/bin/bash
# Fetches one sample file from Nasdaq's sample directory.
# Usage: scripts/fetch.sh development   (into $ITCH_DATA)
#        scripts/fetch.sh final         (into $ITCH_FINAL; only after the development file passed)
# One whole-file HTTPS GET: no range request, no retry; any HTTP status other than 200 stops the
# script. The host answered 404 for the BX file's .md5sum on 2026-12-03, so checksum files are not
# requested: the size must equal the one in docs/DATA.md and the directory listing's, the MD5,
# SHA-256 and first-MiB SHA-256 computed here are recorded beside the file, and `itchbook check`
# verifies every gzip member's CRC-32 and length (C2). The final file is requested only once the development file's
# `itchbook check --out $ITCH_DATA/20191230.BX_ITCH_50.check.json` reported completeness met.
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
    DEV=${ITCH_DATA:?set ITCH_DATA}
    grep -q '^size: match$' "$DEV/20191230.BX_ITCH_50.gz.fetch.txt" 2>/dev/null &&
      grep -q '"completeness":"met"' "$DEV/20191230.BX_ITCH_50.check.json" 2>/dev/null ||
      { echo "fetch and check the development file first" >&2; exit 1; }
    ;;
  *)
    echo "usage: fetch.sh development|final" >&2
    exit 2
    ;;
esac

mkdir -p "$DIR"
cd "$DIR"
if [ -e "$NAME" ] || [ -e "$NAME.part" ]; then
  echo "$DIR/$NAME or its .part exists; not fetching again" >&2
  exit 1
fi

# The download lands in .part, which is removed unless it passes; only a complete file of the
# listed size ever carries the file's name.
trap 'rm -f "$NAME.part"' EXIT
START=$(date -u +%FT%TZ)
STATUS=$(curl --silent --show-error --proto '=https' --output "$NAME.part" --write-out '%{http_code}' "$URL")
if [ "$STATUS" != 200 ]; then
  echo "HTTP $STATUS for $URL; stopped" >&2
  exit 1
fi
BYTES=$(stat -c %s "$NAME.part")
if [ "$BYTES" != "$SIZE" ]; then
  echo "$BYTES bytes, the directory lists $SIZE; deleted and stopped" >&2
  exit 1
fi
MD5=$(md5sum "$NAME.part" | cut -d' ' -f1)
SHA=$(sha256sum "$NAME.part" | cut -d' ' -f1)
SHA_MIB=$(head -c 1048576 "$NAME.part" | sha256sum | cut -d' ' -f1)
for h in "$MD5" "$SHA" "$SHA_MIB"; do
  [ -n "$h" ] || { echo "a hash could not be computed; stopped" >&2; exit 1; }
done
mv "$NAME.part" "$NAME"
trap - EXIT

cat > "$NAME.fetch.txt" <<EOT
file: $NAME
url: $URL
requested_utc: $START
http_status: $STATUS
bytes: $BYTES (directory listing: $SIZE)
size: match
md5: $MD5
sha256: $SHA
sha256_first_mib: $SHA_MIB
EOT
cat "$NAME.fetch.txt"
