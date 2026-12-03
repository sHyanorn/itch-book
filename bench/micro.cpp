#include <benchmark/benchmark.h>

#include <array>
#include <cstdint>

#include "itchbook/endian.hpp"

namespace {

void BM_LoadBe64(benchmark::State& state) {
  std::array<std::uint8_t, 64> buf{};
  for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = static_cast<std::uint8_t>(i * 7);
  std::size_t off = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(itchbook::load_be<std::uint64_t>(&buf[off]));
    off = (off + 1) & 31;
  }
}
BENCHMARK(BM_LoadBe64);

}  // namespace

BENCHMARK_MAIN();
