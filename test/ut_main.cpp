#include <boost/ut.hpp>

#include <cstdio>
#include <cstdlib>
#include <exception>

// Shared main for every test executable (see test/TESTING.md).
// Tagged tests only run when a tag filter matches, so run everything by
// default; a command-line pattern (`./tests fn:myproject::lerp`,
// `./tests '!slow'`) replaces that default.
int main(int argc, const char **argv)
{
  try {
    using namespace boost::ut;
    cfg<override> = { .tag = { "*" } };
    return static_cast<int>(cfg<override>.run({ .report_errors = true, .argc = argc, .argv = argv }));
  } catch (const std::exception &error) {
    // fputs, not std::print: reporting must not throw again
    static_cast<void>(std::fputs(error.what(), stderr));
    static_cast<void>(std::fputs("\n", stderr));
  } catch (...) {
    static_cast<void>(std::fputs("unknown exception\n", stderr));
  }
  return EXIT_FAILURE;
}
