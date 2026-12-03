#include "itchbook/timer.hpp"

#include <ctime>

namespace itchbook {

std::uint64_t monotonic_ns() noexcept {
  timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<std::uint64_t>(ts.tv_sec) * 1'000'000'000u +
         static_cast<std::uint64_t>(ts.tv_nsec);
}

std::uint64_t calibrate_tsc_hz(std::uint64_t interval_ns) noexcept {
  const std::uint64_t ns0 = monotonic_ns();
  const std::uint64_t t0 = read_tsc();
  std::uint64_t ns1 = ns0;
  while (ns1 - ns0 < interval_ns) ns1 = monotonic_ns();
  const std::uint64_t t1 = read_tsc();
  __extension__ using u128 = unsigned __int128;  // ticks * 1e9 overflows 64 bits past ~6 s
  const u128 ticks = t1 - t0;
  return static_cast<std::uint64_t>(ticks * 1'000'000'000u / (ns1 - ns0));
}

}  // namespace itchbook
