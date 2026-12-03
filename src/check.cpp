#include "itchbook/check.hpp"

#include <algorithm>
#include <numeric>

#include "itchbook/frame_reader.hpp"
#include "itchbook/gzip_reader.hpp"
#include "itchbook/json.hpp"

namespace itchbook {

const char* to_string(Status s) noexcept {
  switch (s) {
    case Status::kMet:
      return "met";
    case Status::kNotMet:
      return "not met";
    case Status::kNotRun:
      return "not run";
  }
  return "not run";
}

Ranking rank_symbols(const std::vector<std::uint64_t>& book_messages) {
  std::vector<std::uint16_t> order;
  for (std::size_t l = 0; l < book_messages.size(); ++l) {
    if (book_messages[l] > 0) order.push_back(static_cast<std::uint16_t>(l));
  }
  std::stable_sort(order.begin(), order.end(), [&](std::uint16_t a, std::uint16_t b) {
    return book_messages[a] > book_messages[b];
  });
  Ranking r;
  r.n = order.size();
  std::vector<std::uint64_t> ranks;
  for (const std::uint64_t k : {1, 2, 3, 5, 10, 30, 100, 300, 1000, 3000}) {
    if (k <= r.n) ranks.push_back(k);
  }
  if (r.n > 0 && r.n < 3000 && std::find(ranks.begin(), ranks.end(), r.n) == ranks.end()) {
    ranks.push_back(r.n);
  }
  for (const std::uint64_t k : ranks)
    r.compared.push_back({k, order[k - 1], book_messages[order[k - 1]]});
  return r;
}

Status CheckResult::overall() const noexcept {
  const Status all[] = {c1, c2, c3, c5};
  if (std::all_of(std::begin(all), std::end(all), [](Status s) { return s == Status::kMet; })) {
    return Status::kMet;
  }
  if (std::any_of(std::begin(all), std::end(all), [](Status s) { return s == Status::kNotMet; })) {
    return Status::kNotMet;
  }
  return Status::kNotRun;
}

CheckResult run_check(const std::string& path) {
  CheckResult r;
  GzipReader gz(path);
  FrameReader<GzipReader> frames(gz);
  try {
    while (frames.next_block([&](std::uint64_t off, const std::uint8_t* p, std::size_t len) {
      r.completeness.on_frame(off, p, len);
    })) {
    }
    if (gz.members() == 0) throw GzipError("no gzip member in the input");
    r.c1 = Status::kMet;
    r.c2 = Status::kMet;
    r.c3 = r.completeness.c3_met() ? Status::kMet : Status::kNotMet;
    r.c5 = r.completeness.c5_met() ? Status::kMet : Status::kNotMet;
  } catch (const FrameError& e) {
    r.c1 = Status::kNotMet;  // C1 stops the run; C2 to C6 are then not run
    r.stop_reason = e.what();
  } catch (const GzipError& e) {
    r.c2 = Status::kNotMet;
    r.stop_reason = e.what();
  } catch (const TruncatedStream& e) {
    r.c2 = Status::kNotMet;
    r.stop_reason = e.what();
  }
  r.input_bytes = gz.compressed_bytes();
  r.stream_bytes = frames.stream_bytes();
  r.gzip_members = gz.members();
  return r;
}

namespace {

std::string trimmed(const Symbol& s) {
  std::string t(s.begin(), s.end());
  while (!t.empty() && t.back() == ' ') t.pop_back();
  return t;
}

std::string type_name(char t) { return std::string(1, t); }

}  // namespace

std::string check_report(const CheckResult& r, const std::string& path) {
  const Completeness& c = r.completeness;
  const bool done = r.completed();
  Json j;
  j.begin_object();
  j.value("file", path).value("input_bytes", r.input_bytes).value("stream_bytes", r.stream_bytes);
  j.value("gzip_members", r.gzip_members).value("messages", c.messages);
  j.value("completed", done);
  if (!done) j.value("stop_reason", r.stop_reason);
  j.value("completeness", to_string(r.overall()));

  j.begin_object("checks");
  j.begin_object("C1").value("status", to_string(r.c1)).end_object();
  j.begin_object("C2").value("status", to_string(r.c2)).end_object();
  j.begin_object("C3").value("status", to_string(r.c3));
  if (done) {
    j.value("first",
            std::string(1, c.first_type) + (c.first_event ? std::string(1, c.first_event) : ""));
    j.value("last",
            std::string(1, c.last_type) + (c.last_event ? std::string(1, c.last_event) : ""));
    j.value("system_events", c.events);
  }
  j.end_object();
  j.begin_object("C4");
  if (done) {
    j.value("end_frame_after_last_message", c.c4_end_frame());
    j.value("end_frames", c.end_frames).value("frames_after_first_end_frame", c.frames_after_end);
  } else {
    j.value("status", to_string(Status::kNotRun));
  }
  j.end_object();
  j.begin_object("C5").value("status", to_string(r.c5));
  if (done)
    j.value("violations", c.c5_violations).value("first_violation_offset", c.c5_first_offset);
  j.end_object();
  j.begin_object("C6");
  if (done) {
    j.value("timestamp_decreases", c.c6_decreases);
  } else {
    j.value("status", to_string(Status::kNotRun));
  }
  j.end_object();
  j.end_object();

  j.begin_object("messages_by_type");
  for (std::size_t t = 0; t < kMessageTypes.size(); ++t)
    j.value(type_name(kMessageTypes[t]), c.by_type[t]);
  j.end_object();

  j.begin_array("symbols");
  for (std::size_t l = 0; l < kLocates; ++l) {
    const auto& counts = c.by_locate[l];
    const std::uint64_t total = std::accumulate(counts.begin(), counts.end(), std::uint64_t{0});
    if (total == 0 && c.announced[l] == 0) continue;
    j.begin_object().value("locate", static_cast<std::uint64_t>(l));
    if (c.announced[l]) j.value("symbol", trimmed(c.symbols[l]));
    j.value("messages", total).value("book_messages", c.book_messages[l]);
    j.begin_object("by_type");
    for (std::size_t t = 0; t < kMessageTypes.size(); ++t) {
      if (counts[t] > 0) j.value(type_name(kMessageTypes[t]), std::uint64_t{counts[t]});
    }
    j.end_object().end_object();
  }
  j.end_array();

  if (!done) return j.end_object().str();  // no ranking from part of a file
  const Ranking ranking = rank_symbols(c.book_messages);
  j.begin_object("ranking").value("n", ranking.n).begin_array("compared");
  for (const auto& x : ranking.compared) {
    j.begin_object().value("rank", x.rank).value("locate", std::uint64_t{x.locate});
    if (c.announced[x.locate]) j.value("symbol", trimmed(c.symbols[x.locate]));
    j.value("book_messages", x.book_messages).end_object();
  }
  j.end_array().end_object();
  j.end_object();
  return j.str();
}

}  // namespace itchbook
