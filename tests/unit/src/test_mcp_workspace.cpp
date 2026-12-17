/***
 * @file test_mcp_workspace.cpp
 * @brief Workspace path, classification, revision, and line tool tests
 */

// NOLINTBEGIN

#include <memory>
#include <string>

#include "doctest/doctest.h"
#include "in_memory_workspace_file_system.h"
#include "source_revision.h"
#include "workspace_file_classifier.h"
#include "workspace_path_resolver.h"
#include "workspace_service.h"

namespace {

struct WorkspaceFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<WorkspaceService> service;

  WorkspaceFixture() {
    fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    resolver->initialize("/ws", error);
    service = std::make_shared<WorkspaceService>(fs, resolver);
  }
};

std::string readAll(WorkspaceFixture& fixture, const std::string& path) {
  std::string content;
  std::string error;
  REQUIRE(fixture.fs->readText(path, content, error) == true);
  return content;
}

}  // namespace

TEST_SUITE("Workspace paths") {
  TEST_CASE("Default root uses current directory and rejects non-directory roots") {
    auto fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->setWorkingDirectory("/work");
    fs->addDirectory("/work");
    fs->addTextFile("/work/file.txt", "content");

    WorkspacePathResolver resolver(fs);
    WorkspaceError error;
    REQUIRE(resolver.initialize("", error) == true);
    CHECK(resolver.root() == "/work");

    CHECK(resolver.initialize("/work/file.txt", error) == false);
    CHECK(error.code == "invalid_workspace");
  }

  TEST_CASE("Relative paths resolve beside referencing file then workspace root") {
    WorkspaceFixture fixture;
    fixture.fs->addDirectory("/ws/sub");
    fixture.fs->addTextFile("/ws/sub/main.bas", "10 END\n");
    fixture.fs->addTextFile("/ws/sub/asset.txt", "local");
    fixture.fs->addTextFile("/ws/root.txt", "root");
    fixture.fs->addTextFile("/ws/sub/root.txt", "root duplicate");

    std::string resolved;
    WorkspaceError error;
    REQUIRE(fixture.resolver->resolvePath("asset.txt", "/ws/sub/main.bas",
                                          resolved, error) == true);
    CHECK(resolved == "/ws/sub/asset.txt");

    REQUIRE(fixture.resolver->resolvePath("root.txt", "/ws/other/main.bas",
                                          resolved, error) == true);
    CHECK(resolved == "/ws/root.txt");

    REQUIRE(fixture.resolver->resolvePath("root.txt", "", resolved, error) ==
            true);
    CHECK(resolved == "/ws/root.txt");

    REQUIRE(fixture.resolver->resolvePath("new.txt", "", resolved, error) ==
            true);
    CHECK(resolved == "/ws/new.txt");
  }

  TEST_CASE("Control characters in paths are rejected") {
    WorkspaceFixture fixture;
    fixture.fs->addTextFile("/ws/hello.bas", "10 END\n");
    std::string resolved;
    WorkspaceError error;
    std::string nulPath = std::string("hello.bas") + '\0' + ".txt";
    CHECK(fixture.resolver->resolvePath(nulPath, "", resolved, error) == false);
    CHECK(error.code == "invalid_path");
    CHECK(fixture.resolver->resolvePath("bad\nname.txt", "", resolved,
                                        error) == false);
    CHECK(error.code == "invalid_path");
  }

  TEST_CASE("Workspace escape and external symlinks are rejected") {
    WorkspaceFixture fixture;
    fixture.fs->addDirectory("/ws/sub");
    fixture.fs->addDirectory("/outside");
    fixture.fs->addTextFile("/outside/secret.txt", "secret");
    fixture.fs->addSymlink("/ws/link", "/outside");

    std::string resolved;
    WorkspaceError error;
    CHECK(fixture.resolver->resolvePath("../../outside/secret.txt",
                                        "/ws/sub/main.bas", resolved,
                                        error) == false);
    CHECK(error.code == "path_outside_workspace");

    CHECK(fixture.resolver->resolvePath("link/secret.txt", "", resolved,
                                        error) == false);
    CHECK(error.code == "path_outside_workspace");

    CHECK(fixture.resolver->resolvePath("/outside/secret.txt", "", resolved,
                                        error) == false);
    CHECK(error.code == "path_outside_workspace");
  }
}

TEST_SUITE("Workspace file model") {
  TEST_CASE("Classification recognizes generated, binary, and text files") {
    CHECK(WorkspaceFileClassifier::classifyPath("program.rom") ==
          WorkspaceFileKind::Generated);
    CHECK(WorkspaceFileClassifier::classifyPath("program.noi") ==
          WorkspaceFileKind::Generated);
    CHECK(WorkspaceFileClassifier::classifyPath("program.symbol") ==
          WorkspaceFileKind::Generated);
    CHECK(WorkspaceFileClassifier::classifyPath("data.akm") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.sc4") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.SC4Pal") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.SC4Tiles") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.SC4Super") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.SC4Map") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.sc4pal") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.sc4tiles") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.sc4super") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("screen.sc4map") ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classifyPath("program.bas") ==
          WorkspaceFileKind::Text);
    CHECK(WorkspaceFileClassifier::classifyPath("sprites.spr") ==
          WorkspaceFileKind::Text);
    CHECK(WorkspaceFileClassifier::classify("unknown.dat", "abc", true) ==
          WorkspaceFileKind::Binary);
    CHECK(WorkspaceFileClassifier::classify("unknown.txt", "abc", true) ==
          WorkspaceFileKind::Text);
    CHECK(WorkspaceFileClassifier::classify("unknown.txt", std::string("a\0b", 3), true) ==
          WorkspaceFileKind::Binary);
  }

  TEST_CASE("In-memory binary atomic writes preserve arbitrary bytes") {
    WorkspaceFixture fixture;
    std::vector<unsigned char> bytes;
    bytes.push_back(0x00);
    bytes.push_back(0xFF);
    bytes.push_back(0x80);
    std::string error;
    REQUIRE(fixture.fs->writeBinaryAtomic("/ws/asset.bin", bytes, error) ==
            true);
    std::vector<unsigned char> readBack;
    REQUIRE(fixture.fs->readBinary("/ws/asset.bin", readBack, error) == true);
    CHECK(readBack == bytes);
    CHECK(fixture.fs->writeBinaryAtomic("/ws/missing/asset.bin", bytes,
                                        error) == false);
  }

  TEST_CASE("Content revisions change with content") {
    std::string first = contentRevision("10 PRINT \"A\"\n");
    std::string same = contentRevision("10 PRINT \"A\"\n");
    std::string changed = contentRevision("10 PRINT \"B\"\n");
    CHECK(first == same);
    CHECK(first != changed);
    CHECK(first.find(':') != std::string::npos);
  }
}

TEST_SUITE("Workspace line tools") {
  TEST_CASE("Read, edit, insert, and delete preserve CRLF and final newline") {
    WorkspaceFixture fixture;
    const std::string path = "/ws/prog.bas";
    fixture.fs->addTextFile(path,
                            "10 PRINT \"A\"\r\n20 PRINT \"B\"\r\n30 END\r\n");

    WorkspaceLineReadResult read;
    WorkspaceError error;
    REQUIRE(fixture.service->getLine("prog.bas", 2, read, error) == true);
    CHECK(read.path == "prog.bas");
    CHECK(read.line == 2);
    CHECK(read.text == "20 PRINT \"B\"");
    CHECK(read.lineCount == 3);
    std::string firstRevision = read.revision;
    CHECK(firstRevision.size() > 0);

    CHECK(fixture.service->getLine("prog.bas", 0, read, error) == false);
    CHECK(error.code == "line_out_of_range");
    CHECK(fixture.service->getLine("prog.bas", 4, read, error) == false);
    CHECK(error.code == "line_out_of_range");

    WorkspaceLineWriteResult written;
    REQUIRE(fixture.service->setLine("prog.bas", 2, "25 PRINT X",
                                     firstRevision, written, error) == true);
    CHECK(written.lineCount == 3);
    CHECK(written.text == "25 PRINT X");
    CHECK(written.revision != firstRevision);
    CHECK(readAll(fixture, path) ==
          "10 PRINT \"A\"\r\n25 PRINT X\r\n30 END\r\n");

    CHECK(fixture.service->setLine("prog.bas", 1, "15 PRINT Y", firstRevision,
                                   written, error) == false);
    CHECK(error.code == "revision_mismatch");
    CHECK(readAll(fixture, path) ==
          "10 PRINT \"A\"\r\n25 PRINT X\r\n30 END\r\n");

    std::string currentRevision = written.revision;
    REQUIRE(fixture.service->insertLine("prog.bas", 2, "22 PRINT Z",
                                        currentRevision, written,
                                        error) == true);
    CHECK(written.lineCount == 4);
    CHECK(readAll(fixture, path) ==
          "10 PRINT \"A\"\r\n22 PRINT Z\r\n25 PRINT X\r\n30 END\r\n");

    currentRevision = written.revision;
    REQUIRE(fixture.service->deleteLine("prog.bas", 2, currentRevision,
                                        written, error) == true);
    CHECK(written.lineCount == 3);
    CHECK(written.text == "22 PRINT Z");
    CHECK(readAll(fixture, path) ==
          "10 PRINT \"A\"\r\n25 PRINT X\r\n30 END\r\n");
  }

  TEST_CASE("Line pagination and cursor validation work") {
    WorkspaceFixture fixture;
    fixture.fs->addTextFile("/ws/lines.txt", "one\ntwo\nthree\nfour\nfive");

    WorkspaceLineReadResult result;
    WorkspaceError error;
    REQUIRE(fixture.service->getLines("lines.txt", "", 2, result, error) ==
            true);
    REQUIRE(result.lines.size() == 2);
    CHECK(result.lines[0].line == 1);
    CHECK(result.lines[0].text == "one");
    CHECK(result.lines[1].line == 2);
    CHECK(result.lines[1].text == "two");
    REQUIRE(result.nextCursor.empty() == false);

    WorkspaceLineReadResult second;
    REQUIRE(fixture.service->getLines("lines.txt", result.nextCursor, 10,
                                      second, error) == true);
    REQUIRE(second.lines.size() == 3);
    CHECK(second.lines[0].line == 3);
    CHECK(second.lines[2].line == 5);
    CHECK(second.nextCursor.empty());

    CHECK(fixture.service->getLines("lines.txt", "not-a-cursor", 2, second,
                                    error) == false);
    CHECK(error.code == "invalid_cursor");

    WorkspaceLineWriteResult written;
    REQUIRE(fixture.service->setLine("lines.txt", 1, "changed",
                                     second.revision, written, error) == true);
    CHECK(fixture.service->getLines("lines.txt", result.nextCursor, 10,
                                    second, error) == false);
    CHECK(error.code == "invalid_cursor");
  }

  TEST_CASE("Binary, generated, missing, and invalid lines are refused") {
    WorkspaceFixture fixture;
    fixture.fs->addTextFile("/ws/data.bin", "ABC");
    fixture.fs->addTextFile("/ws/prog.rom", "not really a rom");
    fixture.fs->addTextFile("/ws/control.txt", std::string("a\0b", 3));
    fixture.fs->addTextFile("/ws/long.bas", "10 PRINT \"X\"\n");

    WorkspaceLineReadResult read;
    WorkspaceError error;
    CHECK(fixture.service->getLine("data.bin", 1, read, error) == false);
    CHECK(error.code == "binary_file");
    CHECK(fixture.service->getLine("prog.rom", 1, read, error) == false);
    CHECK(error.code == "generated_file");
    CHECK(fixture.service->getLine("control.txt", 1, read, error) == false);
    CHECK(error.code == "binary_file");
    CHECK(fixture.service->getLine("missing.bas", 1, read, error) == false);
    CHECK(error.code == "file_not_found");

    WorkspaceLineWriteResult written;
    std::string tooLong(254, 'A');
    CHECK(fixture.service->setLine("long.bas", 1, tooLong, "", written,
                                   error) == false);
    CHECK(error.code == "invalid_line");
    CHECK(fixture.service->setLine("long.bas", 1, "a\nb", "", written,
                                   error) == false);
    CHECK(error.code == "invalid_line");
    CHECK(readAll(fixture, "/ws/long.bas") == "10 PRINT \"X\"\n");
  }
}

// NOLINTEND
