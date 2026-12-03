#include "itchbook/app.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>

#include "itchbook/check.hpp"
#include "itchbook/dump.hpp"
#include "itchbook/gzip_reader.hpp"

namespace itchbook {

namespace {

constexpr const char* kUsage =
    "usage: itchbook check FILE [--out PATH] [--market Q|B] [--levels map|sorted|array]\n"
    "       itchbook dump FILE --symbols S1,S2,... --out DIR [--depth N] [--market Q|B]\n"
    "                     [--levels map|sorted|array]\n"
    "       itchbook inflate FILE --out PATH\n";

struct Args {
  std::string command;
  std::string file;
  std::optional<std::string> out;
  std::optional<char> market;  // the file's market code in Operational Halt messages
  LevelKind levels = LevelKind::kSorted;
  std::vector<std::string> symbols;
  std::size_t depth = 5;
};

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> parts;
  std::size_t start = 0;
  for (std::size_t comma; (comma = s.find(',', start)) != std::string::npos; start = comma + 1) {
    parts.push_back(s.substr(start, comma - start));
  }
  parts.push_back(s.substr(start));
  return parts;
}

std::optional<Args> parse(const std::vector<std::string>& args) {
  if (args.size() < 2) return std::nullopt;
  Args a;
  a.command = args[0];
  a.file = args[1];
  for (std::size_t i = 2; i < args.size(); ++i) {
    const bool has_value = i + 1 < args.size();
    if (args[i] == "--out" && has_value) {
      a.out = args[++i];
    } else if (args[i] == "--market" && has_value && (args[i + 1] == "Q" || args[i + 1] == "B")) {
      a.market = args[++i][0];
    } else if (args[i] == "--levels" && has_value) {
      const std::string& v = args[++i];
      if (v == "map") {
        a.levels = LevelKind::kMap;
      } else if (v == "sorted") {
        a.levels = LevelKind::kSorted;
      } else if (v == "array") {
        a.levels = LevelKind::kArray;
      } else {
        return std::nullopt;
      }
    } else if (args[i] == "--symbols" && has_value) {
      a.symbols = split(args[++i]);
    } else if (args[i] == "--depth" && has_value) {
      const std::string& v = args[++i];
      if (v.empty() || v.size() > 2 || v.find_first_not_of("0123456789") != std::string::npos) {
        return std::nullopt;
      }
      a.depth = std::stoul(v);
      if (a.depth < 1 || a.depth > kMaxDepth) return std::nullopt;
    } else {
      return std::nullopt;
    }
  }
  if ((a.command == "inflate" || a.command == "dump") && !a.out) return std::nullopt;
  if (a.command == "dump" && a.symbols.empty()) return std::nullopt;
  if (a.command != "dump" && (!a.symbols.empty() || a.depth != 5)) return std::nullopt;
  if (a.command != "check" && a.command != "inflate" && a.command != "dump") return std::nullopt;
  return a;
}

struct FileCloser {
  void operator()(std::FILE* f) const noexcept { std::fclose(f); }
};
using File = std::unique_ptr<std::FILE, FileCloser>;

File open_out(const std::string& path) {
  File f(std::fopen(path.c_str(), "wb"));
  if (!f) throw std::runtime_error("cannot open " + path + ": " + std::strerror(errno));
  return f;
}

void write_all(std::FILE* f, const void* data, std::size_t size, const std::string& what) {
  if (std::fwrite(data, 1, size, f) != size) throw std::runtime_error("cannot write " + what);
}

// The market code of Operational Halt messages that concern this file: Q for Nasdaq, B for BX.
std::optional<char> market_of(const Args& a) {
  if (a.market) return a.market;
  const std::string name = std::filesystem::path(a.file).filename().string();
  if (name.find("BX_ITCH") != std::string::npos) return 'B';
  if (name.find("NASDAQ_ITCH") != std::string::npos) return 'Q';
  return std::nullopt;
}

int check(const Args& a, const AppContext& ctx) {
  CheckOptions options{ctx.handler, a.levels};
  options.handler.market = *market_of(a);  // run_app checked that there is one
  const CheckResult r = run_check(a.file, options);
  const std::string report = check_report(r, a.file) + "\n";
  if (a.out) {
    File f = open_out(*a.out);
    write_all(f.get(), report.data(), report.size(), *a.out);
    if (std::fclose(f.release()) != 0) throw std::runtime_error("cannot write " + *a.out);
  } else {
    write_all(stdout, report.data(), report.size(), "standard output");
  }
  if (!r.completed()) std::fprintf(stderr, "itchbook: %s\n", r.stop_reason.c_str());
  return r.completed() ? 0 : 1;
}

int dump(const Args& a, const AppContext& ctx, std::vector<std::string>& outputs) {
  DumpOptions options{CheckOptions{ctx.handler, a.levels}, a.symbols, a.depth, *a.out};
  options.check.handler.market = *market_of(a);
  for (const std::string& s : a.symbols) {
    outputs.push_back((std::filesystem::path(*a.out) / (s + ".csv")).string());
  }
  // The report goes to a file as well, so the run log can hash it.
  const std::string report_path = (std::filesystem::path(*a.out) / "dump.json").string();
  outputs.push_back(report_path);
  const DumpResult r = run_dump(a.file, options);
  const std::string report = dump_report(r, a.file) + "\n";
  File f = open_out(report_path);
  write_all(f.get(), report.data(), report.size(), report_path);
  if (std::fclose(f.release()) != 0) throw std::runtime_error("cannot write " + report_path);
  write_all(stdout, report.data(), report.size(), "standard output");
  if (!r.check.completed()) std::fprintf(stderr, "itchbook: %s\n", r.check.stop_reason.c_str());
  for (const DumpedSymbol& s : r.symbols) {
    if (s.locate == 0) std::fprintf(stderr, "itchbook: %s was never announced\n", s.symbol.c_str());
  }
  return r.completed() ? 0 : 1;
}

int inflate(const Args& a) {
  GzipReader gz(a.file);
  File f = open_out(*a.out);
  std::vector<std::uint8_t> buf(std::size_t{1} << 20);
  try {
    for (std::size_t n; (n = gz.read(buf.data(), buf.size())) > 0;) {
      write_all(f.get(), buf.data(), n, *a.out);
    }
  } catch (const GzipError& e) {
    std::fprintf(stderr, "itchbook: %s\n", e.what());
    return 1;
  }
  if (std::fclose(f.release()) != 0) throw std::runtime_error("cannot write " + *a.out);
  return 0;
}

}  // namespace

AppContext default_context() { return {kBuildInfo, kFinalFile, ITCHBOOK_RUN_LOG, HandlerConfig{}}; }

int run_app(const std::vector<std::string>& args, const AppContext& ctx) {
  const auto a = parse(args);
  if (!a) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  if (a->command != "inflate" && !market_of(*a)) {
    std::fputs("itchbook: cannot tell the market from the file name; give --market Q or B\n",
               stderr);
    return 2;
  }
  try {
    const bool final_file = enforce_guard(a->file, ctx.final_file, ctx.build);
    if (final_file && !a->out) {
      // The run log records the SHA-256 of every output, so the report must go to a file.
      std::fputs("itchbook: on the final file, check needs --out PATH\n", stderr);
      return 2;
    }
    std::optional<RunLog> log;
    if (final_file) {
      std::vector<std::string> command{"itchbook"};
      command.insert(command.end(), args.begin(), args.end());
      log.emplace(ctx.run_log, ctx.build, command);
    }
    int status = 3;
    std::vector<std::string> outputs;
    if (a->command != "dump" && a->out) outputs.push_back(*a->out);
    try {
      if (a->command == "check") {
        status = check(*a, ctx);
      } else if (a->command == "dump") {
        status = dump(*a, ctx, outputs);
      } else {
        status = inflate(*a);
      }
    } catch (...) {
      if (log) log->finish(status, outputs);
      throw;
    }
    if (log) log->finish(status, outputs);
    return status;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "itchbook: %s\n", e.what());
    return 3;
  }
}

}  // namespace itchbook
