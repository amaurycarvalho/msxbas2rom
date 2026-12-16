/***
 * @file test_isolation.cpp
 * @brief Unit runner process-isolation regression tests
 */

// NOLINTBEGIN

#include <cstdlib>
#include <memory>

#include "doctest/doctest.h"

#ifndef _WIN32
#include <csignal>
#include <sys/types.h>
#include <unistd.h>

namespace {

int processStateMarker = 0;
void* retainedHeap = nullptr;

bool isolationExpected() {
  return std::getenv("MSX_UNIT_IN_PROCESS") == nullptr;
}

void requireIsolatedChild() {
  REQUIRE(isolationExpected());
  REQUIRE(std::getenv("MSX_UNIT_ISOLATED") != nullptr);
  const char* runnerPidText = std::getenv("MSX_UNIT_RUNNER_PID");
  REQUIRE(runnerPidText != nullptr);
  long long runnerPid = std::strtoll(runnerPidText, nullptr, 10);
  CHECK(runnerPid > 0);
  CHECK(getpid() != static_cast<pid_t>(runnerPid));
  CHECK(getppid() == static_cast<pid_t>(runnerPid));
}

}  // namespace

TEST_SUITE("IsolationRunner") {
  TEST_CASE("Paired case retains process-local state and heap") {
    if (!isolationExpected()) return;
    requireIsolatedChild();
    CHECK(processStateMarker == 0);
    CHECK(retainedHeap == nullptr);

    processStateMarker = 42;
    retainedHeap = new char[1024 * 1024];

    CHECK(processStateMarker == 42);
    CHECK(retainedHeap != nullptr);
  }

  TEST_CASE("Paired case starts with fresh process-local state") {
    if (!isolationExpected()) return;
    requireIsolatedChild();
    CHECK(processStateMarker == 0);
    CHECK(retainedHeap == nullptr);
  }

  TEST_CASE("Isolation failure probe") {
    if (std::getenv("MSX_UNIT_FAIL_PROBE") != nullptr) {
      CHECK(false);
      return;
    }
    CHECK(true);
  }

  TEST_CASE("Isolation crash probe") {
    if (std::getenv("MSX_UNIT_CRASH_PROBE") != nullptr) {
      std::raise(SIGSEGV);
      return;
    }
    CHECK(true);
  }
}

#endif

// NOLINTEND
