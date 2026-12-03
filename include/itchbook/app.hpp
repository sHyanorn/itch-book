#pragma once

#include <string>
#include <vector>

#include "itchbook/bench.hpp"
#include "itchbook/build_info.hpp"
#include "itchbook/guard.hpp"
#include "itchbook/handler.hpp"

namespace itchbook {

// What a run depends on besides its arguments; tests replace the defaults.
struct AppContext {
  BuildInfo build;
  FileFingerprint final_file;
  std::string run_log;  // bench-results/final/runs.jsonl of the source tree
  HandlerConfig handler{};
  BenchSettings bench{};
};

AppContext default_context();

// Runs one command line (args[0] is the command). Exit status: 0 the run read its whole input,
// 1 the input broke a check that stops the run (C1, C2), 2 usage error, 3 refused or failed.
int run_app(const std::vector<std::string>& args, const AppContext& ctx);

}  // namespace itchbook
