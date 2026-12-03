#!/bin/bash
# The benchmark slot of the development file (PROTOCOL.md sections 6.5 to 6.8).
# Usage: scripts/bench_slot.sh SLOT_DIR INPUT CHECK_JSON NATIVE PACKED ZLIB WINDOWS_TXT
# NATIVE, PACKED and ZLIB are git clones of one commit, each built with the native preset: as is,
# with -DITCHBOOK_DECODE_PACKED=ON, and with -DITCHBOOK_INFLATE_LIB=zlib; clones at different
# commits are refused. CHECK_JSON is the report of `itchbook check` on INPUT from the NATIVE
# build. WINDOWS_TXT is what scripts/precheck.ps1 wrote just before. First scripts/precheck.sh
# (section 6.6): if it fails, the slot runs nothing and exits 3; SLOT_DIR then holds precheck.txt
# only, and a later call with the same SLOT_DIR appends its attempt there. Then writes
# SLOT_DIR/machine.txt, build.json (what each run's build must report), runs/ with every run's
# JSON and stderr, runs.jsonl listing every attempt and its validity, schedule.txt, the
# microbenchmarks' JSON and summary.json.
# Every run is pinned with taskset to vCPU 2 (section 6.5). $PRECHECK replaces
# scripts/precheck.sh in tests; machine.txt names the precheck that ran.
set -euo pipefail
[ $# -eq 7 ] || { sed -n '2,14p' "$0" >&2; exit 2; }
SLOT=$1 INPUT=$2 CHECK=$3 WINDOWS=$7
declare -A BUILD=([native]=$4 [packed]=$5 [zlib]=$6)
CPU=2
HERE=$(cd "$(dirname "$0")" && pwd)
PRECHECK=${PRECHECK:-$HERE/precheck.sh}
TOOLS=$(cd "$HERE/../tools" && pwd)
summary() { python3 -I "$TOOLS/bench_summary.py" "$@"; }

[ ! -e "$SLOT/runs" ] || { echo "bench_slot.sh: $SLOT already holds runs" >&2; exit 2; }
for b in native packed zlib; do
  [ -x "${BUILD[$b]}/build/native/itchbook" ] || { echo "bench_slot.sh: no build in ${BUILD[$b]}" >&2; exit 2; }
done
COMMIT=$(git -C "${BUILD[native]}" rev-parse HEAD)
for b in packed zlib; do
  at=$(git -C "${BUILD[$b]}" rev-parse HEAD)
  [ "$at" = "$COMMIT" ] || { echo "bench_slot.sh: $b is at $at, native at $COMMIT" >&2; exit 2; }
done
bash "$PRECHECK" "$SLOT" "$WINDOWS" || exit 3
mkdir -p "$SLOT/runs"
summary build "$SLOT" "$COMMIT"

{
  echo "# Benchmark slot $(date -u +%FT%TZ)"
  echo "precheck: $PRECHECK"
  for b in native packed zlib; do
    echo "$b: ${BUILD[$b]} at $COMMIT"
  done
  echo "pinned to vCPU $CPU"
  uname -srvmo
  gcc --version | head -1
  grep -m1 '^flags' /proc/cpuinfo
  sha256sum "$INPUT"
  lscpu
} > "$SLOT/machine.txt"

summary schedule "$CHECK" > "$SLOT/schedule.txt"

declare -A RERUNS ATTEMPT
# Runs one configuration once; returns 0 if the run is valid (PROTOCOL.md 6.7).
run() {
  local round=$1 name=$2 build=$3; shift 3
  local key="$round-$name"
  ATTEMPT[$key]=$(( ${ATTEMPT[$key]:-0} + 1 ))
  local out
  out="$SLOT/runs/r$(printf %02d "$round")-$name-${ATTEMPT[$key]}.json"
  local status=0
  taskset -c "$CPU" "${BUILD[$build]}/build/native/itchbook" bench "$INPUT" "$@" --out "$out" \
    < /dev/null 2> "$out.stderr" || status=$?
  summary record "$SLOT" "$CHECK" "$round" "$name" "${ATTEMPT[$key]}" "$out" "$status" < /dev/null
}

# An invalid run is repeated at the end of its round, at most twice per configuration in the slot.
end_of_round() {
  local round=$1 line name build args
  for line in "${FAILED[@]}"; do
    read -r name build args <<< "$line"
    while [ "${RERUNS[$name]:-0}" -lt 2 ]; do
      RERUNS[$name]=$(( ${RERUNS[$name]:-0} + 1 ))
      # shellcheck disable=SC2086 # args are words from schedule.txt
      if run "$round" "$name" "$build" $args; then break; fi
    done
  done
  FAILED=()
}

FAILED=()
current=0
while read -r round name build args; do
  if [ "$round" != "$current" ]; then
    [ "$current" -eq 0 ] || end_of_round "$current"
    FAILED=()
    current=$round
  fi
  # shellcheck disable=SC2086
  if ! run "$round" "$name" "$build" $args && [ "$round" -gt 0 ]; then
    FAILED+=("$name $build $args")
  fi
done < "$SLOT/schedule.txt"
end_of_round "$current"

# Microbenchmarks (section 6.8), reported beside the slot and choosing nothing.
micro() {
  local build=$1; shift
  local status=0
  taskset -c "$CPU" "${BUILD[$build]}/build/native/itchbook_micro" --benchmark_repetitions=10 \
    --benchmark_enable_random_interleaving=true --benchmark_out="$SLOT/micro-$build.json" \
    --benchmark_out_format=json "$@" < /dev/null > "$SLOT/micro-$build.txt" 2>&1 || status=$?
  echo "micro $build: exit $status" | tee -a "$SLOT/machine.txt"
}
micro native
micro packed --benchmark_filter=BM_Decode

summary summary "$SLOT" "$CHECK"
echo "# Slot ended $(date -u +%FT%TZ)" >> "$SLOT/machine.txt"
