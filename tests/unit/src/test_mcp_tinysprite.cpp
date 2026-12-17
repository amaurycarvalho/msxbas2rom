// NOLINTBEGIN

#include <algorithm>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "test_mcp_support.h"

using nlohmann::json;

namespace {

std::vector<std::string> spriteRows() {
  return std::vector<std::string>(16, std::string(16, '.'));
}

json rowsJson(const std::vector<std::string>& rows) {
  json result = json::array();
  for (std::size_t i = 0; i < rows.size(); i++) result.push_back(rows[i]);
  return result;
}

json slotJson(const std::vector<std::string>& rows) {
  json item = json::object();
  item["rows"] = rowsJson(rows);
  return item;
}

json makeSpriteArgs(const std::string& path, const std::string& type,
                    const std::vector<std::vector<std::string>>& slots) {
  json args = json::object();
  args["path"] = path;
  args["type"] = type;
  json list = json::array();
  for (std::size_t i = 0; i < slots.size(); i++) {
    list.push_back(slotJson(slots[i]));
  }
  args["slots"] = list;
  return args;
}

const json* findTool(const json& tools, const std::string& name) {
  for (std::size_t i = 0; i < tools.size(); i++) {
    if (tools[i].value("name", "") == name) return &tools[i];
  }
  return nullptr;
}

}  // namespace

TEST_SUITE("MCP TinySprite tools") {
  TEST_CASE("TinySprite tools are discoverable with strict schemas") {
    McpTestFixture fixture;
    json response = fixture.request("tools/list", json::object(), 1);
    REQUIRE(response.contains("result"));
    const json& tools = response["result"]["tools"];
    CHECK(tools.size() == 28);

    const json* getTool = findTool(tools, "get_tiny_sprite");
    REQUIRE(getTool != nullptr);
    CHECK((*getTool)["annotations"].value("readOnlyHint", false) == true);
    CHECK((*getTool)["annotations"].value("destructiveHint", true) == false);
    CHECK((*getTool)["annotations"].value("idempotentHint", false) == true);
    CHECK((*getTool)["annotations"].value("openWorldHint", true) == false);
    CHECK((*getTool)["inputSchema"].value("additionalProperties", true) == false);
    CHECK((*getTool)["inputSchema"]["properties"].contains("path"));
    CHECK((*getTool)["inputSchema"]["properties"].contains("slot"));

    const json* writeTool = findTool(tools, "write_tiny_sprite");
    REQUIRE(writeTool != nullptr);
    CHECK((*writeTool)["annotations"].value("readOnlyHint", true) == false);
    CHECK((*writeTool)["annotations"].value("destructiveHint", false) == true);
    CHECK((*writeTool)["annotations"].value("idempotentHint", true) == false);
    CHECK((*writeTool)["annotations"].value("openWorldHint", true) == false);
    CHECK((*writeTool)["inputSchema"]["properties"]["slots"].value("minItems",
                                                                   0) == 1);
    CHECK((*writeTool)["inputSchema"]["properties"]["slots"].value("maxItems",
                                                                   0) == 64);
    CHECK((*writeTool)["inputSchema"]["properties"]["slots"]["items"]
              ["properties"]["rows"]
                  .value("minItems", 0) == 16);
    CHECK((*writeTool)["inputSchema"]["properties"]["slots"]["items"]
              ["properties"]["rows"]
                  .value("maxItems", 0) == 16);

    const json* editTool = findTool(tools, "edit_tiny_sprite");
    REQUIRE(editTool != nullptr);
    CHECK((*editTool)["annotations"].value("readOnlyHint", true) == false);
    CHECK((*editTool)["annotations"].value("destructiveHint", false) == true);
    CHECK((*editTool)["annotations"].value("idempotentHint", true) == false);
    CHECK((*editTool)["annotations"].value("openWorldHint", true) == false);
    const json& operation =
        (*editTool)["inputSchema"]["properties"]["operation"];
    CHECK(operation["properties"]["kind"]["enum"].size() == 4);
    CHECK(operation["required"].size() == 1);
  }

  TEST_CASE("Write, read, and edit TinySprite files through MCP") {
    McpTestFixture fixture;
    std::vector<std::string> rows = spriteRows();
    rows[0] = "1.......2.......";
    std::vector<std::string> second = spriteRows();
    second[15] = "...............F";
    std::vector<std::vector<std::string>> slots;
    slots.push_back(rows);
    slots.push_back(second);

    json writeResponse = fixture.callTool(
        "write_tiny_sprite", makeSpriteArgs("hero.spr", "msx1", slots), 2);
    const json& writeResult = writeResponse["result"];
    CHECK(writeResult.value("isError", false) == false);
    const json& written = writeResult["structuredContent"];
    CHECK(written.value("ok", false) == true);
    CHECK(written.value("path", "") == "hero.spr");
    CHECK(written.value("type", "") == "msx1");
    CHECK(written.value("slotCount", 0) == 2);
    CHECK(written.value("hardwarePatterns", 0) == 3);
    CHECK(written.value("patternLimit", 0) == 64);
    std::string revision = written.value("revision", "");
    REQUIRE(revision.size() > 0);

    std::string content;
    std::string readError;
    REQUIRE(fixture.fs->readText("/ws/hero.spr", content, readError) == true);
    CHECK(content.find("!type\nmsx1\n#Slot 0\n") == 0);
    CHECK(content.find("#Slot 1\n") != std::string::npos);
    CHECK(content[content.size() - 1] == '\n');

    json getArgs = json::object();
    getArgs["path"] = "hero.spr";
    json getResponse = fixture.callTool("get_tiny_sprite", getArgs, 3);
    const json& getResult = getResponse["result"];
    CHECK(getResult.value("isError", false) == false);
    const json& read = getResult["structuredContent"];
    CHECK(read.value("ok", false) == true);
    CHECK(read.value("type", "") == "msx1");
    CHECK(read.value("slotCount", 0) == 2);
    CHECK(read.value("hardwarePatterns", 0) == 3);
    CHECK(read.value("emittedHardwarePatterns", 0) == 3);
    CHECK(read.value("patternLimit", 0) == 64);
    CHECK(read["revision"] == revision);
    REQUIRE(read["slots"].size() == 2);
    CHECK(read["slots"][0].value("index", -1) == 0);
    CHECK(read["slots"][0].value("hardwarePatterns", 0) == 2);
    CHECK(read["slots"][0]["rows"][0] == "1.......2.......");
    REQUIRE(read["slots"][0]["colors"].size() == 2);
    CHECK(read["slots"][0]["colors"][0] == "1");
    CHECK(read["slots"][1].value("index", -1) == 1);
    CHECK(read["slots"][1].value("hardwarePatterns", 0) == 1);
    CHECK(read["warnings"].is_array());

    json selectedArgs = json::object();
    selectedArgs["path"] = "hero.spr";
    selectedArgs["slot"] = 1;
    json selectedResponse =
        fixture.callTool("get_tiny_sprite", selectedArgs, 4);
    const json& selected = selectedResponse["result"]["structuredContent"];
    CHECK(selected.value("slotCount", 0) == 2);
    REQUIRE(selected["slots"].size() == 1);
    CHECK(selected["slots"][0].value("index", -1) == 1);
    CHECK(selected["slots"][0]["rows"][15] == "...............F");

    json editArgs = json::object();
    editArgs["path"] = "hero.spr";
    editArgs["expectedRevision"] = revision;
    json operation = json::object();
    operation["kind"] = "setSlot";
    operation["index"] = 0;
    std::vector<std::string> changedRows = spriteRows();
    changedRows[0] = "3...............";
    operation["rows"] = rowsJson(changedRows);
    editArgs["operation"] = operation;
    json editResponse = fixture.callTool("edit_tiny_sprite", editArgs, 5);
    const json& editResult = editResponse["result"];
    CHECK(editResult.value("isError", false) == false);
    const json& edited = editResult["structuredContent"];
    CHECK(edited.value("ok", false) == true);
    CHECK(edited.value("slotCount", 0) == 2);
    CHECK(edited.value("hardwarePatterns", 0) == 2);
    CHECK(edited.value("revision", "") != revision);

    std::string updatedContent;
    REQUIRE(fixture.fs->readText("/ws/hero.spr", updatedContent, readError) ==
            true);
    CHECK(updatedContent.find("3...............") != std::string::npos);
    CHECK(updatedContent.find("...............F") != std::string::npos);

    json insertArgs = editArgs;
    insertArgs["expectedRevision"] = edited.value("revision", "");
    json insertOp = json::object();
    insertOp["kind"] = "insertSlot";
    insertOp["index"] = 2;
    insertOp["rows"] = rowsJson(spriteRows());
    insertArgs["operation"] = insertOp;
    json insertedResponse = fixture.callTool("edit_tiny_sprite", insertArgs,
                                             6);
    CHECK(insertedResponse["result"]["structuredContent"].value("slotCount",
                                                                 0) == 3);
    std::string insertedRevision =
        insertedResponse["result"]["structuredContent"].value("revision", "");

    json deleteArgs = insertArgs;
    deleteArgs["expectedRevision"] = insertedRevision;
    json deleteOp = json::object();
    deleteOp["kind"] = "deleteSlot";
    deleteOp["index"] = 2;
    deleteArgs["operation"] = deleteOp;
    json deletedResponse = fixture.callTool("edit_tiny_sprite", deleteArgs, 7);
    CHECK(deletedResponse["result"]["structuredContent"].value("slotCount",
                                                                0) == 2);

    json missingRevisionArgs = makeSpriteArgs("hero.spr", "msx1", slots);
    json existsResponse = fixture.callTool("write_tiny_sprite",
                                           missingRevisionArgs, 8);
    CHECK(existsResponse["result"].value("isError", false) == false);
    CHECK(existsResponse["result"]["structuredContent"].value("motivo", "") ==
          "file_exists");
    CHECK(fixture.fs->readText("/ws/hero.spr", content, readError) == true);
    CHECK(content == updatedContent);

    json mismatchArgs = makeSpriteArgs("hero.spr", "msx1", slots);
    mismatchArgs["expectedRevision"] = revision;
    json mismatchResponse =
        fixture.callTool("write_tiny_sprite", mismatchArgs, 9);
    CHECK(mismatchResponse["result"]["structuredContent"].value("motivo", "") ==
          "revision_mismatch");

    json wrongExtensionArgs = makeSpriteArgs("hero.txt", "msx1", slots);
    json wrongExtension = fixture.callTool("write_tiny_sprite",
                                           wrongExtensionArgs, 10);
    CHECK(wrongExtension["result"]["structuredContent"].value("motivo", "") ==
          "invalid_extension");

    json outsideArgs = makeSpriteArgs("../outside.spr", "msx1", slots);
    json outsideResponse =
        fixture.callTool("write_tiny_sprite", outsideArgs, 11);
    CHECK(outsideResponse["result"]["structuredContent"].value("motivo", "") ==
          "path_outside_workspace");

    std::vector<std::string> badRows = spriteRows();
    badRows[0] = "short";
    std::vector<std::vector<std::string>> badSlots;
    badSlots.push_back(badRows);
    json badGrid = fixture.callTool(
        "write_tiny_sprite", makeSpriteArgs("bad.spr", "msx1", badSlots), 12);
    CHECK(badGrid["result"].value("isError", false) == false);
    CHECK(badGrid["result"]["structuredContent"].value("motivo", "") ==
          "invalid_tiny_sprite");
    CHECK(fixture.fs->exists("/ws/bad.spr") == false);

    std::vector<std::vector<std::string>> overflowSlots;
    for (int slot = 0; slot < 5; slot++) {
      std::vector<std::string> overflowRows = spriteRows();
      overflowRows[0] = "123456789ABCDEF.";
      overflowSlots.push_back(overflowRows);
    }
    json overflow = fixture.callTool(
        "write_tiny_sprite",
        makeSpriteArgs("overflow.spr", "msx1", overflowSlots), 13);
    CHECK(overflow["result"].value("isError", false) == false);
    CHECK(overflow["result"]["structuredContent"].value("motivo", "") ==
          "pattern_overflow");
    CHECK(fixture.fs->exists("/ws/overflow.spr") == false);

    json invalidSchema = makeSpriteArgs("hero.spr", "msx1", slots);
    invalidSchema.erase("type");
    json schemaResponse =
        fixture.callTool("write_tiny_sprite", invalidSchema, 14);
    CHECK(schemaResponse["result"].value("isError", false) == false);
    CHECK(schemaResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");
  }

  TEST_CASE("TinySprite read and edit errors are recoverable diagnostics") {
    McpTestFixture fixture;
    fixture.addText("bad.spr", "!type\nmsx1\n#Slot 0\n");
    std::vector<std::string> rows = spriteRows();
    rows[2] = "123";
    fixture.addText("badgrid.spr",
                    "!type\nmsx1\n#Slot 0\n" +
                        [&]() {
                          std::string content;
                          for (int i = 0; i < 16; i++) content += rows[i] + "\n";
                          return content;
                        }());

    json getBad = json::object();
    getBad["path"] = "bad.spr";
    json badResponse = fixture.callTool("get_tiny_sprite", getBad, 20);
    CHECK(badResponse["result"].value("isError", false) == false);
    CHECK(badResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_tiny_sprite");
    CHECK(badResponse["result"]["structuredContent"].value("detalhe", "")
              .size() > 0);

    json getBadGrid = json::object();
    getBadGrid["path"] = "badgrid.spr";
    json badGridResponse =
        fixture.callTool("get_tiny_sprite", getBadGrid, 21);
    CHECK(badGridResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_tiny_sprite");
    CHECK(badGridResponse["result"]["structuredContent"].value("detalhe", "")
              .find("slot 0 row 2") != std::string::npos);

    std::string overflowText = "!type\nmsx1\n";
    for (int slot = 0; slot < 70; slot++) {
      overflowText += "#Slot " + std::to_string(slot) + "\n";
      overflowText += "1000000000000000\n";
      for (int row = 1; row < 16; row++) overflowText += "................\n";
    }
    fixture.addText("overflow.spr", overflowText);
    json getOverflow = json::object();
    getOverflow["path"] = "overflow.spr";
    getOverflow["slot"] = 69;
    json overflowResponse =
        fixture.callTool("get_tiny_sprite", getOverflow, 22);
    const json& overflowStructured =
        overflowResponse["result"]["structuredContent"];
    CHECK(overflowStructured.value("ok", false) == true);
    CHECK(overflowStructured.value("hardwarePatterns", 0) == 70);
    CHECK(overflowStructured.value("emittedHardwarePatterns", 0) == 64);
    CHECK(overflowStructured.value("patternLimit", 0) == 64);
    CHECK(overflowStructured["slots"].size() == 1);
    CHECK(overflowStructured["slots"][0].value("index", -1) == 69);
    bool hasOverflowWarning = false;
    for (std::size_t i = 0; i < overflowStructured["warnings"].size(); i++) {
      if (overflowStructured["warnings"][i]
              .get<std::string>()
              .find("overflow") != std::string::npos) {
        hasOverflowWarning = true;
      }
    }
    CHECK(hasOverflowWarning);

    std::vector<std::vector<std::string>> slots;
    slots.push_back(spriteRows());
    json writeResponse = fixture.callTool(
        "write_tiny_sprite", makeSpriteArgs("edit.spr", "msx1", slots), 23);
    REQUIRE(writeResponse["result"]["structuredContent"].value("ok", false) ==
            true);
    std::string revision =
        writeResponse["result"]["structuredContent"].value("revision", "");

    json editArgs = json::object();
    editArgs["path"] = "edit.spr";
    json deleteOp = json::object();
    deleteOp["kind"] = "deleteSlot";
    deleteOp["index"] = 0;
    editArgs["operation"] = deleteOp;
    json deleteLast = fixture.callTool("edit_tiny_sprite", editArgs, 24);
    CHECK(deleteLast["result"].value("isError", false) == false);
    CHECK(deleteLast["result"]["structuredContent"].value("motivo", "") ==
          "last_slot_cannot_be_deleted");

    editArgs["expectedRevision"] = "wrong";
    editArgs["operation"]["kind"] = "setType";
    editArgs["operation"]["type"] = "msx2";
    editArgs["operation"].erase("index");
    json mismatch = fixture.callTool("edit_tiny_sprite", editArgs, 25);
    CHECK(mismatch["result"].value("isError", false) == false);
    CHECK(mismatch["result"]["structuredContent"].value("motivo", "") ==
          "revision_mismatch");

    json invalidOperation = json::object();
    invalidOperation["path"] = "edit.spr";
    json op = json::object();
    op["kind"] = "setSlot";
    op["index"] = 0;
    invalidOperation["operation"] = op;
    json invalidOpResponse =
        fixture.callTool("edit_tiny_sprite", invalidOperation, 26);
    CHECK(invalidOpResponse["result"].value("isError", false) == false);
    CHECK(invalidOpResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json opExtra = json::object();
    opExtra["path"] = "edit.spr";
    opExtra["operation"] = json::object();
    opExtra["operation"]["kind"] = "setType";
    opExtra["operation"]["type"] = "msx1";
    opExtra["operation"]["index"] = 0;
    json extraResponse = fixture.callTool("edit_tiny_sprite", opExtra, 27);
    CHECK(extraResponse["result"].value("isError", false) == false);

    editArgs["expectedRevision"] = revision;
    editArgs["operation"] = json::object();
    editArgs["operation"]["kind"] = "setType";
    editArgs["operation"]["type"] = "msx2";
    json setTypeResponse = fixture.callTool("edit_tiny_sprite", editArgs, 28);
    CHECK(setTypeResponse["result"].value("isError", false) == false);
    CHECK(setTypeResponse["result"]["structuredContent"].value("ok", false) ==
          true);
    CHECK(setTypeResponse["result"]["structuredContent"].value("type", "") ==
          "msx2");
  }
}

// NOLINTEND
