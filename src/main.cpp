#include <string>
#include <vector>

#include "itchbook/app.hpp"

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  return itchbook::run_app(args, itchbook::default_context());
}
