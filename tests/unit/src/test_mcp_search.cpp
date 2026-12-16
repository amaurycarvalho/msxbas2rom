/***
 * @file test_mcp_search.cpp
 * @brief Safe regex and workspace search tests
 */

// NOLINTBEGIN

#include <memory>
#include <regex>
#include <string>

#include "cancellation_token.h"
#include "doctest/doctest.h"
#include "in_memory_workspace_file_system.h"
#include "safe_regex.h"
#include "source_search_service.h"
#include "workspace_path_resolver.h"

namespace {

class CountingCancellationToken : public CancellationToken {
 private:
  mutable int checks;
  int cancelAfter;

 public:
  explicit CountingCancellationToken(int after)
      : checks(0), cancelAfter(after) {}
  bool isCancelled() const override {
    checks++;
    return checks >= cancelAfter;
  }
};

struct SearchFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<SourceSearchService> service;

  SearchFixture() {
    fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    resolver->initialize("/ws", error);
    service = std::make_shared<SourceSearchService>(fs, resolver);
  }
};

}  // namespace

TEST_SUITE("Safe regex") {
  TEST_CASE("Restricted regex validation accepts safe patterns") {
    std::string code, message;
    CHECK(SafeRegex::validate("PRINT", code, message) == true);
    CHECK(SafeRegex::validate("^\\d+ [A-Z]+$", code, message) == true);
    CHECK(SafeRegex::validate("\\*literal\\*", code, message) == true);
    CHECK(SafeRegex::validate("(?:foo|bar)+", code, message) == true);
    CHECK(SafeRegex::validate("[+*?]", code, message) == true);

    std::regex compiled;
    CHECK(SafeRegex::compile("print", true, compiled, code, message) == true);
    CHECK(std::regex_search(std::string("10 PRINT X"), compiled) == true);
  }

  TEST_CASE("Unsafe regex constructs and oversized patterns are rejected") {
    std::string code, message;
    const char* unsafe[] = {"(a)\\1", "(?=a)", "(?!a)", "(?<=a)", "(?<!a)",
                            "(?<name>a)", "(a+)+", "(a*)*", "a**",
                            "a{2}{3}", "a*?"};
    for (std::size_t i = 0; i < sizeof(unsafe) / sizeof(unsafe[0]); i++) {
      CHECK(SafeRegex::validate(unsafe[i], code, message) == false);
      CHECK(code == "unsupported_regex");
    }

    std::string oversized(257, 'a');
    CHECK(SafeRegex::validate(oversized, code, message) == false);
    CHECK(code == "unsupported_regex");

    std::string manyGroups;
    for (int i = 0; i < 65; i++) manyGroups += "(a)";
    CHECK(SafeRegex::validate(manyGroups, code, message) == false);

    std::string manyQuantifiers;
    for (int i = 0; i < 65; i++) manyQuantifiers += "a*";
    CHECK(SafeRegex::validate(manyQuantifiers, code, message) == false);
  }

  TEST_CASE("Invalid regex syntax is reported separately") {
    std::regex compiled;
    std::string code, message;
    CHECK(SafeRegex::compile("(", false, compiled, code, message) == false);
    CHECK(code == "invalid_regex");
  }
}

TEST_SUITE("Workspace search") {
  TEST_CASE("Results are deterministic and skip binary and generated files") {
    SearchFixture fixture;
    fixture.fs->addTextFile("/ws/sub/b.txt", "PRINT B\nprint b\n");
    fixture.fs->addTextFile("/ws/a.txt", "10 PRINT A\n");
    fixture.fs->addTextFile("/ws/c.bin", "PRINT");
    fixture.fs->addTextFile("/ws/d.rom", "PRINT");

    SourceSearchResult result;
    WorkspaceError error;
    REQUIRE(fixture.service->search(".", "print", true, "", 100, nullptr,
                                    result, error) == true);
    REQUIRE(result.matches.size() == 3);
    CHECK(result.matches[0].path == "a.txt");
    CHECK(result.matches[0].line == 1);
    CHECK(result.matches[0].column == 4);
    CHECK(result.matches[0].match == "PRINT");
    CHECK(result.matches[1].path == "sub/b.txt");
    CHECK(result.matches[1].line == 1);
    CHECK(result.matches[2].line == 2);
    CHECK(result.scannedFiles == 2);
  }

  TEST_CASE("Pagination continues from cursors and rejects invalid cursors") {
    SearchFixture fixture;
    fixture.fs->addTextFile("/ws/prog.bas",
                            "PRINT 1\nPRINT 2\nPRINT 3\n");

    SourceSearchResult result;
    WorkspaceError error;
    REQUIRE(fixture.service->search("prog.bas", "PRINT", false, "", 2,
                                    nullptr, result, error) == true);
    REQUIRE(result.matches.size() == 2);
    CHECK(result.matches[0].line == 1);
    CHECK(result.matches[1].line == 2);
    REQUIRE(result.nextCursor.empty() == false);

    SourceSearchResult second;
    REQUIRE(fixture.service->search("prog.bas", "PRINT", false,
                                    result.nextCursor, 2, nullptr, second,
                                    error) == true);
    REQUIRE(second.matches.size() == 1);
    CHECK(second.matches[0].line == 3);
    CHECK(second.nextCursor.empty());

    CHECK(fixture.service->search("prog.bas", "PRINT", false, "bad-cursor",
                                  2, nullptr, second, error) == false);
    CHECK(error.code == "invalid_cursor");
    CHECK(fixture.service->search("prog.bas", "PRINT", true,
                                  result.nextCursor, 2, nullptr, second,
                                  error) == false);
    CHECK(error.code == "invalid_cursor");
  }

  TEST_CASE("Zero-length and non-overlapping matches are deterministic") {
    SearchFixture fixture;
    fixture.fs->addTextFile("/ws/prog.txt", "aaaa\n");
    fixture.fs->addTextFile("/ws/zero.txt", "b");

    SourceSearchResult result;
    WorkspaceError error;
    REQUIRE(fixture.service->search("prog.txt", "aa", false, "", 100,
                                    nullptr, result, error) == true);
    REQUIRE(result.matches.size() == 2);
    CHECK(result.matches[0].column == 1);
    CHECK(result.matches[1].column == 3);

    SourceSearchResult anchors;
    REQUIRE(fixture.service->search("zero.txt", "x?", false, "", 100,
                                    nullptr, anchors, error) == true);
    REQUIRE(anchors.matches.size() == 2);
    CHECK(anchors.matches[0].column == 1);
    CHECK(anchors.matches[0].length == 0);
    CHECK(anchors.matches[1].column == 2);
  }

  TEST_CASE("Unsafe patterns fail before scanning and scan limits bound work") {
    SearchFixture fixture;
    fixture.fs->addTextFile("/ws/prog.txt", "first line\nsecond line\n");

    SourceSearchResult result;
    WorkspaceError error;
    CHECK(fixture.service->search("prog.txt", "(a)\\1", false, "", 100,
                                  nullptr, result, error) == false);
    CHECK(error.code == "unsupported_regex");
    CHECK(result.scannedLines == 0);
    CHECK(result.scannedFiles == 0);

    fixture.service->setScanLimits(1, 1024);
    CHECK(fixture.service->search("prog.txt", "line", false, "", 100,
                                  nullptr, result, error) == false);
    CHECK(error.code == "search_limit_exceeded");
  }

  TEST_CASE("Search checks cancellation between lines") {
    SearchFixture fixture;
    fixture.fs->addTextFile("/ws/prog.txt", "one\ntwo\nthree\n");

    auto token = std::make_shared<CountingCancellationToken>(3);
    SourceSearchResult result;
    WorkspaceError error;
    CHECK(fixture.service->search("prog.txt", "o", false, "", 100, token,
                                  result, error) == false);
    CHECK(error.code == "cancelled");
  }
}

// NOLINTEND
