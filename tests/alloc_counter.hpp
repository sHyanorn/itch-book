#pragma once

#include <cstdint>

namespace itchbook::test {

// Number of calls to the global allocation functions and to the C allocation functions since the
// process started. The replacements live in alloc_counter.cpp and are linked into the test
// executable only (D012).
std::uint64_t allocation_count() noexcept;

}  // namespace itchbook::test
