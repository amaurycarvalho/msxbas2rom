// NOLINTBEGIN

#include <algorithm>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "test_mcp_support.h"

using nlohmann::json;

namespace {

json makeColor(int r, int g, int b) {
  json color = json::object();
  color["r"] = r;
  color["g"] = g;
  color["b"] = b;
  return color;
}

json makeTileJson(const std::string& bits, int fg, int bg) {
  json rows = json::array();
  for (int i = 0; i < 8; i++) {
    json row = json::object();
    row["bits"] = i == 0 ? bits : std::string("00000000");
    row["fg"] = i == 0 ? fg : 0;
    row["bg"] = i == 0 ? bg : 0;
    rows.push_back(row);
  }
  json tile = json::object();
  tile["rows"] = rows;
  return tile;
}

json makePaletteArgs(const std::string& path) {
  json colors = json::array();
  for (int i = 0; i < 16; i++) {
    colors.push_back(makeColor(i % 8, (i + 1) % 8, (i + 2) % 8));
  }
  json args = json::object();
  args["path"] = path;
  args["colors"] = colors;
  return args;
}

json makeTilesetArgs(const std::string& path, int tileCount, int tileLimit) {
  json tiles = json::array();
  for (int i = 0; i < tileCount; i++) {
    tiles.push_back(makeTileJson(i == 0 ? "10100000" : "01000000", i % 16,
                                 (i + 1) % 16));
  }
  json args = json::object();
  args["path"] = path;
  args["tileCount"] = tileCount;
  args["tileLimit"] = tileLimit;
  args["tiles"] = tiles;
  return args;
}

json makeSupertilesArgs(const std::string& path, int count, int width,
                        int height, int limit) {
  json supertiles = json::array();
  for (int i = 0; i < count; i++) {
    json grid = json::array();
    for (int y = 0; y < height; y++) {
      json row = json::array();
      for (int x = 0; x < width; x++) {
        row.push_back((i + x + y) % 4);
      }
      grid.push_back(row);
    }
    json item = json::object();
    item["grid"] = grid;
    supertiles.push_back(item);
  }
  json args = json::object();
  args["path"] = path;
  args["count"] = count;
  args["gridWidth"] = width;
  args["gridHeight"] = height;
  args["limit"] = limit;
  args["supertiles"] = supertiles;
  return args;
}

json makeMapArgs(const std::string& path, int width, int height) {
  json rows = json::array();
  for (int y = 0; y < height; y++) {
    json row = json::array();
    for (int x = 0; x < width; x++) {
      row.push_back((x + y) % 4);
    }
    rows.push_back(row);
  }
  json args = json::object();
  args["path"] = path;
  args["width"] = width;
  args["height"] = height;
  args["rows"] = rows;
  return args;
}

const json* findTool(const json& tools, const std::string& name) {
  for (std::size_t i = 0; i < tools.size(); i++) {
    if (tools[i].value("name", "") == name) return &tools[i];
  }
  return nullptr;
}

void requireRecoverable(const json& response, const std::string& motivo) {
  const json& result = response["result"];
  CHECK(result.value("isError", false) == false);
  const json& structured = result["structuredContent"];
  CHECK(structured.value("ok", true) == false);
  CHECK(structured.value("motivo", "") == motivo);
  CHECK(structured.value("detalhe", "").size() > 0);
  CHECK(structured.value("dica", "").size() > 0);
}

}  // namespace

TEST_SUITE("MCP MTF tools") {
  TEST_CASE("MTF tools are discoverable in alphabetical order with schemas") {
    McpTestFixture fixture;
    json response = fixture.request("tools/list", json::object(), 1);
    REQUIRE(response.contains("result"));
    const json& tools = response["result"]["tools"];
    CHECK(tools.size() == 28);
    std::vector<std::string> names;
    for (std::size_t i = 0; i < tools.size(); i++) {
      names.push_back(tools[i].value("name", ""));
    }
    std::vector<std::string> sorted = names;
    std::sort(sorted.begin(), sorted.end());
    CHECK(names == sorted);

    const char* getTools[] = {"get_mtf_palette", "get_mtf_tileset",
                              "get_mtf_supertiles", "get_mtf_map"};
    const char* writeTools[] = {"write_mtf_palette", "write_mtf_tileset",
                                "write_mtf_supertiles", "write_mtf_map"};
    const char* editTools[] = {"edit_mtf_palette", "edit_mtf_tileset",
                               "edit_mtf_supertiles", "edit_mtf_map"};
    for (std::size_t i = 0; i < 4; i++) {
      const json* getTool = findTool(tools, getTools[i]);
      REQUIRE(getTool != nullptr);
      CHECK((*getTool)["annotations"].value("readOnlyHint", false) == true);
      CHECK((*getTool)["annotations"].value("destructiveHint", true) == false);
      CHECK((*getTool)["annotations"].value("idempotentHint", false) == true);
      CHECK((*getTool)["annotations"].value("openWorldHint", true) == false);
      CHECK((*getTool)["inputSchema"].value("additionalProperties", true) ==
            false);

      const json* writeTool = findTool(tools, writeTools[i]);
      REQUIRE(writeTool != nullptr);
      CHECK((*writeTool)["annotations"].value("readOnlyHint", true) == false);
      CHECK((*writeTool)["annotations"].value("destructiveHint", false) ==
            true);
      CHECK((*writeTool)["annotations"].value("idempotentHint", true) ==
            false);
      CHECK((*writeTool)["annotations"].value("openWorldHint", true) ==
            false);
      CHECK((*writeTool)["inputSchema"].value("additionalProperties", true) ==
            false);

      const json* editTool = findTool(tools, editTools[i]);
      REQUIRE(editTool != nullptr);
      CHECK((*editTool)["annotations"].value("readOnlyHint", true) == false);
      CHECK((*editTool)["annotations"].value("destructiveHint", false) ==
            true);
      CHECK((*editTool)["annotations"].value("idempotentHint", true) ==
            false);
      CHECK((*editTool)["annotations"].value("openWorldHint", true) ==
            false);
      CHECK((*editTool)["inputSchema"].value("additionalProperties", true) ==
            false);
      CHECK((*editTool)["inputSchema"]["properties"].contains("operation"));
    }
  }

  TEST_CASE("Schema validation rejects invalid MTF arguments") {
    McpTestFixture fixture;
    json missingPath = json::object();
    json response = fixture.callTool("get_mtf_palette", missingPath, 2);
    CHECK(response["result"].value("isError", false) == false);
    CHECK(response["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json paletteArgs = makePaletteArgs("gfx.SC4Pal");
    paletteArgs["colors"][0]["r"] = 8;
    response = fixture.callTool("write_mtf_palette", paletteArgs, 3);
    CHECK(response["result"].value("isError", false) == false);
    CHECK(response["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json badOperation = json::object();
    badOperation["path"] = "gfx.SC4Pal";
    json operation = json::object();
    operation["kind"] = "setColor";
    operation["index"] = 1;
    badOperation["operation"] = operation;
    response = fixture.callTool("edit_mtf_palette", badOperation, 4);
    CHECK(response["result"].value("isError", false) == false);
    CHECK(response["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    operation = json::object();
    operation["kind"] = "setTile";
    operation["index"] = 0;
    badOperation["path"] = "gfx.SC4Tiles";
    badOperation["operation"] = operation;
    response = fixture.callTool("edit_mtf_tileset", badOperation, 5);
    CHECK(response["result"].value("isError", false) == false);
    CHECK(response["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json unknownField = makePaletteArgs("gfx.SC4Pal");
    unknownField["extra"] = true;
    response = fixture.callTool("write_mtf_palette", unknownField, 6);
    CHECK(response["result"].value("isError", false) == false);
  }

  TEST_CASE("Palette and tileset tools read, write, edit, and guard revisions") {
    McpTestFixture fixture;
    json writePalette = fixture.callTool(
        "write_mtf_palette", makePaletteArgs("gfx.SC4Pal"), 10);
    const json& paletteWritten =
        writePalette["result"]["structuredContent"];
    CHECK(paletteWritten.value("ok", false) == true);
    CHECK(paletteWritten.value("path", "") == "gfx.SC4Pal");
    CHECK(paletteWritten.value("colorCount", 0) == 16);
    std::string paletteRevision = paletteWritten.value("revision", "");
    REQUIRE(paletteRevision.size() > 0);

    json readPaletteArgs = json::object();
    readPaletteArgs["path"] = "gfx.SC4Pal";
    json paletteRead = fixture.callTool("get_mtf_palette", readPaletteArgs, 11);
    const json& paletteStructured =
        paletteRead["result"]["structuredContent"];
    CHECK(paletteStructured.value("ok", false) == true);
    CHECK(paletteStructured.value("revision", "") == paletteRevision);
    CHECK(paletteStructured["colors"].size() == 16);
    CHECK(paletteStructured["colors"][5].value("r", 0) == 5);
    CHECK(paletteStructured["colors"][5].value("g", 0) == 6);
    CHECK(paletteStructured["warnings"].is_array());

    json editPaletteArgs = json::object();
    editPaletteArgs["path"] = "gfx.SC4Pal";
    editPaletteArgs["expectedRevision"] = paletteRevision;
    json paletteOp = json::object();
    paletteOp["kind"] = "setColor";
    paletteOp["index"] = 4;
    paletteOp["color"] = makeColor(7, 1, 2);
    editPaletteArgs["operation"] = paletteOp;
    json paletteEdit =
        fixture.callTool("edit_mtf_palette", editPaletteArgs, 12);
    const json& paletteEdited =
        paletteEdit["result"]["structuredContent"];
    CHECK(paletteEdited.value("ok", false) == true);
    CHECK(paletteEdited.value("revision", "") != paletteRevision);

    json multiOp = json::object();
    multiOp["kind"] = "setColors";
    json entries = json::array();
    json entry0 = json::object();
    entry0["index"] = 0;
    entry0["color"] = makeColor(2, 2, 2);
    json entry1 = json::object();
    entry1["index"] = 15;
    entry1["r"] = 3;
    entry1["g"] = 3;
    entry1["b"] = 3;
    entries.push_back(entry0);
    entries.push_back(entry1);
    multiOp["entries"] = entries;
    editPaletteArgs["operation"] = multiOp;
    editPaletteArgs["expectedRevision"] =
        paletteEdited.value("revision", "");
    json paletteMulti =
        fixture.callTool("edit_mtf_palette", editPaletteArgs, 13);
    CHECK(paletteMulti["result"]["structuredContent"].value("ok", false) ==
          true);

    json staleEditArgs = editPaletteArgs;
    staleEditArgs["operation"] = paletteOp;
    staleEditArgs["expectedRevision"] = paletteRevision;
    json staleResponse =
        fixture.callTool("edit_mtf_palette", staleEditArgs, 14);
    requireRecoverable(staleResponse, "revision_mismatch");

    json duplicatePalette =
        fixture.callTool("write_mtf_palette", makePaletteArgs("gfx.SC4Pal"),
                         15);
    requireRecoverable(duplicatePalette, "file_exists");

    json tilesetWriteArgs = makeTilesetArgs("gfx.SC4Tiles", 2, 4);
    json tilesetWrite =
        fixture.callTool("write_mtf_tileset", tilesetWriteArgs, 16);
    const json& tilesetStructured =
        tilesetWrite["result"]["structuredContent"];
    CHECK(tilesetStructured.value("ok", false) == true);
    CHECK(tilesetStructured.value("tileCount", 0) == 2);
    CHECK(tilesetStructured.value("tileLimit", 0) == 4);
    std::string tilesetRevision = tilesetStructured.value("revision", "");

    json getTilesetArgs = json::object();
    getTilesetArgs["path"] = "gfx.SC4Tiles";
    getTilesetArgs["tile"] = 0;
    json tilesetRead = fixture.callTool("get_mtf_tileset", getTilesetArgs, 17);
    const json& tilesetReadStructured =
        tilesetRead["result"]["structuredContent"];
    CHECK(tilesetReadStructured.value("ok", false) == true);
    CHECK(tilesetReadStructured["tiles"].size() == 1);
    CHECK(tilesetReadStructured["tiles"][0]["rows"][0].value("bits", "") ==
          "10100000");
    CHECK(tilesetReadStructured["tiles"][0]["rows"][0].value("fg", -1) == 0);
    CHECK(tilesetReadStructured["tiles"][0]["rows"][0].value("bg", -1) == 1);

    json editTilesetArgs = json::object();
    editTilesetArgs["path"] = "gfx.SC4Tiles";
    editTilesetArgs["expectedRevision"] = tilesetRevision;
    json setTileOp = json::object();
    setTileOp["kind"] = "setTile";
    setTileOp["index"] = 1;
    setTileOp["tile"] = makeTileJson("11110000", 3, 4);
    editTilesetArgs["operation"] = setTileOp;
    json tilesetEdit =
        fixture.callTool("edit_mtf_tileset", editTilesetArgs, 18);
    const json& tilesetEdited = tilesetEdit["result"]["structuredContent"];
    CHECK(tilesetEdited.value("ok", false) == true);
    CHECK(tilesetEdited.value("revision", "") != tilesetRevision);

    json insertOp = json::object();
    insertOp["kind"] = "insertTile";
    insertOp["index"] = 0;
    insertOp["tile"] = makeTileJson("00001111", 1, 2);
    editTilesetArgs["operation"] = insertOp;
    editTilesetArgs["expectedRevision"] =
        tilesetEdited.value("revision", "");
    json tilesetInsert =
        fixture.callTool("edit_mtf_tileset", editTilesetArgs, 19);
    const json& insertStructured =
        tilesetInsert["result"]["structuredContent"];
    CHECK(insertStructured.value("ok", false) == true);
    CHECK(insertStructured.value("tileCount", 0) == 3);
    CHECK(insertStructured["relatedFiles"].is_array());

    json badExtension = json::object();
    badExtension["path"] = "gfx.sc4pal";
    json extensionResponse = fixture.callTool(
        "write_mtf_palette", makePaletteArgs("gfx.sc4pal"), 20);
    requireRecoverable(extensionResponse, "invalid_extension");

    json escape = json::object();
    escape["path"] = "../escape.SC4Pal";
    json escapeResponse =
        fixture.callTool("get_mtf_palette", escape, 21);
    requireRecoverable(escapeResponse, "path_outside_workspace");

    fixture.addBinary("bad.SC4Tiles", std::vector<unsigned char>{1, 2, 3});
    json malformed = json::object();
    malformed["path"] = "bad.SC4Tiles";
    json malformedResponse =
        fixture.callTool("get_mtf_tileset", malformed, 22);
    requireRecoverable(malformedResponse, "invalid_tileset");
  }

  TEST_CASE("Supertile and map tools update siblings and enforce bounds") {
    McpTestFixture fixture;
    REQUIRE(fixture
                .callTool("write_mtf_palette",
                          makePaletteArgs("gfx.SC4Pal"), 30)["result"]
                .value("isError", false) == false);
    json tilesetArgs = makeTilesetArgs("gfx.SC4Tiles", 4, 4);
    REQUIRE(fixture.callTool("write_mtf_tileset", tilesetArgs, 31)["result"]
                .value("isError", false) == false);

    json supertilesArgs = makeSupertilesArgs("gfx.SC4Super", 3, 2, 2, 4);
    supertilesArgs["supertiles"][0]["grid"][0][0] = 1;
    supertilesArgs["supertiles"][0]["grid"][0][1] = 3;
    json superWrite = fixture.callTool("write_mtf_supertiles",
                                       supertilesArgs, 32);
    const json& superStructured =
        superWrite["result"]["structuredContent"];
    CHECK(superStructured.value("ok", false) == true);
    CHECK(superStructured.value("count", 0) == 3);
    CHECK(superStructured.value("gridWidth", 0) == 2);
    CHECK(superStructured.value("gridHeight", 0) == 2);
    std::string superRevision = superStructured.value("revision", "");

    json superReadArgs = json::object();
    superReadArgs["path"] = "gfx.SC4Super";
    superReadArgs["offset"] = 0;
    superReadArgs["pageSize"] = 2;
    json superRead = fixture.callTool("get_mtf_supertiles", superReadArgs, 33);
    const json& superReadStructured =
        superRead["result"]["structuredContent"];
    CHECK(superReadStructured.value("ok", false) == true);
    CHECK(superReadStructured["supertiles"].size() == 2);
    CHECK(superReadStructured.value("hasNext", false) == true);
    CHECK(superReadStructured.value("nextOffset", 0) == 2);
    CHECK(superReadStructured["supertiles"][0].value("index", -1) == 0);
    CHECK(superReadStructured["supertiles"][0]["grid"].size() == 2);

    json superIndexArgs = json::object();
    superIndexArgs["path"] = "gfx.SC4Super";
    superIndexArgs["index"] = 1;
    json superIndex =
        fixture.callTool("get_mtf_supertiles", superIndexArgs, 34);
    CHECK(superIndex["result"]["structuredContent"]["supertiles"].size() == 1);
    superIndexArgs["offset"] = 0;
    json conflict =
        fixture.callTool("get_mtf_supertiles", superIndexArgs, 35);
    CHECK(conflict["result"].value("isError", false) == false);
    CHECK(conflict["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json mapArgs = makeMapArgs("gfx.SC4Map", 2, 2);
    mapArgs["rows"][0][0] = 2;
    json mapWrite = fixture.callTool("write_mtf_map", mapArgs, 36);
    const json& mapStructured = mapWrite["result"]["structuredContent"];
    CHECK(mapStructured.value("ok", false) == true);
    CHECK(mapStructured.value("mapWidth", 0) == 2);
    CHECK(mapStructured.value("mapHeight", 0) == 2);
    CHECK(mapStructured.value("indexByteSize", 0) == 1);
    CHECK(mapStructured.value("tileWidth", 0) == 4);
    CHECK(mapStructured.value("tileHeight", 0) == 4);
    CHECK(mapStructured["siblingSupertiles"].value("count", 0) == 3);
    std::string mapRevision = mapStructured.value("revision", "");

    json mapReadArgs = json::object();
    mapReadArgs["path"] = "gfx.SC4Map";
    mapReadArgs["x"] = 0;
    mapReadArgs["y"] = 0;
    mapReadArgs["width"] = 1;
    mapReadArgs["height"] = 1;
    json mapRead = fixture.callTool("get_mtf_map", mapReadArgs, 37);
    const json& mapReadStructured = mapRead["result"]["structuredContent"];
    CHECK(mapReadStructured.value("ok", false) == true);
    CHECK(mapReadStructured["window"].value("width", 0) == 1);
    CHECK(mapReadStructured["rows"].size() == 1);
    CHECK(mapReadStructured["rows"][0][0].get<int>() == 2);
    CHECK(mapReadStructured.value("hasMore", false) == true);
    CHECK(mapReadStructured.value("nextY", 0) == 1);

    json insertSuper = json::object();
    insertSuper["kind"] = "insertSupertile";
    insertSuper["index"] = 1;
    json grid = json::array();
    grid.push_back(json::array({0, 1}));
    grid.push_back(json::array({2, 3}));
    insertSuper["grid"] = grid;
    json superEditArgs = json::object();
    superEditArgs["path"] = "gfx.SC4Super";
    superEditArgs["expectedRevision"] = superRevision;
    superEditArgs["operation"] = insertSuper;
    json superEdit =
        fixture.callTool("edit_mtf_supertiles", superEditArgs, 38);
    const json& superEdited = superEdit["result"]["structuredContent"];
    CHECK(superEdited.value("ok", false) == true);
    CHECK(superEdited.value("count", 0) == 4);
    REQUIRE(superEdited["relatedFiles"].size() == 1);
    CHECK(superEdited["relatedFiles"][0].value("path", "") == "gfx.SC4Map");
    CHECK(superEdited["relatedFiles"][0].value("role", "") == "siblingMap");

    mapReadArgs["x"] = 0;
    mapReadArgs["y"] = 0;
    mapReadArgs["width"] = 2;
    mapReadArgs["height"] = 2;
    json shiftedMap = fixture.callTool("get_mtf_map", mapReadArgs, 39);
    CHECK(shiftedMap["result"]["structuredContent"]["rows"][0][0].get<int>() ==
          3);

    json deleteReferenced = json::object();
    deleteReferenced["kind"] = "deleteSupertile";
    deleteReferenced["index"] = 3;
    superEditArgs["expectedRevision"] =
        superEdited.value("revision", "");
    superEditArgs["operation"] = deleteReferenced;
    json referencedResponse =
        fixture.callTool("edit_mtf_supertiles", superEditArgs, 40);
    requireRecoverable(referencedResponse, "referenced_item");

    json deleteWithReplacement = deleteReferenced;
    deleteWithReplacement["replacement"] = 0;
    superEditArgs["operation"] = deleteWithReplacement;
    json deleteResponse =
        fixture.callTool("edit_mtf_supertiles", superEditArgs, 41);
    CHECK(deleteResponse["result"]["structuredContent"].value("ok", false) ==
          true);

    json staleArgs = superEditArgs;
    staleArgs["expectedRevision"] = superRevision;
    json staleResponse =
        fixture.callTool("edit_mtf_supertiles", staleArgs, 42);
    requireRecoverable(staleResponse, "revision_mismatch");

    json mapEditArgs = json::object();
    mapEditArgs["path"] = "gfx.SC4Map";
    mapEditArgs["expectedRevision"] =
        deleteResponse["result"]["structuredContent"]["relatedFiles"][0]
            .value("revision", "");
    json setCell = json::object();
    setCell["kind"] = "setCell";
    setCell["x"] = 1;
    setCell["y"] = 1;
    setCell["value"] = 2;
    mapEditArgs["operation"] = setCell;
    json cellEdit = fixture.callTool("edit_mtf_map", mapEditArgs, 43);
    CHECK(cellEdit["result"]["structuredContent"].value("ok", false) == true);
    std::string currentMapRevision =
        cellEdit["result"]["structuredContent"].value("revision", "");
    mapEditArgs["expectedRevision"] = currentMapRevision;

    json fillRect = json::object();
    fillRect["kind"] = "fillRect";
    fillRect["x"] = 0;
    fillRect["y"] = 0;
    fillRect["width"] = 2;
    fillRect["height"] = 1;
    fillRect["value"] = 1;
    mapEditArgs["operation"] = fillRect;
    json rectEdit = fixture.callTool("edit_mtf_map", mapEditArgs, 44);
    CHECK(rectEdit["result"]["structuredContent"].value("ok", false) == true);
    mapEditArgs["expectedRevision"] =
        rectEdit["result"]["structuredContent"].value("revision", "");

    json setCells = json::object();
    setCells["kind"] = "setCells";
    json cells = json::array();
    json c0 = json::object();
    c0["x"] = 1;
    c0["y"] = 0;
    c0["value"] = 0;
    cells.push_back(c0);
    setCells["cells"] = cells;
    mapEditArgs["operation"] = setCells;
    json cellsEdit = fixture.callTool("edit_mtf_map", mapEditArgs, 45);
    CHECK(cellsEdit["result"]["structuredContent"].value("ok", false) == true);
    mapEditArgs["expectedRevision"] =
        cellsEdit["result"]["structuredContent"].value("revision", "");

    json resize = json::object();
    resize["kind"] = "resize";
    resize["width"] = 1;
    resize["height"] = 1;
    mapEditArgs["operation"] = resize;
    json resizeEdit = fixture.callTool("edit_mtf_map", mapEditArgs, 46);
    const json& resized = resizeEdit["result"]["structuredContent"];
    CHECK(resized.value("ok", false) == true);
    CHECK(resized.value("mapWidth", 0) == 1);
    CHECK(resized.value("mapHeight", 0) == 1);
    mapEditArgs["expectedRevision"] = resized.value("revision", "");

    json outOfRange = json::object();
    outOfRange["kind"] = "setCell";
    outOfRange["x"] = 0;
    outOfRange["y"] = 0;
    outOfRange["value"] = 99;
    mapEditArgs["operation"] = outOfRange;
    json outOfRangeResponse =
        fixture.callTool("edit_mtf_map", mapEditArgs, 47);
    requireRecoverable(outOfRangeResponse, "index_out_of_range");

    json badMapWrite = makeMapArgs("bad.SC4Map", 1, 1);
    badMapWrite["rows"][0][0] = 99;
    json badMapResponse =
        fixture.callTool("write_mtf_map", badMapWrite, 48);
    requireRecoverable(badMapResponse, "sibling_missing");

    fixture.addBinary("bad.SC4Map", std::vector<unsigned char>(9, 0));
    json mapMissingSibling = json::object();
    mapMissingSibling["path"] = "bad.SC4Map";
    json missingSiblingResponse =
        fixture.callTool("get_mtf_map", mapMissingSibling, 49);
    requireRecoverable(missingSiblingResponse, "sibling_missing");
  }

  TEST_CASE("Supertile insertion crosses 255 index boundary through MCP") {
    McpTestFixture fixture;
    json superArgs = makeSupertilesArgs("wide.SC4Super", 255, 1, 1, 256);
    json superWrite =
        fixture.callTool("write_mtf_supertiles", superArgs, 50);
    REQUIRE(superWrite["result"]["structuredContent"].value("ok", false) ==
            true);
    json mapArgs = makeMapArgs("wide.SC4Map", 1, 1);
    mapArgs["rows"][0][0] = 254;
    json mapWrite = fixture.callTool("write_mtf_map", mapArgs, 51);
    REQUIRE(mapWrite["result"]["structuredContent"].value("ok", false) ==
            true);
    CHECK(mapWrite["result"]["structuredContent"].value("indexByteSize", 0) ==
          1);

    json insertOp = json::object();
    insertOp["kind"] = "insertSupertile";
    insertOp["index"] = 0;
    json grid = json::array();
    grid.push_back(json::array({0}));
    insertOp["grid"] = grid;
    json editArgs = json::object();
    editArgs["path"] = "wide.SC4Super";
    editArgs["expectedRevision"] =
        superWrite["result"]["structuredContent"].value("revision", "");
    editArgs["operation"] = insertOp;
    json insertResponse =
        fixture.callTool("edit_mtf_supertiles", editArgs, 52);
    const json& edited = insertResponse["result"]["structuredContent"];
    CHECK(edited.value("ok", false) == true);
    CHECK(edited.value("count", 0) == 256);
    REQUIRE(edited["relatedFiles"].size() == 1);
    CHECK(edited["relatedFiles"][0].value("path", "") == "wide.SC4Map");

    json readMap = json::object();
    readMap["path"] = "wide.SC4Map";
    json mapRead = fixture.callTool("get_mtf_map", readMap, 53);
    const json& readStructured = mapRead["result"]["structuredContent"];
    CHECK(readStructured.value("indexByteSize", 0) == 2);
    CHECK(readStructured["rows"][0][0].get<int>() == 255);

    json deleteOp = json::object();
    deleteOp["kind"] = "deleteSupertile";
    deleteOp["index"] = 0;
    editArgs["expectedRevision"] = edited.value("revision", "");
    editArgs["operation"] = deleteOp;
    json deleteResponse =
        fixture.callTool("edit_mtf_supertiles", editArgs, 54);
    CHECK(deleteResponse["result"]["structuredContent"].value("ok", false) ==
          true);
    json mapReadAgain = fixture.callTool("get_mtf_map", readMap, 55);
    CHECK(mapReadAgain["result"]["structuredContent"].value("indexByteSize", 0) ==
          1);
  }
}


TEST_SUITE("MCP MTF compilation workflow") {
  TEST_CASE("Authored MTF files compile, expose resource indices, and go stale") {
    McpTestFixture fixture;
    fixture.addText("game.bas",
                    "FILE \"game.SC4Pal\"\n"
                    "FILE \"game.SC4Tiles\"\n"
                    "FILE \"game.SC4Map\"\n"
                    "10 SCREEN 2\n"
                    "20 CMD MTF 0\n"
                    "30 CMD MTF 1\n"
                    "40 CMD MTF 2\n"
                    "50 END\n");

    json paletteWrite =
        fixture.callTool("write_mtf_palette", makePaletteArgs("game.SC4Pal"),
                         60);
    REQUIRE(paletteWrite["result"]["structuredContent"].value("ok", false) ==
            true);
    json tilesetWrite =
        fixture.callTool("write_mtf_tileset",
                         makeTilesetArgs("game.SC4Tiles", 2, 2), 61);
    REQUIRE(tilesetWrite["result"]["structuredContent"].value("ok", false) ==
            true);
    json superArgs = makeSupertilesArgs("game.SC4Super", 2, 1, 1, 2);
    superArgs["supertiles"][0]["grid"][0][0] = 0;
    superArgs["supertiles"][1]["grid"][0][0] = 1;
    json superWrite =
        fixture.callTool("write_mtf_supertiles", superArgs, 62);
    REQUIRE(superWrite["result"]["structuredContent"].value("ok", false) ==
            true);
    json mapArgs = makeMapArgs("game.SC4Map", 1, 1);
    mapArgs["rows"][0][0] = 0;
    json mapWrite = fixture.callTool("write_mtf_map", mapArgs, 63);
    REQUIRE(mapWrite["result"]["structuredContent"].value("ok", false) ==
            true);

    json compileArgs = json::object();
    compileArgs["path"] = "game.bas";
    compileArgs["symbols"] = "none";
    json compiled = fixture.callTool("compile_program", compileArgs, 64);
    const json& compiledStructured =
        compiled["result"]["structuredContent"];
    CHECK(compiledStructured.value("ok", false) == true);
    std::string compilationId =
        compiledStructured.value("compilationId", "");
    REQUIRE(compilationId.size() > 0);

    json debugArgs = json::object();
    debugArgs["compilationId"] = compilationId;
    json debug = fixture.callTool("get_compilation_debug", debugArgs, 65);
    const json& debugStructured = debug["result"]["structuredContent"];
    CHECK(debugStructured.value("ok", false) == true);
    const json& resources = debugStructured["resources"];
    REQUIRE(resources.size() == 3);
    CHECK(resources[0].value("index", -1) == 0);
    CHECK(resources[0].value("path", "") == "game.SC4Pal");
    CHECK(resources[1].value("index", -1) == 1);
    CHECK(resources[1].value("path", "") == "game.SC4Tiles");
    CHECK(resources[2].value("index", -1) == 2);
    CHECK(resources[2].value("path", "") == "game.SC4Map");
    for (std::size_t i = 0; i < resources.size(); i++) {
      CHECK(resources[i].value("path", "").find("SC4Super") ==
            std::string::npos);
    }

    std::string mapRevision =
        mapWrite["result"]["structuredContent"].value("revision", "");
    json editMapArgs = json::object();
    editMapArgs["path"] = "game.SC4Map";
    editMapArgs["expectedRevision"] = mapRevision;
    json op = json::object();
    op["kind"] = "setCell";
    op["x"] = 0;
    op["y"] = 0;
    op["value"] = 1;
    editMapArgs["operation"] = op;
    json mapEdit = fixture.callTool("edit_mtf_map", editMapArgs, 66);
    const json& mapEdited = mapEdit["result"]["structuredContent"];
    CHECK(mapEdited.value("ok", false) == true);
    CHECK(mapEdited.value("revision", "") != mapRevision);

    json paletteOp = json::object();
    paletteOp["kind"] = "setColor";
    paletteOp["index"] = 0;
    paletteOp["color"] = makeColor(1, 2, 3);
    json editPaletteArgs = json::object();
    editPaletteArgs["path"] = "game.SC4Pal";
    editPaletteArgs["expectedRevision"] =
        paletteWrite["result"]["structuredContent"].value("revision", "");
    editPaletteArgs["operation"] = paletteOp;
    json paletteEdit =
        fixture.callTool("edit_mtf_palette", editPaletteArgs, 67);
    REQUIRE(paletteEdit["result"]["structuredContent"].value("ok", false) ==
            true);

    json staleDebug = fixture.callTool("get_compilation_debug", debugArgs,
                                       68);
    const json& staleStructured =
        staleDebug["result"]["structuredContent"];
    CHECK(staleStructured.value("ok", true) == false);
    CHECK(staleStructured.value("motivo", "") == "compilation_stale");
  }
}

// NOLINTEND
