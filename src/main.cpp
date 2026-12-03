#include <cstdio>

int main(int /*argc*/, char** /*argv*/) {
  std::fputs("usage: itchbook <command> FILE\n", stderr);
  return 2;
}
