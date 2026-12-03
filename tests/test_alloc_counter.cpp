#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "alloc_counter.hpp"

namespace {

using itchbook::test::allocation_count;

// Escapes a pointer so the compiler cannot elide the allocation that produced it.
void escape(void* p) { asm volatile("" : : "g"(p) : "memory"); }

TEST(AllocationCounter, CountsEveryAllocation) {
  const auto before = allocation_count();
  auto a = std::make_unique<int>(1);
  escape(a.get());
  std::vector<int> v;
  v.reserve(100);
  escape(v.data());
  EXPECT_EQ(allocation_count() - before, 2u);
}

TEST(AllocationCounter, CountsNothingWithoutAllocation) {
  std::vector<int> v(64);
  const auto before = allocation_count();
  for (int i = 0; i < 64; ++i) v[static_cast<std::size_t>(i)] = i;
  escape(v.data());
  EXPECT_EQ(allocation_count(), before);
}

}  // namespace
