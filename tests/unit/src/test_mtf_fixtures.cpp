// NOLINTBEGIN
// test-inventory: file-adapter

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "mtf_codec.h"
#include "test_temp_dir.h"

namespace {

std::vector<unsigned char> readFixture(const std::string& name) {
  std::string path = testFixturePath("tests/integration/MTF/" + name);
  std::ifstream input(path.c_str(), std::ios::binary);
  REQUIRE(input.good());
  std::vector<unsigned char> bytes(
      (std::istreambuf_iterator<char>(input)),
      std::istreambuf_iterator<char>());
  return bytes;
}

}  // namespace

TEST_SUITE("MTF existing fixtures") {
  TEST_CASE("Palette fixture round-trips byte-exactly") {
    std::vector<unsigned char> original = readFixture("mtf.SC4Pal");
    MtfPalette palette;
    WorkspaceError error;
    REQUIRE(decodeMtfPalette(original, palette, error) == true);
    REQUIRE(palette.colors.size() == 16);
    std::vector<unsigned char> encoded;
    REQUIRE(encodeMtfPalette(palette, encoded, error) == true);
    CHECK(encoded == original);
  }

  TEST_CASE("Tileset fixture round-trips byte-exactly") {
    std::vector<unsigned char> original = readFixture("mtf.SC4Tiles");
    MtfTileset tileset;
    WorkspaceError error;
    REQUIRE(decodeMtfTileset(original, tileset, error) == true);
    CHECK(tileset.tileCount == 256);
    CHECK(tileset.tileLimit == 256);
    CHECK(tileset.tiles.size() == 256);
    std::vector<unsigned char> encoded;
    REQUIRE(encodeMtfTileset(tileset, encoded, error) == true);
    CHECK(encoded == original);
  }

  TEST_CASE("Supertile fixture round-trips byte-exactly") {
    std::vector<unsigned char> original = readFixture("mtf.SC4Super");
    MtfSupertiles supertiles;
    int indexByteSize = 0;
    WorkspaceError error;
    REQUIRE(decodeMtfSupertiles(original, supertiles, indexByteSize, error) ==
            true);
    CHECK(indexByteSize == 1);
    CHECK(supertiles.count == 17);
    CHECK(supertiles.gridWidth == 4);
    CHECK(supertiles.gridHeight == 4);
    CHECK(supertiles.limit == 65535);
    std::vector<unsigned char> encoded;
    REQUIRE(encodeMtfSupertiles(supertiles, encoded, error) == true);
    CHECK(encoded == original);
  }

  TEST_CASE("Map fixture round-trips byte-exactly with sibling metadata") {
    std::vector<unsigned char> superBytes = readFixture("mtf.SC4Super");
    std::vector<unsigned char> mapBytes = readFixture("mtf.SC4Map");
    MtfSupertiles supertiles;
    int indexByteSize = 0;
    WorkspaceError error;
    REQUIRE(decodeMtfSupertiles(superBytes, supertiles, indexByteSize, error) ==
            true);
    MtfSupertilesReference reference =
        mtfSupertilesReference(supertiles, indexByteSize);
    MtfMap map;
    REQUIRE(decodeMtfMap(mapBytes, reference, map, error) == true);
    CHECK(map.width == 32);
    CHECK(map.height == 24);
    CHECK(map.cells.size() == 32 * 24);
    std::vector<unsigned char> encoded;
    REQUIRE(encodeMtfMap(map, reference, encoded, error) == true);
    CHECK(encoded == mapBytes);
  }
}

// NOLINTEND
