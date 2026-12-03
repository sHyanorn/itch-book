#pragma once

// `itchbook check`: reads a file once and reports PROTOCOL.md section 3 and the counts of SPEC.md
// section 9.

#include <cstdint>
#include <string>
#include <vector>

#include "itchbook/completeness.hpp"
#include "itchbook/handler.hpp"

namespace itchbook {

enum class Status { kMet, kNotMet, kNotRun };
const char* to_string(Status s) noexcept;

struct Ranked {
  std::uint64_t rank;
  std::uint16_t locate;
  std::uint64_t book_messages;
};

// The symbols of R-b (PROTOCOL.md 5.3): those with at least one book message, ranked by their
// number of book messages, ties to the lower locate; ranks 1, 2, 3, 5, 10, 30, 100, 300, 1000 and
// 3000 that are at most N, and rank N if N is below 3000 and not already listed.
struct Ranking {
  std::uint64_t n = 0;
  std::vector<Ranked> compared;
};
Ranking rank_symbols(const std::vector<std::uint64_t>& book_messages);

enum class LevelKind { kMap, kSorted, kArray };
const char* to_string(LevelKind k) noexcept;

struct CheckOptions {
  HandlerConfig handler;
  LevelKind levels = LevelKind::kSorted;
};

// What the book reports for R-a (PROTOCOL.md 4.5), copied out of the handler.
struct BookResult {
  LevelKind levels = LevelKind::kSorted;
  std::array<std::array<std::uint64_t, 4>, 22> a1{};
  std::vector<SymbolRa> ra;
  std::array<std::array<std::uint64_t, 2>, 2> c_counts{};
  std::uint64_t a3_head = 0;
  std::uint64_t peak_live = 0;
  std::uint64_t live_at_end = 0;
  std::uint64_t zero_share_orders = 0;
  std::vector<EventDigest> digests;
};

struct CheckResult {
  Completeness completeness;
  BookResult book;
  std::uint64_t input_bytes = 0;
  std::uint64_t stream_bytes = 0;
  std::uint64_t gzip_members = 0;
  Status c1 = Status::kNotRun, c2 = Status::kNotRun, c3 = Status::kNotRun, c5 = Status::kNotRun;
  std::string stop_reason;  // why the run stopped before the end of the file, if it did
  Status overall() const noexcept;
  bool completed() const noexcept { return stop_reason.empty(); }
};

CheckResult run_check(const std::string& path, const CheckOptions& options);
std::string check_report(const CheckResult& r, const std::string& path);

}  // namespace itchbook
