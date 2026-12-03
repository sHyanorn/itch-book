// Fuzz target: arbitrary bytes as a decompressed stream through framer, decoder, checks and the
// books of all three level structures. A frame that breaks C1, a stream that ends inside a frame,
// an invalid Buy/Sell Indicator or a full pool is an expected way to stop; a crash, a sanitizer
// report, a broken invariant (SPEC.md section 8) or books that differ between the three structures
// after the same input is a defect.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "itchbook/completeness.hpp"
#include "itchbook/frame_reader.hpp"
#include "itchbook/handler.hpp"
#include "itchbook/messages.hpp"

namespace {

const itchbook::HandlerConfig kConfig{4096, 8192, 8 << 20, 16, 'Q', true};

// Runs the input through one structure's books; returns false if a capacity ran out, in which case
// the structures may stop at different messages and are not compared.
template <template <class> class L>
bool run(const std::uint8_t* data, std::size_t size, std::uint64_t& digest) {
  // One instance per structure, reset per input: building 65,536 books for every input is too slow.
  static itchbook::Completeness* completeness = new itchbook::Completeness();
  static itchbook::Handler<L>* handler = new itchbook::Handler<L>(kConfig);
  completeness->reset();
  handler->reset();
  itchbook::MemorySource src(data, size);
  itchbook::FrameReader<itchbook::MemorySource> frames(src, 64);
  bool comparable = true;
  try {
    while (frames.next_block([&](std::uint64_t off, const std::uint8_t* p, std::size_t len) {
      completeness->on_frame(off, p, len);
      if (len > 0) handler->on_payload(off, p, len);
    })) {
    }
  } catch (const itchbook::FrameError&) {
  } catch (const itchbook::TruncatedStream&) {
  } catch (const itchbook::DataError&) {
  } catch (const itchbook::CapacityError&) {
    comparable = false;
  }
  handler->check_invariants();  // throws InvariantError, which ends the fuzz run as a crash
  digest = handler->digest();
  return comparable;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  std::uint64_t map = 0, sorted = 0, array = 0;
  const bool a = run<itchbook::MapLevels>(data, size, map);
  const bool b = run<itchbook::SortedLevels>(data, size, sorted);
  const bool c = run<itchbook::ArrayLevels>(data, size, array);
  if (a && b && c && (map != sorted || map != array)) {
    std::fprintf(stderr, "level structures disagree: %016llx %016llx %016llx\n",
                 static_cast<unsigned long long>(map), static_cast<unsigned long long>(sorted),
                 static_cast<unsigned long long>(array));
    std::abort();
  }
  return 0;
}
