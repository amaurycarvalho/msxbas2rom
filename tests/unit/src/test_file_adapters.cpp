/***
 * @file test_file_adapters.cpp
 * @brief Explicit file-backed adapter tests
 */

// NOLINTBEGIN
// test-inventory: file-adapter

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "file_resource_content_source.h"
#include "file_rom_writer.h"
#include "file_source_resolver.h"
#include "file_symbol_output_sink.h"
#include "file_workspace_file_system.h"
#include "stdio_mcp_stream.h"
#include "workspace_path_resolver.h"
#include "workspace_service.h"
#include "rom_artifact.h"
#include "source_document.h"
#include "test_temp_dir.h"

static std::string writeTextFile(const TestTempDir& temp,
                                 const std::string& filename,
                                 const std::string& content) {
  const std::string path = temp.file(filename);
  std::ofstream out(path.c_str(), std::ios::binary);
  out.write(content.data(), content.size());
  out.close();
  return path;
}

TEST_SUITE("File adapters") {
  TEST_CASE("FileSourceResolver reports success and existing diagnostics") {
    TestTempDir temp;
    FileSourceResolver resolver;
    SourceDocument document;
    const std::string valid =
        writeTextFile(temp, "adapter_source.bas", "10 PRINT \"HI\"\n20 END\n");
    const std::string empty = writeTextFile(temp, "adapter_empty.bas", "");

    CHECK(resolver.resolve(valid, document) == true);
    CHECK(document.content.find("PRINT") != std::string::npos);

    CHECK(resolver.resolve(empty, document) == false);
    CHECK(resolver.lastError() == "Empty file");

    CHECK(resolver.resolve(temp.file("adapter_missing.bas"), document) ==
          false);
    CHECK(resolver.lastError() == "File doesn't exist");
  }

  TEST_CASE("FileRomWriter writes artifact pages and reports failures") {
    TestTempDir temp;
    RomArtifact artifact;
    artifact.pages.push_back(std::vector<unsigned char>(4, 0xAA));
    artifact.pages.push_back(std::vector<unsigned char>(2, 0xBB));

    FileRomWriter writer;
    std::string error;
    const std::string output = temp.file("adapter_output.rom");
    REQUIRE(writer.write(artifact, output, error) == true);

    std::ifstream input(output.c_str(), std::ios::binary);
    REQUIRE(input.good());
    std::vector<unsigned char> bytes(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    REQUIRE(bytes.size() == 6);
    CHECK(bytes[0] == 0xAA);
    CHECK(bytes[4] == 0xBB);
    input.close();

    CHECK(writer.write(artifact, temp.file("no_such_dir/out.rom"), error) ==
          false);
    CHECK(error.find("Cannot create output file") != std::string::npos);
  }

  TEST_CASE("FileResourceContentSource reads binary and text") {
    TestTempDir temp;
    FileResourceContentSource source;
    const std::string binary = writeTextFile(temp, "adapter_asset.bin", "ABC");
    const std::string text = writeTextFile(temp, "adapter_asset.txt", "line\n");
    const std::string empty = writeTextFile(temp, "adapter_empty.bin", "");

    std::vector<unsigned char> bytes;
    std::string content;
    std::string error;

    REQUIRE(source.readBinary(binary, bytes, error) == true);
    CHECK(bytes.size() == 3);
    REQUIRE(source.readText(text, content, error) == true);
    CHECK(content == "line\n");
    CHECK(source.exists(binary) == true);
    CHECK(source.exists(temp.file("adapter_missing.bin")) == false);
    CHECK(source.readBinary(empty, bytes, error) == false);
    CHECK(error.find("empty") != std::string::npos);
  }

  TEST_CASE("FileSymbolOutputSink writes text and binary and reports failures") {
    TestTempDir temp;
    FileSymbolOutputSink sink;
    const std::string textFile = temp.file("adapter_symbols.sym");
    const std::string binaryFile = temp.file("adapter_symbols.elf");

    CHECK(sink.writeText(textFile, "symbols") == true);
    CHECK(sink.writeBinary(binaryFile,
                           std::vector<unsigned char>{0x7F, 'E', 'L', 'F'}) ==
          true);
    CHECK(sink.writeText(temp.file("no_such_dir/x.sym"), "x") == false);
    CHECK(sink.writeBinary(temp.file("no_such_dir/x.elf"),
                           std::vector<unsigned char>{1}) == false);
  }
  TEST_CASE("FileWorkspaceFileSystem reads, lists, and atomically writes files") {
    TestTempDir temp;
    writeTextFile(temp, "existing.bas", "10 A=1\r\n20 B=2\r\n");
    writeTextFile(temp, "other.txt", "text");
    FileWorkspaceFileSystem fs;

    std::string canonical, error;
    REQUIRE(fs.canonicalize(temp.path(), canonical, error) == true);
    CHECK(fs.isDirectory(canonical) == true);
    CHECK(fs.exists(temp.file("existing.bas")) == true);
    CHECK(fs.isRegularFile(temp.file("existing.bas")) == true);

    std::string content;
    REQUIRE(fs.readText(temp.file("existing.bas"), content, error) == true);
    CHECK(content == "10 A=1\r\n20 B=2\r\n");

    std::vector<std::string> names;
    REQUIRE(fs.listDirectory(temp.path(), names, error) == true);
    bool found = false;
    for (std::size_t i = 0; i < names.size(); i++) {
      if (names[i] == "existing.bas") found = true;
    }
    CHECK(found);

    REQUIRE(fs.writeTextAtomic(temp.file("existing.bas"),
                               "10 A=3\r\n", error) == true);
    REQUIRE(fs.readText(temp.file("existing.bas"), content, error) == true);
    CHECK(content == "10 A=3\r\n");
    CHECK(fs.writeTextAtomic(temp.file("missing/out.bas"), "x", error) ==
          false);

    std::vector<unsigned char> binary;
    binary.push_back(0x00);
    binary.push_back(0xFF);
    binary.push_back(0x7F);
    REQUIRE(fs.writeBinaryAtomic(temp.file("asset.bin"), binary, error) ==
            true);
    std::vector<unsigned char> readBack;
    REQUIRE(fs.readBinary(temp.file("asset.bin"), readBack, error) == true);
    CHECK(readBack == binary);

    std::vector<unsigned char> replacement;
    replacement.push_back(0x10);
    replacement.push_back(0x20);
    REQUIRE(fs.writeBinaryAtomic(temp.file("asset.bin"), replacement,
                                 error) == true);
    REQUIRE(fs.readBinary(temp.file("asset.bin"), readBack, error) == true);
    CHECK(readBack == replacement);

    CHECK(fs.writeBinaryAtomic(temp.file("missing/out.bin"), binary, error) ==
          false);

    std::vector<std::string> entries;
    REQUIRE(fs.listDirectory(temp.path(), entries, error) == true);
    for (std::size_t i = 0; i < entries.size(); i++) {
      CHECK(entries[i].find(".msxbas2rom_tmp_") != 0);
    }
  }

  TEST_CASE("WorkspaceService edits real files preserving CRLF") {
    TestTempDir temp;
    writeTextFile(temp, "edit.bas", "10 A=1\r\n20 B=2\r\n");
    auto fs = std::make_shared<FileWorkspaceFileSystem>();
    auto resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    REQUIRE(resolver->initialize(temp.path(), error) == true);
    WorkspaceService service(fs, resolver);

    WorkspaceLineReadResult read;
    REQUIRE(service.getLine("edit.bas", 1, read, error) == true);
    CHECK(read.text == "10 A=1");
    WorkspaceLineWriteResult written;
    REQUIRE(service.setLine("edit.bas", 1, "15 A=3", read.revision, written,
                            error) == true);
    std::ifstream input(temp.file("edit.bas").c_str(), std::ios::binary);
    REQUIRE(input.good());
    std::string content((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());
    CHECK(content == "15 A=3\r\n20 B=2\r\n");
  }

  TEST_CASE("StdioMcpStream reads lines and writes one JSON line per message") {
    FILE* inputFile = std::tmpfile();
    FILE* outputFile = std::tmpfile();
    REQUIRE(inputFile != nullptr);
    REQUIRE(outputFile != nullptr);
    std::fputs("first\r\nsecond\n", inputFile);
    std::rewind(inputFile);

    StdioMcpStream stream(inputFile, outputFile);
    std::string line;
    REQUIRE(stream.readLine(line) == true);
    CHECK(line == "first");
    REQUIRE(stream.readLine(line) == true);
    CHECK(line == "second");
    CHECK(stream.readLine(line) == false);
    CHECK(stream.writeLine("{\"ok\":true}") == true);
    stream.flush();

    std::rewind(outputFile);
    char buffer[128] = {0};
    std::size_t count = std::fread(buffer, 1, sizeof(buffer) - 1, outputFile);
    CHECK(std::string(buffer, count) == "{\"ok\":true}\n");
    std::fclose(inputFile);
    std::fclose(outputFile);
  }
}

// NOLINTEND
