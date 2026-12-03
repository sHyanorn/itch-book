#!/bin/bash
# Records what PROTOCOL.md section 6 needs to know about this machine (TASKS.md M0, D013).
# Usage: scripts/machine_check.sh BUILD_DIR > bench-results/machine/<date>.txt
set -uo pipefail
BUILD=${1:?usage: machine_check.sh BUILD_DIR}

section() { printf '\n## %s\n' "$1"; }

echo "# Machine check $(date -u +%FT%TZ)"
section "System"
uname -srvmo
grep -E '^(PRETTY_NAME)=' /etc/os-release
section "Compiler and tools"
g++ --version | head -1
cmake --version | head -1
python3 --version
section "Sanitizer runtimes"
printf 'int main(){int a[2]={0,1};return a[1]-1;}\n' > /tmp/san_probe.cpp
if g++ -fsanitize=address,undefined -o /tmp/san_probe /tmp/san_probe.cpp && /tmp/san_probe; then
  echo "AddressSanitizer and UndefinedBehaviorSanitizer: build and run"
else
  echo "AddressSanitizer and UndefinedBehaviorSanitizer: FAILED"
fi
rm -f /tmp/san_probe /tmp/san_probe.cpp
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
