#!/bin/bash
# Records what PROTOCOL.md section 6 needs to know about this machine (TASKS.md M0, D013).
# Usage: [COMMIT=<hash>] scripts/machine_check.sh BUILD_DIR > bench-results/machine/<time>-wsl.txt
# BUILD_DIR is a portable or native build; COMMIT names the commit when the tree has no git data.
set -uo pipefail
BUILD=${1:?usage: machine_check.sh BUILD_DIR}
cache() { sed -n "s/^$1:[A-Z]*=//p" "$BUILD/CMakeCache.txt"; }
CXX=$(cache CMAKE_CXX_COMPILER)

section() { printf '\n## %s\n' "$1"; }

echo "# Machine check $(date -u +%FT%TZ)"
echo "commit: ${COMMIT:-$(git rev-parse HEAD 2>/dev/null || echo unknown)}"
echo "build type: $(cache CMAKE_BUILD_TYPE)"
echo "flags: $(cache CMAKE_CXX_FLAGS) $(cache "CMAKE_CXX_FLAGS_$(cache CMAKE_BUILD_TYPE | tr a-z A-Z)")"
section "System"
uname -srvmo
grep -E '^(PRETTY_NAME)=' /etc/os-release
section "Compiler and tools"
"$CXX" --version | head -1
cmake --version | head -1
python3 --version
sha256sum --version | head -1  # coreutils, used for SHA-256 (D022)
section "Sanitizer runtimes"
probe=$(mktemp -d)
printf 'int main(){int a[2]={0,1};return a[1]-1;}\n' > "$probe/p.cpp"
if "$CXX" -fsanitize=address,undefined -o "$probe/p" "$probe/p.cpp" && "$probe/p"; then
  echo "AddressSanitizer and UndefinedBehaviorSanitizer: build and run"
else
  echo "AddressSanitizer and UndefinedBehaviorSanitizer: FAILED"
fi
rm -rf "$probe"
section "lscpu"
lscpu
section "Counter flags"
for f in constant_tsc nonstop_tsc rdtscp tsc_known_freq; do
  if grep -qw "$f" /proc/cpuinfo; then echo "$f: present"; else echo "$f: absent"; fi
done
section "Clock source"
echo "current: $(cat /sys/devices/system/clocksource/clocksource0/current_clocksource)"
echo "available: $(cat /sys/devices/system/clocksource/clocksource0/available_clocksource)"
section "perf_event_paranoid"
cat /proc/sys/kernel/perf_event_paranoid
section "Timer costs and hardware counters (machine_check)"
"$BUILD/machine_check"
