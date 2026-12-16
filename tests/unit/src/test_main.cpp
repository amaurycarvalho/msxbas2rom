/***
 * @file test_main.cpp
 * @brief MSXBAS2ROM unit tests main entry and process-isolated runner
 */

// NOLINTBEGIN

#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest/doctest.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

#ifndef _WIN32
int isolationStatsFd = -1;
const std::size_t kMaxCapturedOutputBytes = 4 * 1024 * 1024;
#endif

class IsolationStatsListener : public doctest::IReporter {
 public:
  explicit IsolationStatsListener(const doctest::ContextOptions&) {}

  void report_query(const doctest::QueryData&) override {}
  void test_run_start() override {}
  void test_run_end(const doctest::TestRunStats& stats) override {
#ifndef _WIN32
    if (isolationStatsFd < 0) return;
    char buffer[160];
    int length = std::snprintf(
        buffer, sizeof(buffer), "STATS %d %d %u\n", stats.numAsserts,
        stats.numAssertsFailed, stats.numTestCasesFailed);
    if (length > 0) {
      std::size_t remaining = static_cast<std::size_t>(length);
      const char* cursor = buffer;
      while (remaining > 0) {
        ssize_t written = write(isolationStatsFd, cursor, remaining);
        if (written > 0) {
          cursor += written;
          remaining -= static_cast<std::size_t>(written);
        } else if (written < 0 && errno == EINTR) {
          continue;
        } else {
          break;
        }
      }
    }
#else
    (void)stats;
#endif
  }
  void test_case_start(const doctest::TestCaseData&) override {}
  void test_case_reenter(const doctest::TestCaseData&) override {}
  void test_case_end(const doctest::CurrentTestCaseStats&) override {}
  void test_case_exception(const doctest::TestCaseException&) override {}
  void subcase_start(const doctest::SubcaseSignature&) override {}
  void subcase_end() override {}
  void log_assert(const doctest::AssertData&) override {}
  void log_message(const doctest::MessageData&) override {}
  void test_case_skipped(const doctest::TestCaseData&) override {}
};

void ensureIsolationStatsListenerRegistered() {
  static bool registered = false;
  if (!registered) {
    doctest::registerReporter<IsolationStatsListener>("isolated-stats", 0,
                                                      false);
    registered = true;
  }
}

std::vector<std::string> buildDoctestArgs(int argc, char** argv,
                                          bool& inProcessRequested) {
  std::vector<std::string> args;
  inProcessRequested = false;
  for (int i = 0; i < argc; i++) {
    std::string arg = argv[i] ? argv[i] : "";
    if (i > 0 && arg == "--in-process") {
      inProcessRequested = true;
      continue;
    }
    args.push_back(arg);
  }
  if (args.empty()) args.push_back("test_unit");
  return args;
}

std::vector<const char*> toCArgv(const std::vector<std::string>& args) {
  std::vector<const char*> result;
  result.reserve(args.size());
  for (std::size_t i = 0; i < args.size(); i++) {
    result.push_back(args[i].c_str());
  }
  return result;
}

int runDoctestInProcess(const std::vector<std::string>& args) {
#ifndef _WIN32
  setenv("MSX_UNIT_IN_PROCESS", "1", 1);
#endif
  std::vector<const char*> cArgs = toCArgv(args);
  doctest::Context context(static_cast<int>(cArgs.size()), cArgs.data());
  return context.run();
}

bool flagOption(int argc, const char* const* argv, const char* longName,
                const char* shortName) {
  std::string longPattern = std::string("dt-") + longName;
  std::string shortPattern = std::string("dt-") + shortName;
  if (doctest::detail::parseFlag(argc, argv, longPattern.c_str())) return true;
  if (shortName && shortName[0] &&
      doctest::detail::parseFlag(argc, argv, shortPattern.c_str())) {
    return true;
  }
  return false;
}

bool boolOption(int argc, const char* const* argv, const char* longName,
                const char* shortName) {
  if (flagOption(argc, argv, longName, shortName)) return true;
  int value = 0;
  std::string longPattern = std::string("dt-") + longName + "=";
  if (doctest::detail::parseIntOption(argc, argv, longPattern.c_str(),
                              doctest::detail::option_bool, value)) {
    return value != 0;
  }
  if (shortName && shortName[0]) {
    std::string shortPattern = std::string("dt-") + shortName + "=";
    if (doctest::detail::parseIntOption(argc, argv, shortPattern.c_str(),
                                doctest::detail::option_bool, value)) {
      return value != 0;
    }
  }
  return false;
}

int intOption(int argc, const char* const* argv, const char* longName,
              const char* shortName, int defaultValue) {
  int value = defaultValue;
  std::string longPattern = std::string("dt-") + longName + "=";
  if (doctest::detail::parseIntOption(argc, argv, longPattern.c_str(),
                              doctest::detail::option_int, value)) {
    return value;
  }
  value = defaultValue;
  if (shortName && shortName[0]) {
    std::string shortPattern = std::string("dt-") + shortName + "=";
    if (doctest::detail::parseIntOption(argc, argv, shortPattern.c_str(),
                                doctest::detail::option_int, value)) {
      return value;
    }
  }
  return defaultValue;
}

std::string stringOption(int argc, const char* const* argv,
                         const char* longName, const char* shortName,
                         const char* defaultValue) {
  doctest::String value;
  std::string longPattern = std::string("dt-") + longName + "=";
  if (doctest::detail::parseOption(argc, argv, longPattern.c_str(), &value,
                           defaultValue)) {
    return value.c_str();
  }
  if (shortName && shortName[0]) {
    std::string shortPattern = std::string("dt-") + shortName + "=";
    if (doctest::detail::parseOption(argc, argv, shortPattern.c_str(), &value,
                             defaultValue)) {
      return value.c_str();
    }
  }
  return defaultValue ? std::string(defaultValue) : std::string();
}

bool queryModeRequested(int argc, const char* const* argv) {
  if (boolOption(argc, argv, "help", "h") ||
      flagOption(argc, argv, "?", "") ||
      boolOption(argc, argv, "version", "v") ||
      boolOption(argc, argv, "count", "c") ||
      boolOption(argc, argv, "list-test-cases", "ltc") ||
      boolOption(argc, argv, "list-test-suites", "lts") ||
      boolOption(argc, argv, "list-reporters", "lr") ||
      boolOption(argc, argv, "no-run", "nr")) {
    return true;
  }
  return false;
}

bool anyOfFilters(const char* value,
                  const std::vector<doctest::String>& filters,
                  bool matchEmpty, bool caseSensitive) {
  return doctest::detail::matchesAny(value, filters, matchEmpty, caseSensitive);
}

void parseFilterList(int argc, const char* const* argv, const char* longName,
                     const char* shortName,
                     std::vector<doctest::String>& filters) {
  std::string longPattern = std::string("dt-") + longName + "=";
  doctest::detail::parseCommaSepArgs(argc, argv, longPattern.c_str(), filters);
  if (shortName && shortName[0]) {
    std::string shortPattern = std::string("dt-") + shortName + "=";
    doctest::detail::parseCommaSepArgs(argc, argv, shortPattern.c_str(), filters);
  }
}

bool fileOrder(const doctest::detail::TestCase* lhs,
               const doctest::detail::TestCase* rhs) {
  int result = std::strcmp(lhs->m_file.c_str(), rhs->m_file.c_str());
  if (result != 0) return result < 0;
  if (lhs->m_line != rhs->m_line) return lhs->m_line < rhs->m_line;
  return lhs->m_template_id < rhs->m_template_id;
}

bool suiteOrder(const doctest::detail::TestCase* lhs,
                const doctest::detail::TestCase* rhs) {
  int result = std::strcmp(lhs->m_test_suite, rhs->m_test_suite);
  if (result != 0) return result < 0;
  return fileOrder(lhs, rhs);
}

bool nameOrder(const doctest::detail::TestCase* lhs,
               const doctest::detail::TestCase* rhs) {
  int result = std::strcmp(lhs->m_name, rhs->m_name);
  if (result != 0) return result < 0;
  return suiteOrder(lhs, rhs);
}

struct SelectedCase {
  const doctest::detail::TestCase* testCase;
  unsigned filteredIndex;
};

struct Selection {
  std::vector<SelectedCase> cases;
  unsigned totalRegistered;
  unsigned matched;
};

Selection selectCases(int argc, const char* const* argv) {
  std::vector<const doctest::detail::TestCase*> tests;
  const auto& registered = doctest::detail::getRegisteredTests();
  tests.reserve(registered.size());
  for (const auto& testCase : registered) {
    tests.push_back(&testCase);
  }

  std::string orderBy = stringOption(argc, argv, "order-by", "ob", "file");
  std::string normalized = orderBy;
  for (std::size_t i = 0; i < normalized.size(); i++) {
    normalized[i] = static_cast<char>(
        std::tolower(static_cast<unsigned char>(normalized[i])));
  }
  if (normalized == "suite") {
    std::sort(tests.begin(), tests.end(), suiteOrder);
  } else if (normalized == "name") {
    std::sort(tests.begin(), tests.end(), nameOrder);
  } else if (normalized == "rand") {
    unsigned seed = static_cast<unsigned>(
        intOption(argc, argv, "rand-seed", "rs", 0));
    std::srand(seed);
    for (std::size_t i = tests.size(); i > 1; --i) {
      std::size_t idxToSwap = static_cast<std::size_t>(std::rand()) % i;
      std::swap(tests[i - 1], tests[idxToSwap]);
    }
  } else if (normalized == "none") {
  } else {
    std::sort(tests.begin(), tests.end(), fileOrder);
  }

  std::vector<doctest::String> sourceFileFilters;
  std::vector<doctest::String> sourceFileExcludeFilters;
  std::vector<doctest::String> suiteFilters;
  std::vector<doctest::String> suiteExcludeFilters;
  std::vector<doctest::String> testCaseFilters;
  std::vector<doctest::String> testCaseExcludeFilters;
  parseFilterList(argc, argv, "source-file", "sf", sourceFileFilters);
  parseFilterList(argc, argv, "source-file-exclude", "sfe",
                  sourceFileExcludeFilters);
  parseFilterList(argc, argv, "test-suite", "ts", suiteFilters);
  parseFilterList(argc, argv, "test-suite-exclude", "tse",
                  suiteExcludeFilters);
  parseFilterList(argc, argv, "test-case", "tc", testCaseFilters);
  parseFilterList(argc, argv, "test-case-exclude", "tce",
                  testCaseExcludeFilters);

  bool caseSensitive = boolOption(argc, argv, "case-sensitive", "");
  bool noSkip = boolOption(argc, argv, "no-skip", "");
  unsigned first = static_cast<unsigned>(intOption(argc, argv, "first", "f", 0));
  int lastValue = intOption(argc, argv, "last", "l", 0);
  unsigned last = lastValue > 0 ? static_cast<unsigned>(lastValue)
                                : std::numeric_limits<unsigned>::max();

  Selection selection;
  selection.totalRegistered = static_cast<unsigned>(tests.size());
  unsigned matched = 0;
  for (const auto* testCase : tests) {
    bool skip = testCase->m_skip && !noSkip;
    if (!anyOfFilters(testCase->m_file.c_str(), sourceFileFilters, true,
                      caseSensitive)) {
      skip = true;
    }
    if (anyOfFilters(testCase->m_file.c_str(), sourceFileExcludeFilters, false,
                     caseSensitive)) {
      skip = true;
    }
    if (!anyOfFilters(testCase->m_test_suite, suiteFilters, true,
                      caseSensitive)) {
      skip = true;
    }
    if (anyOfFilters(testCase->m_test_suite, suiteExcludeFilters, false,
                     caseSensitive)) {
      skip = true;
    }
    if (!anyOfFilters(testCase->m_name, testCaseFilters, true,
                      caseSensitive)) {
      skip = true;
    }
    if (anyOfFilters(testCase->m_name, testCaseExcludeFilters, false,
                     caseSensitive)) {
      skip = true;
    }
    if (!skip) matched++;
    if ((last < matched && first <= last) || (first > matched)) {
      skip = true;
    }
    if (!skip) {
      SelectedCase selected;
      selected.testCase = testCase;
      selected.filteredIndex = matched;
      selection.cases.push_back(selected);
    }
  }
  selection.matched = matched;
  return selection;
}

struct ChildResult {
  bool exited;
  int exitCode;
  bool signaled;
  int signalNumber;
  std::string output;
  bool statsReceived;
  int assertions;
  int failedAssertions;
  unsigned failedCases;
  std::string error;

  ChildResult()
      : exited(false),
        exitCode(-1),
        signaled(false),
        signalNumber(0),
        statsReceived(false),
        assertions(0),
        failedAssertions(0),
        failedCases(0) {}
};

#ifndef _WIN32
ChildResult runIsolatedChild(const std::vector<std::string>& baseArgs,
                             unsigned filteredIndex) {
  ChildResult result;
  int outputPipe[2] = {-1, -1};
  int statusPipe[2] = {-1, -1};
  if (pipe(outputPipe) != 0 || pipe(statusPipe) != 0) {
    result.error = std::string("Cannot create child pipes: ") +
                   std::strerror(errno);
    if (outputPipe[0] >= 0) close(outputPipe[0]);
    if (outputPipe[1] >= 0) close(outputPipe[1]);
    if (statusPipe[0] >= 0) close(statusPipe[0]);
    if (statusPipe[1] >= 0) close(statusPipe[1]);
    return result;
  }
  fcntl(statusPipe[0], F_SETFD, FD_CLOEXEC);
  fcntl(statusPipe[1], F_SETFD, FD_CLOEXEC);

  std::vector<std::string> childArgs = baseArgs;
  childArgs.push_back("--first=" + std::to_string(filteredIndex));
  childArgs.push_back("--last=" + std::to_string(filteredIndex));

  std::fflush(nullptr);
  pid_t pid = fork();
  if (pid < 0) {
    result.error = std::string("Cannot fork test child: ") +
                   std::strerror(errno);
    close(outputPipe[0]);
    close(outputPipe[1]);
    close(statusPipe[0]);
    close(statusPipe[1]);
    return result;
  }

  if (pid == 0) {
    close(outputPipe[0]);
    close(statusPipe[0]);
    dup2(outputPipe[1], STDOUT_FILENO);
    dup2(outputPipe[1], STDERR_FILENO);
    if (outputPipe[1] > STDERR_FILENO) close(outputPipe[1]);
    isolationStatsFd = statusPipe[1];
    setenv("MSX_UNIT_ISOLATED", "1", 1);
    std::string runnerPid = std::to_string(static_cast<long long>(getppid()));
    setenv("MSX_UNIT_RUNNER_PID", runnerPid.c_str(), 1);
    unsetenv("MSX_UNIT_IN_PROCESS");

    std::vector<const char*> cArgs = toCArgv(childArgs);
    int code = doctest::Context(static_cast<int>(cArgs.size()), cArgs.data())
                   .run();
    isolationStatsFd = -1;
    std::exit(code);
  }

  close(outputPipe[1]);
  close(statusPipe[1]);
  fcntl(outputPipe[0], F_SETFL, O_NONBLOCK);

  bool reaped = false;
  bool eof = false;
  int status = 0;
  bool outputTruncated = false;
  for (;;) {
    char buffer[4096];
    for (;;) {
      ssize_t bytesRead = read(outputPipe[0], buffer, sizeof(buffer));
      if (bytesRead > 0) {
        std::size_t available = static_cast<std::size_t>(bytesRead);
        if (result.output.size() < kMaxCapturedOutputBytes) {
          std::size_t remaining =
              kMaxCapturedOutputBytes - result.output.size();
          result.output.append(buffer, std::min(available, remaining));
          if (available > remaining) outputTruncated = true;
        } else {
          outputTruncated = true;
        }
        continue;
      }
      if (bytesRead == 0) {
        eof = true;
        break;
      }
      if (errno == EINTR) continue;
      if (errno == EAGAIN || errno == EWOULDBLOCK) break;
      break;
    }

    if (!reaped) {
      pid_t waited = waitpid(pid, &status, WNOHANG);
      if (waited == pid) {
        reaped = true;
      } else if (waited < 0 && errno != EINTR) {
        result.error = std::string("Cannot wait for test child: ") +
                       std::strerror(errno);
        reaped = true;
      }
    }

    if (reaped) {
      for (;;) {
        ssize_t bytesRead = read(outputPipe[0], buffer, sizeof(buffer));
        if (bytesRead > 0) {
          std::size_t available = static_cast<std::size_t>(bytesRead);
          if (result.output.size() < kMaxCapturedOutputBytes) {
            std::size_t remaining =
                kMaxCapturedOutputBytes - result.output.size();
            result.output.append(buffer, std::min(available, remaining));
            if (available > remaining) outputTruncated = true;
          } else {
            outputTruncated = true;
          }
          continue;
        }
        if (bytesRead < 0 && errno == EINTR) continue;
        break;
      }
      break;
    }

    struct pollfd pollDescriptor;
    pollDescriptor.fd = outputPipe[0];
    pollDescriptor.events = POLLIN;
    pollDescriptor.revents = 0;
    int pollResult = poll(&pollDescriptor, 1, 10);
    if (pollResult < 0 && errno == EINTR) continue;
    (void)eof;
  }

  if (!reaped) {
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
  }
  if (outputTruncated) {
    result.output += "\n[output truncated]\n";
  }
  close(outputPipe[0]);

  if (WIFEXITED(status)) {
    result.exited = true;
    result.exitCode = WEXITSTATUS(status);
  } else if (WIFSIGNALED(status)) {
    result.signaled = true;
    result.signalNumber = WTERMSIG(status);
  }

  std::string statsText;
  for (;;) {
    char buffer[256];
    ssize_t bytesRead = read(statusPipe[0], buffer, sizeof(buffer));
    if (bytesRead > 0) {
      statsText.append(buffer, static_cast<std::size_t>(bytesRead));
      continue;
    }
    if (bytesRead < 0 && errno == EINTR) continue;
    break;
  }
  close(statusPipe[0]);

  int assertions = 0;
  int failedAssertions = 0;
  unsigned failedCases = 0;
  if (std::sscanf(statsText.c_str(), "STATS %d %d %u", &assertions,
                  &failedAssertions, &failedCases) == 3) {
    result.statsReceived = true;
    result.assertions = assertions;
    result.failedAssertions = failedAssertions;
    result.failedCases = failedCases;
  }
  return result;
}

void printCaseIdentity(const doctest::detail::TestCase* testCase) {
  std::cout << "TEST CASE: " << testCase->m_test_suite << " / "
            << testCase->m_name << " (" << testCase->m_file.c_str() << ":"
            << testCase->m_line << ")\n";
}

int runIsolated(const std::vector<std::string>& baseArgs) {
  std::vector<const char*> cArgs = toCArgv(baseArgs);
  int argc = static_cast<int>(cArgs.size());
  const char* const* argv = cArgs.data();
  Selection selection = selectCases(argc, argv);

  bool quiet = boolOption(argc, argv, "quiet", "q");
  bool minimal = boolOption(argc, argv, "minimal", "m");
  bool verboseSuccess = boolOption(argc, argv, "success", "s") ||
                        boolOption(argc, argv, "duration", "d");

  unsigned passed = 0;
  unsigned failed = 0;
  unsigned crashCount = 0;
  int assertionTotal = 0;
  int assertionFailed = 0;

  for (std::size_t i = 0; i < selection.cases.size(); i++) {
    const SelectedCase& selected = selection.cases[i];
    ChildResult result =
        runIsolatedChild(baseArgs, selected.filteredIndex);
    if (!result.error.empty()) {
      if (!quiet) {
        std::cout << "ERROR: " << result.error << "\n";
      }
      failed++;
      continue;
    }

    bool caseFailed = result.signaled ||
                      (result.exited && result.exitCode != 0) ||
                      (result.statsReceived &&
                       (result.failedCases > 0 ||
                        result.failedAssertions > 0));
    assertionTotal += result.assertions;
    assertionFailed += result.failedAssertions;
    if (result.signaled) crashCount++;

    if (caseFailed) {
      failed++;
      if (!quiet) {
        std::cout << "===============================================================================\n";
        printCaseIdentity(selected.testCase);
        if (result.signaled) {
          std::cout << "FATAL ERROR: test case terminated by signal "
                    << result.signalNumber << "\n";
        } else if (!result.statsReceived && result.exited) {
          std::cout << "FATAL ERROR: test case exited with status "
                    << result.exitCode << "\n";
        }
        if (!result.output.empty()) {
          std::cout << result.output;
          if (result.output[result.output.size() - 1] != '\n') {
            std::cout << '\n';
          }
        }
      }
    } else {
      passed++;
      if (!quiet && !minimal && verboseSuccess && !result.output.empty()) {
        std::cout << result.output;
        if (result.output[result.output.size() - 1] != '\n') {
          std::cout << '\n';
        }
      }
    }
    std::cout.flush();
  }

  if (!quiet) {
    if (!minimal || failed > 0) {
      std::cout << "===============================================================================\n";
    }
    std::cout << "[doctest] isolated mode\n";
    unsigned skipped =
        selection.totalRegistered > selection.matched
            ? selection.totalRegistered - selection.matched
            : 0;
    unsigned reportedPassed =
        selection.matched > failed ? selection.matched - failed : 0;
    std::cout << "[doctest] test cases: " << selection.matched << " | "
              << reportedPassed << " passed | " << failed << " failed | "
              << skipped << " skipped\n";
    int reportedAssertFailed =
        assertionFailed > assertionTotal ? assertionTotal : assertionFailed;
    std::cout << "[doctest] assertions: " << assertionTotal << " | "
              << (assertionTotal - reportedAssertFailed)
              << " passed | " << reportedAssertFailed << " failed |\n";
    std::cout << "[doctest] Status: "
              << ((failed > 0 || crashCount > 0) ? "FAILURE!" : "SUCCESS!")
              << "\n";
  }

  return (failed > 0 || crashCount > 0) ? EXIT_FAILURE : EXIT_SUCCESS;
}
#endif

}  // namespace

int main(int argc, char** argv) {
  ensureIsolationStatsListenerRegistered();
  bool inProcessRequested = false;
  std::vector<std::string> args =
      buildDoctestArgs(argc, argv, inProcessRequested);
  std::vector<const char*> cArgs = toCArgv(args);
  int runArgc = static_cast<int>(cArgs.size());
  const char* const* runArgv = cArgs.data();

  bool helpRequested = boolOption(runArgc, runArgv, "help", "h") ||
                       flagOption(runArgc, runArgv, "?", "");

  if (queryModeRequested(runArgc, runArgv)) {
    int result = runDoctestInProcess(args);
    if (helpRequested) {
      std::cout
          << "\nMSXBAS2ROM unit-test runner options:\n"
          << "  --in-process  Run all test cases in one process "
             "(default on non-POSIX; used by mutation testing).\n";
    }
    return result;
  }

#ifdef _WIN32
  (void)inProcessRequested;
  return runDoctestInProcess(args);
#else
  if (inProcessRequested) {
    return runDoctestInProcess(args);
  }
  return runIsolated(args);
#endif
}

// NOLINTEND
