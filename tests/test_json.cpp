#include <gtest/gtest.h>

#include <string>

#include "itchbook/json.hpp"

namespace {

using itchbook::Json;
using itchbook::json_escape;

TEST(Json, EscapesQuotesAndBackslashes) {
  EXPECT_EQ(json_escape("a\"b"), R"("a\"b")");
  EXPECT_EQ(json_escape(R"(C:\x)"), R"("C:\\x")");
}

TEST(Json, EscapesControlCharacters) {
  EXPECT_EQ(json_escape(std::string("a\nb\x01", 4)), R"("a\u000ab\u0001")");
  EXPECT_EQ(json_escape(std::string(1, '\0')), R"("\u0000")");
  EXPECT_EQ(json_escape("\x1f"), R"("\u001f")");
}

TEST(Json, PassesNonAsciiUtf8Through) {
  // U+00E9 in UTF-8 is C3 A9; JSON allows it unescaped.
  EXPECT_EQ(json_escape("caf\xc3\xa9"), "\"caf\xc3\xa9\"");
  EXPECT_EQ(json_escape("\x7f"), "\"\x7f\"");
}

TEST(Json, WritesNestedContainers) {
  Json j;
  j.begin_object().value("n", std::uint64_t{18'446'744'073'709'551'615u}).value("ok", true);
  j.begin_array("a").value("", "x").begin_object().null("z").end_object().end_array();
  j.end_object();
  EXPECT_EQ(j.str(), R"({"n":18446744073709551615,"ok":true,"a":["x",{"z":null}]})");
}

}  // namespace
