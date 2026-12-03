#include "itchbook/app.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>

#include "itchbook/check.hpp"
#include "itchbook/gzip_reader.hpp"

namespace itchbook {

namespace {

constexpr const char* kUsage =
    "usage: itchbook check FILE [--out PATH]\n"
    "       itchbook inflate FILE --out PATH\n";

struct Args {
  std::string command;
  std::string file;
  std::optional<std::string> out;
};

std::optional<Args> parse(const std::vector<std::string>& args) {
  if (args.size() < 2) return std::nullopt;
  Args a{args[0], args[1], std::nullopt};
  for (std::size_t i = 2; i < args.size(); ++i) {
    if (args[i] == "--out" && i + 1 < args.size()) {
      a.out = args[++i];
    } else {
      return std::nullopt;
    }
  }
  if (a.command == "inflate" && !a.out) return std::nullopt;
  if (a.command != "check" && a.command != "inflate") return std::nullopt;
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

int check(const Args& a) {
  const CheckResult r = run_check(a.file);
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

AppContext default_context() { return {kBuildInfo, kFinalFile, ITCHBOOK_RUN_LOG}; }

int run_app(const std::vector<std::string>& args, const AppContext& ctx) {
  const auto a = parse(args);
  if (!a) {
    std::fputs(kUsage, stderr);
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
    try {
      status = a->command == "check" ? check(*a) : inflate(*a);
    } catch (...) {
      if (log)
        log->finish(status,
                    a->out ? std::vector<std::string>{*a->out} : std::vector<std::string>{});
      throw;
    }
    if (log)
      log->finish(status, a->out ? std::vector<std::string>{*a->out} : std::vector<std::string>{});
    return status;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "itchbook: %s\n", e.what());
    return 3;
  }
}

}  // namespace itchbook
