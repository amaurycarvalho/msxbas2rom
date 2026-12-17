/***
 * @file test_mcp_tools.cpp
 * @brief MCP tool behavior tests using in-memory adapters
 */

// NOLINTBEGIN

#include <string>

#include "doctest/doctest.h"
#include "test_mcp_support.h"

using nlohmann::json;

TEST_SUITE("MCP compilation tools") {
  TEST_CASE("compile_program returns artifacts, statistics, and symbols") {
    McpTestFixture fixture;
    fixture.addText("program.bas",
                    "10 PRINT \"HI\"\n20 A=10\n30 B=A+5\n40 END\n");

    json args = json::object();
    args["path"] = "program.bas";
    args["symbols"] = "noi";
    args["debug"] = true;
    json response = fixture.callTool("compile_program", args, 11);
    REQUIRE(response.contains("result"));
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    const json& structured = result["structuredContent"];
    CHECK(structured.value("ok", false) == true);
    CHECK(structured.value("success", false) == true);
    CHECK(structured.value("exitCode", -1) == 0);
    CHECK(structured.value("retriedWithAscii8", true) == false);
    std::string id = structured.value("compilationId", "");
    CHECK(id.size() > 0);
    CHECK(structured.contains("artifact"));
    CHECK(structured["artifact"].value("outputFilename", "") == "program.rom");
    CHECK(structured["artifact"].value("symbolsFilename", "") == "program.noi");
    CHECK(structured["artifact"].value("size", 0) > 0);
    CHECK(structured["artifact"].value("pages", 0) > 0);
    CHECK(structured["artifact"].value("checksum", "").size() > 0);
    CHECK(structured["artifact"].value("entryAddress", 0) >= 0x4000);
    CHECK(structured["artifact"].value("entryAddress", 0) <= 0x7FFF);
    CHECK(structured["statistics"].value("romSize", 0) > 0);
    CHECK(structured["statistics"].value("codeSize", 0) > 0);
    CHECK(structured["diagnostics"].is_array());
    CHECK(structured["diagnostics"].size() > 0);
    CHECK(result.contains("content"));
    CHECK(result.contains("_meta"));

    json symbolsArgs = json::object();
    symbolsArgs["compilationId"] = id;
    symbolsArgs["pageSize"] = 1;
    json symbolsResponse = fixture.callTool("get_symbols", symbolsArgs, 12);
    const json& symbolsResult = symbolsResponse["result"];
    CHECK(symbolsResult.value("isError", false) == false);
    const json& symbolsStructured = symbolsResult["structuredContent"];
    CHECK(symbolsStructured.value("ok", false) == true);
    CHECK(symbolsStructured["symbols"].size() == 1);
    CHECK(symbolsStructured.value("total", 0) > 1);
    REQUIRE(symbolsStructured.contains("nextCursor"));

    json nextArgs = symbolsArgs;
    nextArgs["cursor"] = symbolsStructured["nextCursor"];
    json secondSymbols = fixture.callTool("get_symbols", nextArgs, 13);
    CHECK(secondSymbols["result"]["structuredContent"]["symbols"].size() == 1);
    CHECK(secondSymbols["result"]["structuredContent"]["symbols"][0] !=
          symbolsStructured["symbols"][0]);

    json filteredArgs = json::object();
    filteredArgs["compilationId"] = id;
    filteredArgs["kind"] = "code";
    filteredArgs["nameContains"] = "LIN_";
    json filtered = fixture.callTool("get_symbols", filteredArgs, 14);
    const json& filteredStructured =
        filtered["result"]["structuredContent"];
    CHECK(filteredStructured.value("ok", false) == true);
    for (std::size_t i = 0; i < filteredStructured["symbols"].size(); i++) {
      CHECK(filteredStructured["symbols"][i].value("kind", "") == "code");
      CHECK(filteredStructured["symbols"][i].value("name", "").find("LIN_") !=
            std::string::npos);
    }

    json debugArgs = json::object();
    debugArgs["compilationId"] = id;
    debugArgs["pageSize"] = 1;
    json debugResponse = fixture.callTool("get_compilation_debug", debugArgs,
                                          15);
    const json& debugStructured =
        debugResponse["result"]["structuredContent"];
    CHECK(debugStructured.value("ok", false) == true);
    CHECK(debugStructured["diagnostics"].size() <= 1);
    CHECK(debugStructured.value("diagnosticsTotal", 0) >= 1);
    CHECK(debugStructured["statistics"].value("romSize", 0) > 0);
    CHECK(debugStructured.value("success", false) == true);

    json debugErrorArgs = json::object();
    debugErrorArgs["compilationId"] = id;
    debugErrorArgs["severity"] = "error";
    json debugError = fixture.callTool("get_compilation_debug",
                                       debugErrorArgs, 16);
    CHECK(debugError["result"]["structuredContent"]
              .value("diagnosticsTotal", 0) == 0);
  }

  TEST_CASE("Failed compile returns handle and recoverable diagnostics") {
    McpTestFixture fixture;
    fixture.addText("bad.bas", "10 PRINT (\n20 END\n");

    json args = json::object();
    args["path"] = "bad.bas";
    json response = fixture.callTool("compile_program", args, 21);
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    const json& structured = result["structuredContent"];
    CHECK(structured.value("ok", true) == false);
    CHECK(structured.value("success", true) == false);
    CHECK(structured.value("compilationId", "").size() > 0);
    CHECK(structured.value("motivo", "") == "compilation_failed");
    CHECK(structured.value("detalhe", "").size() > 0);
    CHECK(structured.value("dica", "").size() > 0);
    CHECK(structured["diagnostics"].is_array());
  }

  TEST_CASE("compile_program confines outputs and rejects invalid options") {
    McpTestFixture fixture;
    fixture.addText("program.bas", "10 END\n");

    json args = json::object();
    args["path"] = "program.bas";
    args["outputPath"] = "../outside";
    json response = fixture.callTool("compile_program", args, 31);
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    CHECK(result["structuredContent"].value("ok", true) == false);
    CHECK(result["structuredContent"].value("motivo", "") ==
          "path_outside_workspace");
    CHECK(result["structuredContent"].contains("compilationId") == false);

    json missingOutput = json::object();
    missingOutput["path"] = "program.bas";
    missingOutput["outputPath"] = "missing_dir";
    json missingOutputResponse =
        fixture.callTool("compile_program", missingOutput, 311);
    CHECK(missingOutputResponse["result"].value("isError", false) == false);
    CHECK(missingOutputResponse["result"]["structuredContent"].value(
              "ok", true) == false);
    CHECK(missingOutputResponse["result"]["structuredContent"].value(
              "motivo", "") == "invalid_output_path");

    json deprecated = json::object();
    deprecated["path"] = "program.bas";
    deprecated["pcode"] = true;
    json deprecatedResponse = fixture.callTool("compile_program", deprecated,
                                               32);
    CHECK(deprecatedResponse["result"].value("isError", false) == false);
    CHECK(deprecatedResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");
    CHECK(deprecatedResponse["result"]["structuredContent"].contains(
              "compilationId") == false);

    json invalidArgs = json::object();
    invalidArgs["path"] = "program.bas";
    invalidArgs["compileMode"] = "pcoded";
    json invalidResponse = fixture.callTool("compile_program", invalidArgs,
                                            33);
    CHECK(invalidResponse["result"].value("isError", false) == false);
  }

  TEST_CASE("Snapshots report unknown, failed, and stale handles") {
    McpTestFixture fixture;
    fixture.addText("program.bas", "10 A=1\n20 END\n");

    json unknown = json::object();
    unknown["compilationId"] = "does-not-exist";
    json unknownResponse = fixture.callTool("get_symbols", unknown, 41);
    const json& unknownResult = unknownResponse["result"];
    CHECK(unknownResult.value("isError", false) == false);
    CHECK(unknownResult["structuredContent"].value("motivo", "") ==
          "compilation_not_found");

    json compileArgs = json::object();
    compileArgs["path"] = "program.bas";
    json compiled = fixture.callTool("compile_program", compileArgs, 42);
    std::string id =
        compiled["result"]["structuredContent"].value("compilationId", "");
    REQUIRE(id.size() > 0);

    WorkspaceLineWriteResult written;
    WorkspaceError error;
    REQUIRE(fixture.workspaceService->setLine("program.bas", 1, "15 A=2", "",
                                              written, error) == true);

    json symbolsArgs = json::object();
    symbolsArgs["compilationId"] = id;
    json staleSymbols = fixture.callTool("get_symbols", symbolsArgs, 43);
    CHECK(staleSymbols["result"].value("isError", false) == false);
    CHECK(staleSymbols["result"]["structuredContent"].value("motivo", "") ==
          "compilation_stale");

    json debugArgs = json::object();
    debugArgs["compilationId"] = id;
    json staleDebug = fixture.callTool("get_compilation_debug", debugArgs, 44);
    CHECK(staleDebug["result"].value("isError", false) == false);
    CHECK(staleDebug["result"]["structuredContent"].value("motivo", "") ==
          "compilation_stale");

  }
}

TEST_SUITE("MCP workspace tools") {
  TEST_CASE("Line editing tools read, edit, paginate, and validate") {
    McpTestFixture fixture;
    fixture.addText("edit.bas", "10 A=1\r\n20 B=2\r\n30 END\r\n");
    fixture.addBinary("data.bin", std::vector<unsigned char>{1, 2, 3});
    fixture.addBinary("screen.SC4Map",
                      std::vector<unsigned char>{0x20, 0x00});
    fixture.addBinary("screen.SC4Pal", std::vector<unsigned char>{0x00});
    fixture.addBinary("screen.SC4Tiles", std::vector<unsigned char>{0x01});
    fixture.addBinary("screen.SC4Super", std::vector<unsigned char>{0x01});
    fixture.addText("out.rom", "generated");

    json getArgs = json::object();
    getArgs["path"] = "edit.bas";
    getArgs["line"] = 1;
    json first = fixture.callTool("get_line", getArgs, 51);
    const json& firstStructured = first["result"]["structuredContent"];
    CHECK(firstStructured.value("ok", false) == true);
    CHECK(firstStructured.value("text", "") == "10 A=1");
    CHECK(firstStructured.value("lineCount", 0) == 3);
    std::string revision = firstStructured.value("revision", "");
    REQUIRE(revision.size() > 0);

    json getLinesArgs = json::object();
    getLinesArgs["path"] = "edit.bas";
    getLinesArgs["pageSize"] = 1;
    json page = fixture.callTool("get_lines", getLinesArgs, 52);
    const json& pageStructured = page["result"]["structuredContent"];
    CHECK(pageStructured["lines"].size() == 1);
    CHECK(pageStructured.value("startLine", 0) == 1);
    REQUIRE(pageStructured.contains("nextCursor"));
    getLinesArgs["cursor"] = pageStructured["nextCursor"];
    json page2 = fixture.callTool("get_lines", getLinesArgs, 53);
    CHECK(page2["result"]["structuredContent"]["lines"][0].value("line", 0) ==
          2);

    json setArgs = json::object();
    setArgs["path"] = "edit.bas";
    setArgs["line"] = 2;
    setArgs["text"] = "25 B=9";
    setArgs["expectedRevision"] = revision;
    json updated = fixture.callTool("set_line", setArgs, 54);
    const json& updatedStructured = updated["result"]["structuredContent"];
    CHECK(updatedStructured.value("ok", false) == true);
    CHECK(updatedStructured.value("text", "") == "25 B=9");
    CHECK(updatedStructured.value("lineCount", 0) == 3);
    std::string newRevision = updatedStructured.value("revision", "");
    CHECK(newRevision != revision);

    json mismatchArgs = setArgs;
    mismatchArgs["text"] = "99 B=0";
    mismatchArgs["expectedRevision"] = revision;
    json mismatch = fixture.callTool("set_line", mismatchArgs, 55);
    CHECK(mismatch["result"].value("isError", false) == false);
    CHECK(mismatch["result"]["structuredContent"].value("motivo", "") ==
          "revision_mismatch");

    json insertArgs = json::object();
    insertArgs["path"] = "edit.bas";
    insertArgs["line"] = 2;
    insertArgs["text"] = "22 B=3";
    insertArgs["expectedRevision"] = newRevision;
    json inserted = fixture.callTool("insert_line", insertArgs, 56);
    CHECK(inserted["result"]["structuredContent"].value("ok", false) == true);
    CHECK(inserted["result"]["structuredContent"].value("lineCount", 0) == 4);
    newRevision =
        inserted["result"]["structuredContent"].value("revision", "");

    json deleteArgs = json::object();
    deleteArgs["path"] = "edit.bas";
    deleteArgs["line"] = 2;
    deleteArgs["expectedRevision"] = newRevision;
    json deleted = fixture.callTool("delete_line", deleteArgs, 57);
    CHECK(deleted["result"]["structuredContent"].value("ok", false) == true);
    CHECK(deleted["result"]["structuredContent"].value("lineCount", 0) == 3);
    CHECK(deleted["result"]["structuredContent"].value("text", "") ==
          "22 B=3");

    json badLine = json::object();
    badLine["path"] = "edit.bas";
    badLine["line"] = 99;
    json outOfRange = fixture.callTool("get_line", badLine, 58);
    CHECK(outOfRange["result"].value("isError", false) == false);
    CHECK(outOfRange["result"]["structuredContent"].value("motivo", "") ==
          "line_out_of_range");

    json binaryArgs = json::object();
    binaryArgs["path"] = "data.bin";
    binaryArgs["line"] = 1;
    json binaryResult = fixture.callTool("get_line", binaryArgs, 59);
    CHECK(binaryResult["result"]["structuredContent"].value("motivo", "") ==
          "binary_file");

    for (const char* path :
         {"screen.SC4Pal", "screen.SC4Tiles", "screen.SC4Super",
          "screen.SC4Map"}) {
      json mtfArgs = json::object();
      mtfArgs["path"] = path;
      mtfArgs["line"] = 1;
      json refused = fixture.callTool("get_line", mtfArgs, 590);
      CHECK(refused["result"].value("isError", false) == false);
      CHECK(refused["result"]["structuredContent"].value("motivo", "") ==
            "binary_file");
      json search = json::object();
      search["path"] = path;
      search["pattern"] = "x";
      json searchRefused = fixture.callTool("search_source", search, 591);
      CHECK(searchRefused["result"].value("isError", false) == false);
      CHECK(searchRefused["result"]["structuredContent"].value("ok", true) ==
            false);
      CHECK(searchRefused["result"]["structuredContent"].value("motivo", "") ==
            "binary_file");
    }

    json generatedArgs = json::object();
    generatedArgs["path"] = "out.rom";
    generatedArgs["line"] = 1;
    json generatedResult = fixture.callTool("get_line", generatedArgs, 60);
    CHECK(generatedResult["result"]["structuredContent"].value("motivo", "") ==
          "generated_file");

    json generatedSearch = json::object();
    generatedSearch["path"] = "out.rom";
    generatedSearch["pattern"] = "x";
    json generatedSearchResult =
        fixture.callTool("search_source", generatedSearch, 601);
    CHECK(generatedSearchResult["result"].value("isError", false) == false);
    CHECK(generatedSearchResult["result"]["structuredContent"].value(
              "ok", true) == false);
    CHECK(generatedSearchResult["result"]["structuredContent"].value(
              "motivo", "") == "generated_file");

    json outsideArgs = json::object();
    outsideArgs["path"] = "../outside.txt";
    outsideArgs["line"] = 1;
    json outsideResult = fixture.callTool("get_line", outsideArgs, 61);
    CHECK(outsideResult["result"].value("isError", false) == false);
    CHECK(outsideResult["result"]["structuredContent"].value("motivo", "") ==
          "path_outside_workspace");

    json missingPath = json::object();
    missingPath["line"] = 1;
    json schemaResult = fixture.callTool("get_line", missingPath, 62);
    CHECK(schemaResult["result"].value("isError", false) == false);
    CHECK(schemaResult["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");
  }

  TEST_CASE("Tool results are deterministic and recoverable errors omit isError") {
    McpTestFixture fixture;
    fixture.addText("prog.txt", "hello world\n");

    json args = json::object();
    args["path"] = "prog.txt";
    args["line"] = 1;
    json first = fixture.callTool("get_line", args, 71);
    json second = fixture.callTool("get_line", args, 71);
    CHECK(first["result"]["structuredContent"] ==
          second["result"]["structuredContent"]);
    CHECK(first["result"].value("resultType", "") == "complete");
    CHECK(first["result"].value("isError", false) == false);
    CHECK(first["result"]["content"][0]["text"].get<std::string>().find(
              "\"text\": \"hello world\"") != std::string::npos);
    CHECK(first["result"]["_meta"]["io.modelcontextprotocol/serverInfo"]
              ["name"] == "msxbas2rom");

    json missing = json::object();
    missing["path"] = "missing.txt";
    missing["line"] = 1;
    json missingResult = fixture.callTool("get_line", missing, 72);
    CHECK(missingResult["result"].value("isError", false) == false);
    const json& structured =
        missingResult["result"]["structuredContent"];
    CHECK(structured.value("ok", true) == false);
    CHECK(structured.value("motivo", "") == "file_not_found");
    CHECK(structured.value("detalhe", "").size() > 0);
    CHECK(structured.value("dica", "").size() > 0);
  }
}

TEST_SUITE("MCP search tool") {
  TEST_CASE("Search supports pagination and safe regex errors") {
    McpTestFixture fixture;
    fixture.addText("a.txt", "PRINT A\n");
    fixture.addText("sub/b.txt", "print b\n");
    fixture.addBinary("c.bin", std::vector<unsigned char>{'P', 'R', 'I', 'N', 'T'});
    fixture.addText("d.rom", "PRINT");

    json args = json::object();
    args["path"] = ".";
    args["pattern"] = "print";
    args["ignoreCase"] = true;
    args["pageSize"] = 1;
    json first = fixture.callTool("search_source", args, 81);
    const json& firstStructured = first["result"]["structuredContent"];
    CHECK(first["result"].value("isError", false) == false);
    CHECK(firstStructured.value("ok", false) == true);
    CHECK(firstStructured["matches"].size() == 1);
    CHECK(firstStructured["matches"][0].value("path", "") == "a.txt");
    CHECK(firstStructured["matches"][0].value("line", 0) == 1);
    CHECK(firstStructured["matches"][0].value("column", 0) == 1);
    CHECK(firstStructured["matches"][0].value("text", "") == "PRINT A");
    CHECK(firstStructured["matches"][0].value("match", "") == "PRINT");
    REQUIRE(firstStructured.contains("nextCursor"));

    args["cursor"] = firstStructured["nextCursor"];
    json second = fixture.callTool("search_source", args, 82);
    CHECK(second["result"]["structuredContent"]["matches"][0].value("path", "") ==
          "sub/b.txt");
    CHECK(second["result"]["structuredContent"].contains("nextCursor") == false);

    json unsafe = json::object();
    unsafe["path"] = ".";
    unsafe["pattern"] = "(a)\\1";
    json unsafeResponse = fixture.callTool("search_source", unsafe, 83);
    CHECK(unsafeResponse["result"].value("isError", false) == false);
    CHECK(unsafeResponse["result"]["structuredContent"].value("motivo", "") ==
          "unsupported_regex");

    json invalid = json::object();
    invalid["path"] = ".";
    invalid["pattern"] = "(";
    json invalidResponse = fixture.callTool("search_source", invalid, 84);
    CHECK(invalidResponse["result"].value("isError", false) == false);
    CHECK(invalidResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_regex");

    json outside = json::object();
    outside["path"] = "../outside";
    outside["pattern"] = "x";
    json outsideResponse = fixture.callTool("search_source", outside, 85);
    CHECK(outsideResponse["result"].value("isError", false) == false);
    CHECK(outsideResponse["result"]["structuredContent"].value("motivo", "") ==
          "path_outside_workspace");
  }

  TEST_CASE("Search of an existing empty directory succeeds with no matches") {
    McpTestFixture fixture;
    fixture.fs->addDirectory("/ws/empty");

    json args = json::object();
    args["path"] = "empty";
    args["pattern"] = "PRINT";
    json response = fixture.callTool("search_source", args, 91);
    REQUIRE(response.contains("result"));
    CHECK(response["result"].value("isError", false) == false);
    const json& structured = response["result"]["structuredContent"];
    CHECK(structured.value("ok", false) == true);
    REQUIRE(structured["matches"].is_array());
    CHECK(structured["matches"].empty());
    CHECK(structured.value("scannedFiles", -1) == 0);
  }
}


TEST_SUITE("MCP tool inventory") {
  TEST_CASE("Write tools document revision requirements") {
    McpTestFixture fixture;
    json response = fixture.request("tools/list", json::object(), 101);
    REQUIRE(response.contains("result"));
    const json& tools = response["result"]["tools"];
    const char* writeTools[] = {
        "write_tiny_sprite", "write_mtf_palette", "write_mtf_tileset",
        "write_mtf_supertiles", "write_mtf_map"};
    for (std::size_t i = 0; i < 5; i++) {
      bool found = false;
      for (std::size_t j = 0; j < tools.size(); j++) {
        if (tools[j].value("name", "") != writeTools[i]) continue;
        found = true;
        CHECK(tools[j].value("description", "").find("expectedRevision") !=
              std::string::npos);
        const json& revision =
            tools[j]["inputSchema"]["properties"]["expectedRevision"];
        CHECK(revision.value("type", "") == "string");
        CHECK(revision.value("description", "").find("revision") !=
              std::string::npos);
      }
      CHECK(found);
    }
  }

  TEST_CASE("Control characters in tool paths are rejected") {
    McpTestFixture fixture;
    fixture.addText("hello.bas", "10 PRINT \"HELLO\"\n20 END\n");
    std::string nulPath = std::string("hello.bas") + '\0' + ".txt";

    json lineArgs = json::object();
    lineArgs["path"] = nulPath;
    json lineResponse = fixture.callTool("get_lines", lineArgs, 200);
    CHECK(lineResponse["result"].value("isError", false) == false);
    CHECK(lineResponse["result"]["structuredContent"].value("ok", true) ==
          false);
    CHECK(lineResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_path");

    json searchArgs = json::object();
    searchArgs["path"] = nulPath;
    searchArgs["pattern"] = "HELLO";
    json searchResponse = fixture.callTool("search_source", searchArgs, 201);
    CHECK(searchResponse["result"].value("isError", false) == false);
    CHECK(searchResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_path");

    json compileArgs = json::object();
    compileArgs["path"] = nulPath;
    json compileResponse =
        fixture.callTool("compile_program", compileArgs, 202);
    CHECK(compileResponse["result"].value("isError", false) == false);
    CHECK(compileResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_path");

    json spriteArgs = json::object();
    spriteArgs["path"] = std::string("hero.spr") + '\0' + ".txt";
    json spriteResponse =
        fixture.callTool("get_tiny_sprite", spriteArgs, 203);
    CHECK(spriteResponse["result"].value("isError", false) == false);
    CHECK(spriteResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_path");
  }

  TEST_CASE("Tool list contains all 28 registered tools") {
    McpTestFixture fixture;
    json response = fixture.request("tools/list", json::object(), 100);
    REQUIRE(response.contains("result"));
    const json& tools = response["result"]["tools"];
    CHECK(tools.size() == 28);
    const char* expected[] = {
        "compile_program", "get_symbols", "get_compilation_debug",
        "get_line", "get_lines", "set_line", "insert_line", "delete_line",
        "search_source", "get_tiny_sprite", "write_tiny_sprite",
        "edit_tiny_sprite", "capture_msx_memory", "read_msx_memory",
        "get_msx_screenshot", "get_mtf_palette", "write_mtf_palette",
        "edit_mtf_palette", "get_mtf_tileset", "write_mtf_tileset",
        "edit_mtf_tileset", "get_mtf_supertiles", "write_mtf_supertiles",
        "edit_mtf_supertiles", "get_mtf_map", "write_mtf_map",
        "edit_mtf_map", "get_compiler_reference"};
    for (std::size_t i = 0; i < 28; i++) {
      bool found = false;
      for (std::size_t j = 0; j < tools.size(); j++) {
        if (tools[j].value("name", "") == expected[i]) found = true;
      }
      CHECK(found);
    }
  }
}

// NOLINTEND
