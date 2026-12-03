#pragma once

// SHA-256 (FIPS 180-4), for the file fingerprints of the guard and the run log (PROTOCOL.md 1.4,
// 1.5). Checked against the FIPS 180-4 examples in tests/test_sha256.cpp.

#include <array>
#include <cstdint>
#include <string>

namespace itchbook {

class Sha256 {
 public:
  using Digest = std::array<std::uint8_t, 32>;

  Sha256() noexcept;
  void update(const std::uint8_t* data, std::size_t size) noexcept;
  Digest finish() noexcept;

 private:
  void compress(const std::uint8_t* block) noexcept;
  std::array<std::uint32_t, 8> h_;
  std::array<std::uint8_t, 64> block_{};
  std::size_t used_ = 0;
  std::uint64_t total_ = 0;
};

std::string to_hex(const Sha256::Digest& d);

// SHA-256 of the first `limit` bytes of a file (all of it when it is shorter). Throws on I/O
// errors.
Sha256::Digest sha256_file(const std::string& path, std::uint64_t limit = UINT64_MAX);

}  // namespace itchbook
