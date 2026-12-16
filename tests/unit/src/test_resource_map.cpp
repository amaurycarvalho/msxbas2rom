// NOLINTBEGIN

#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "test_mcp_support.h"

using nlohmann::json;

TEST_SUITE("Compilation resource map") {
  TEST_CASE("Snapshots retain ordered resources and workspace-relative paths") {
    McpTestFixture fixture;
    std::string sprite = "!type\nmsx1\n#Slot 0\n";
    sprite += "1000000000000000\n";
    for (int row = 1; row < 16; row++) sprite += "................\n";
    fixture.addText("src/program.bas",
                    "FILE \"sprites/hero.spr\"\n"
                    "FILE \"notes.txt\"\n"
                    "10 END\n");
    fixture.addText("src/sprites/hero.spr", sprite);
    fixture.addText("src/notes.txt", "alpha\nbeta\n");

    json args = json::object();
    args["path"] = "src/program.bas";
    json response = fixture.callTool("compile_program", args, 1);
    const json& structured = response["result"]["structuredContent"];
    REQUIRE(response["result"].value("isError", false) == false);
    INFO(structured.dump(2));
    REQUIRE(structured.value("ok", false) == true);
    CHECK(structured["statistics"].value("resourceCount", 0) == 2);
    std::string compilationId = structured.value("compilationId", "");
    REQUIRE(compilationId.size() > 0);

    std::shared_ptr<CompilationSnapshot> snapshot;
    std::string code, message, hint;
    REQUIRE(fixture.snapshotStore->get(compilationId, snapshot, code, message,
                                       hint) == true);
    REQUIRE(snapshot.get() != nullptr);
    REQUIRE(snapshot->result.resources.size() == 2);

    const CompilationResourceEntry& spriteEntry = snapshot->result.resources[0];
    CHECK(spriteEntry.index == 0);
    CHECK(spriteEntry.path == "src/sprites/hero.spr");
    CHECK(spriteEntry.packed == true);
    CHECK(spriteEntry.packedSize > 0);
    CHECK(spriteEntry.unpackedSize == 35);

    const CompilationResourceEntry& textEntry = snapshot->result.resources[1];
    CHECK(textEntry.index == 1);
    CHECK(textEntry.path == "src/notes.txt");
    CHECK(textEntry.packed == false);
    CHECK(textEntry.packedSize > 0);
    CHECK(textEntry.unpackedSize > 0);

    json debugArgs = json::object();
    debugArgs["compilationId"] = compilationId;
    json debugResponse = fixture.callTool("get_compilation_debug", debugArgs,
                                          2);
    REQUIRE(debugResponse["result"].value("isError", false) == false);
    const json& debug = debugResponse["result"]["structuredContent"];
    CHECK(debug.value("ok", false) == true);
    REQUIRE(debug["resources"].is_array());
    REQUIRE(debug["resources"].size() == 2);
    CHECK(debug["resources"][0].value("index", -1) == 0);
    CHECK(debug["resources"][0].value("path", "") ==
          "src/sprites/hero.spr");
    CHECK(debug["resources"][0].value("packed", false) == true);
    CHECK(debug["resources"][0].value("packedSize", 0) ==
          spriteEntry.packedSize);
    CHECK(debug["resources"][0].value("unpackedSize", 0) ==
          spriteEntry.unpackedSize);
    CHECK(debug["resources"][1].value("index", -1) == 1);
    CHECK(debug["resources"][1].value("path", "") == "src/notes.txt");
    CHECK(debug["resources"][1].value("packed", true) == false);

    std::string modifiedSprite = "!type\nmsx1\n#Slot 0\n2...............\n";
    for (int row = 1; row < 16; row++) {
      modifiedSprite += "................\n";
    }
    fixture.addText("src/sprites/hero.spr", modifiedSprite);
    json staleResponse = fixture.callTool("get_compilation_debug", debugArgs,
                                          3);
    CHECK(staleResponse["result"].value("isError", false) == false);
    const json& stale = staleResponse["result"]["structuredContent"];
    CHECK(stale.value("motivo", "") == "compilation_stale");
    CHECK(stale.contains("resources") == false);

    json secondCompile = fixture.callTool("compile_program", args, 4);
    std::string secondId =
        secondCompile["result"]["structuredContent"].value("compilationId",
                                                           "");
    REQUIRE(secondId.size() > 0);
    fixture.addText("src/notes.txt", "changed\n");
    json secondDebugArgs = json::object();
    secondDebugArgs["compilationId"] = secondId;
    json secondStaleResponse =
        fixture.callTool("get_compilation_debug", secondDebugArgs, 5);
    CHECK(secondStaleResponse["result"]["structuredContent"].value("motivo",
                                                                    "") ==
          "compilation_stale");
    CHECK(secondStaleResponse["result"]["structuredContent"]["detalhe"]
              .get<std::string>()
              .find("src/notes.txt") != std::string::npos);
  }
}

// NOLINTEND
