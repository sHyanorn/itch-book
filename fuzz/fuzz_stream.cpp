// Fuzz target: arbitrary bytes as a decompressed stream through framer, decoder, checks and the
// books of all three level structures. A frame that breaks C1, a stream that ends inside a frame,
// an invalid Buy/Sell Indicator or a full pool is an expected way to stop; a crash, a sanitizer
// report or a broken invariant (SPEC.md section 8) after any input is a defect.
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "itchbook/completeness.hpp"
#include "itchbook/frame_reader.hpp"
#include "itchbook/handler.hpp"
#include "itchbook/messages.hpp"

namespace {

template <template <class> class L>
void run(const std::uint8_t* data, std::size_t size) {
  // One instance per structure, reset per input: building 65,536 books for every input is too slow.
  static itchbook::Completeness* completeness = new itchbook::Completeness();
  static itchbook::Handler<L>* handler =
      new itchbook::Handler<L>(itchbook::HandlerConfig{4096, 8192, 8 << 20, 16, 'Q', true});
  completeness->reset();
  handler->reset();
  itchbook::MemorySource src(data, size);
  itchbook::FrameReader<itchbook::MemorySource> frames(src, 64);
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
  }
  handler->check_invariants();  // throws InvariantError, which ends the fuzz run as a crash
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  switch (size % 3) {
    case 0:
      run<itchbook::MapLevels>(data, size);
      break;
    case 1:
      run<itchbook::SortedLevels>(data, size);
      break;
    default:
      run<itchbook::ArrayLevels>(data, size);
      break;
  }
  return 0;
}
