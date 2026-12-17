// NOLINTBEGIN

#include <memory>
#include <string>
#include <vector>

#include "build_options.h"
#include "build_options_resolver.h"
#include "compilation_request.h"
#include "compilation_result.h"
#include "compilation_use_case.h"
#include "doctest/doctest.h"
#include "in_memory_resource_content_source.h"
#include "mtf_codec.h"
#include "resource_factory.h"
#include "test_support.h"

namespace {

MtfPalette makePalette() {
  MtfPalette palette;
  for (int i = 0; i < 16; i++) {
    palette.colors.push_back(MtfColor(i % 8, (i + 1) % 8, (i + 2) % 8));
  }
  return palette;
}

MtfTile makeTile(unsigned char pattern, int fg, int bg) {
  MtfTile tile;
  for (int row = 0; row < 8; row++) {
    MtfTileRow value;
    value.bits = "00000000";
    if (row == 0) {
      for (int bit = 0; bit < 8; bit++) {
        value.bits[static_cast<std::size_t>(bit)] =
            (pattern & (1 << (7 - bit))) ? '1' : '0';
      }
    }
    value.fg = fg;
    value.bg = bg;
    tile.rows.push_back(value);
  }
  return tile;
}

MtfTileset makeTileset() {
  MtfTileset tileset;
  tileset.tileCount = 2;
  tileset.tileLimit = 2;
  tileset.tiles.push_back(makeTile(0xA0, 1, 2));
  tileset.tiles.push_back(makeTile(0x50, 3, 4));
  return tileset;
}

MtfSupertiles makeSupertiles() {
  MtfSupertiles supertiles;
  supertiles.count = 2;
  supertiles.gridWidth = 2;
  supertiles.gridHeight = 2;
  supertiles.limit = 2;
  MtfSupertile first;
  first.tiles.push_back(1);
  first.tiles.push_back(2);
  first.tiles.push_back(3);
  first.tiles.push_back(4);
  supertiles.supertiles.push_back(first);
  MtfSupertile second;
  second.tiles.push_back(5);
  second.tiles.push_back(6);
  second.tiles.push_back(7);
  second.tiles.push_back(8);
  supertiles.supertiles.push_back(second);
  return supertiles;
}

MtfMap makeMap() {
  MtfMap map;
  map.width = 2;
  map.height = 1;
  map.cells.push_back(1);
  map.cells.push_back(0);
  return map;
}

std::vector<unsigned char> encodePaletteBytes() {
  std::vector<unsigned char> bytes;
  WorkspaceError error;
  REQUIRE(encodeMtfPalette(makePalette(), bytes, error) == true);
  return bytes;
}

std::vector<unsigned char> encodeTilesetBytes() {
  std::vector<unsigned char> bytes;
  WorkspaceError error;
  REQUIRE(encodeMtfTileset(makeTileset(), bytes, error) == true);
  return bytes;
}

std::vector<unsigned char> encodeSupertilesBytes() {
  std::vector<unsigned char> bytes;
  WorkspaceError error;
  REQUIRE(encodeMtfSupertiles(makeSupertiles(), bytes, error) == true);
  return bytes;
}

std::vector<unsigned char> encodeMapBytes() {
  MtfSupertilesReference reference;
  reference.count = 2;
  reference.gridWidth = 2;
  reference.gridHeight = 2;
  reference.indexByteSize = 1;
  std::vector<unsigned char> bytes;
  WorkspaceError error;
  REQUIRE(encodeMtfMap(makeMap(), reference, bytes, error) == true);
  return bytes;
}

}  // namespace

TEST_SUITE("MTF compiler compatibility") {
  TEST_CASE("Authored MTF files load through compiler resource readers") {
    std::vector<unsigned char> paletteBytes = encodePaletteBytes();
    std::vector<unsigned char> tilesetBytes = encodeTilesetBytes();
    std::vector<unsigned char> superBytes = encodeSupertilesBytes();
    std::vector<unsigned char> mapBytes = encodeMapBytes();

    auto source = std::make_shared<InMemoryResourceContentSource>();
    source->addBinary("game.SC4Pal", paletteBytes);
    source->addBinary("game.SC4Tiles", tilesetBytes);
    source->addBinary("game.SC4Super", superBytes);
    source->addBinary("game.SC4Map", mapBytes);

    ResourceFactory factory(source);
    std::shared_ptr<ResourceReader> paletteReader =
        factory.create("game.SC4Pal");
    REQUIRE(paletteReader.get() != nullptr);
    REQUIRE(paletteReader->load() == true);
    REQUIRE(paletteReader->data.size() == 1);
    REQUIRE(paletteReader->data[0].size() == 1 + paletteBytes.size());
    CHECK(paletteReader->data[0][0] == 0);
    for (std::size_t i = 0; i < paletteBytes.size(); i++) {
      CHECK(paletteReader->data[0][1 + i] == paletteBytes[i]);
    }

    std::shared_ptr<ResourceReader> tilesetReader =
        factory.create("game.SC4Tiles");
    REQUIRE(tilesetReader.get() != nullptr);
    REQUIRE(tilesetReader->load() == true);
    REQUIRE(tilesetReader->data.size() == 1);
    REQUIRE(tilesetReader->data[0].size() == 1 + tilesetBytes.size());
    CHECK(tilesetReader->data[0][0] == 1);
    for (std::size_t i = 0; i < tilesetBytes.size(); i++) {
      CHECK(tilesetReader->data[0][1 + i] == tilesetBytes[i]);
    }

    std::shared_ptr<ResourceReader> mapReader =
        factory.create("game.SC4Map");
    REQUIRE(mapReader.get() != nullptr);
    REQUIRE(mapReader->load() == true);
    REQUIRE(mapReader->data.size() == 3);
    CHECK(mapReader->data[0][0] == 2);
    CHECK(mapReader->data[0][1] == 4);
    CHECK(mapReader->data[0][2] == 0);
    CHECK(mapReader->data[0][3] == 2);
    CHECK(mapReader->data[0][4] == 0);
    for (std::size_t i = 5; i < mapReader->data[0].size(); i++) {
      CHECK(mapReader->data[0][i] == 0);
    }
    REQUIRE(mapReader->data[1].size() == 4 + 31 + 3);
    REQUIRE(mapReader->data[2].size() == 4 + 31 + 3);
    CHECK(mapReader->data[1][3] == 5);
    CHECK(mapReader->data[1][4] == 6);
    CHECK(mapReader->data[1][5] == 1);
    CHECK(mapReader->data[1][6] == 2);
    const int expectedRow0[4] = {5, 6, 1, 2};
    for (int i = 0; i < 31; i++) {
      CHECK(mapReader->data[1][7 + i] == expectedRow0[i % 4]);
    }
    CHECK(mapReader->data[2][3] == 7);
    CHECK(mapReader->data[2][4] == 8);
    CHECK(mapReader->data[2][5] == 3);
    CHECK(mapReader->data[2][6] == 4);
    const int expectedRow1[4] = {7, 8, 3, 4};
    for (int i = 0; i < 31; i++) {
      CHECK(mapReader->data[2][7 + i] == expectedRow1[i % 4]);
    }
  }

  TEST_CASE("Authored MTF files compile with FILE directives and CMD MTF") {
    CompilationHarness harness;
    harness.source->add("game.bas",
                        "FILE \"game.SC4Pal\"\n"
                        "FILE \"game.SC4Tiles\"\n"
                        "FILE \"game.SC4Map\"\n"
                        "10 SCREEN 2\n"
                        "20 CMD MTF 0\n"
                        "30 CMD MTF 1\n"
                        "40 CMD MTF 2\n"
                        "50 END\n");
    harness.resources->addBinary("game.SC4Pal", encodePaletteBytes());
    harness.resources->addBinary("game.SC4Tiles", encodeTilesetBytes());
    harness.resources->addBinary("game.SC4Super", encodeSupertilesBytes());
    harness.resources->addBinary("game.SC4Map", encodeMapBytes());

    auto opts = std::make_shared<BuildOptions>();
    build_options::setInputFilename(opts, "game.bas");
    opts->quiet = true;
    CompilationRequest request(opts, harness.source, harness.kernel,
                               harness.resources, harness.symbols,
                               harness.romWriter);
    CompilationUseCase useCase;
    CompilationResult result = useCase.execute(request);
    REQUIRE(result.success == true);
    CHECK(result.exitCode == 0);
    REQUIRE(result.resources.size() == 3);
    CHECK(result.resources[0].index == 0);
    CHECK(result.resources[0].path == "game.SC4Pal");
    CHECK(result.resources[1].index == 1);
    CHECK(result.resources[1].path == "game.SC4Tiles");
    CHECK(result.resources[2].index == 2);
    CHECK(result.resources[2].path == "game.SC4Map");
    for (std::size_t i = 0; i < result.resources.size(); i++) {
      CHECK(result.resources[i].path.find("SC4Super") == std::string::npos);
    }
  }
}

// NOLINTEND
