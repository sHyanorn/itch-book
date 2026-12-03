// Fuzz target: arbitrary bytes as a decompressed stream through framer, decoder and checks. A frame
// that breaks C1 or a stream that ends inside a frame is the expected way to stop; anything else,
// a crash or a sanitizer report, is a defect.
#include <cstddef>
#include <cstdint>

#include "itchbook/completeness.hpp"
#include "itchbook/frame_reader.hpp"
#include "itchbook/messages.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  // One instance for all inputs: it holds about 7 MB of per-locate counters, too much to rebuild
  // per input. Its counters only accumulate, so earlier inputs cannot change how a frame is parsed.
  static itchbook::Completeness* completeness = new itchbook::Completeness();
  itchbook::MemorySource src(data, size);
  itchbook::FrameReader<itchbook::MemorySource> frames(src, 64);
  try {
    while (frames.next_block([&](std::uint64_t off, const std::uint8_t* p, std::size_t len) {
      completeness->on_frame(off, p, len);
      if (len > 0) itchbook::dispatch(p, len, off, [](const auto&) {});
    })) {
    }
  } catch (const itchbook::FrameError&) {
  } catch (const itchbook::TruncatedStream&) {
  }
  return 0;
}
