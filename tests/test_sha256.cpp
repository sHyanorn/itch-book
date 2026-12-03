#include <gtest/gtest.h>

#include <string>

#include "itchbook/sha256.hpp"
#include "synth.hpp"

namespace {

using itchbook::Sha256;
using itchbook::to_hex;

std::string hash(const std::string& s, std::size_t chunk) {
  Sha256 sha;
  for (std::size_t i = 0; i < s.size(); i += chunk) {
    const std::size_t n = s.size() - i < chunk ? s.size() - i : chunk;
    sha.update(reinterpret_cast<const std::uint8_t*>(s.data() + i), n);
  }
  return to_hex(sha.finish());
}

// The examples of FIPS 180-4 (NIST CSRC example values), each fed in chunks of several sizes.
TEST(Sha256, MatchesTheFipsExamples) {
  const std::string million(1'000'000, 'a');
  const std::pair<std::string, std::string> cases[] = {
      {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
      {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
      {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
       "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"},
      {million, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"},
  };
  for (const auto& [input, digest] : cases) {
    for (const std::size_t chunk : {1u, 7u, 63u, 64u, 65u, 1000u}) {
      if (input.size() > 100'000 && chunk < 63) continue;
      EXPECT_EQ(hash(input, chunk), digest) << input.size() << " bytes in chunks of " << chunk;
    }
  }
}

TEST(Sha256, HashesAFileAndItsPrefix) {
  const std::string text = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
  itchbook::test::TempFile f(itchbook::test::Bytes(text.begin(), text.end()));
  EXPECT_EQ(to_hex(itchbook::sha256_file(f.path())),
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  EXPECT_EQ(to_hex(itchbook::sha256_file(f.path(), 3)),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

}  // namespace
