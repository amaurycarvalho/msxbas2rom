// NOLINTBEGIN

#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "mtf_codec.h"

namespace {

MtfPalette makePalette() {
  MtfPalette palette;
  for (int i = 0; i < 16; i++) {
    palette.colors.push_back(
        MtfColor(i % 8, (i + 1) % 8, (i + 2) % 8));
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

MtfTileset makeTileset(int count, int limit) {
  MtfTileset tileset;
  tileset.tileCount = count;
  tileset.tileLimit = limit;
  for (int i = 0; i < count; i++) {
    tileset.tiles.push_back(
        makeTile(static_cast<unsigned char>(i & 0xFF), i % 16,
                 (i + 1) % 16));
  }
  return tileset;
}

MtfSupertiles makeSupertiles(int count, int width, int height, int limit) {
  MtfSupertiles supertiles;
  supertiles.count = count;
  supertiles.gridWidth = width;
  supertiles.gridHeight = height;
  supertiles.limit = limit;
  for (int i = 0; i < count; i++) {
    MtfSupertile supertile;
    for (int cell = 0; cell < width * height; cell++) {
      supertile.tiles.push_back((i + cell) % 256);
    }
    supertiles.supertiles.push_back(supertile);
  }
  return supertiles;
}

MtfSupertilesReference makeReference(int count, int width, int height,
                                     int indexByteSize) {
  MtfSupertilesReference reference;
  reference.count = count;
  reference.gridWidth = width;
  reference.gridHeight = height;
  reference.indexByteSize = indexByteSize;
  return reference;
}

}  // namespace

TEST_SUITE("MTF palette codec") {
  TEST_CASE("Serializes exact bytes and rejects invalid colors and sizes") {
    MtfPalette palette = makePalette();
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfPalette(palette, bytes, error) == true);
    REQUIRE(bytes.size() == 52);
    for (int i = 0; i < 4; i++) CHECK(bytes[static_cast<std::size_t>(i)] == 0);
    CHECK(bytes[4] == 0);
    CHECK(bytes[5] == 1);
    CHECK(bytes[6] == 2);
    CHECK(bytes[7] == 1);
    CHECK(bytes[8] == 2);
    CHECK(bytes[9] == 3);

    MtfPalette decoded;
    REQUIRE(decodeMtfPalette(bytes, decoded, error) == true);
    REQUIRE(decoded.colors.size() == 16);
    for (int i = 0; i < 16; i++) {
      CHECK(decoded.colors[static_cast<std::size_t>(i)].r ==
            palette.colors[static_cast<std::size_t>(i)].r);
      CHECK(decoded.colors[static_cast<std::size_t>(i)].g ==
            palette.colors[static_cast<std::size_t>(i)].g);
      CHECK(decoded.colors[static_cast<std::size_t>(i)].b ==
            palette.colors[static_cast<std::size_t>(i)].b);
    }

    MtfPalette invalid = palette;
    invalid.colors[3].r = 8;
    CHECK(encodeMtfPalette(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_palette");

    invalid = palette;
    invalid.colors[3].g = -1;
    CHECK(encodeMtfPalette(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_palette");

    MtfPalette shortPalette;
    shortPalette.colors = palette.colors;
    shortPalette.colors.pop_back();
    CHECK(encodeMtfPalette(shortPalette, bytes, error) == false);
    CHECK(error.code == "invalid_palette");

    std::vector<unsigned char> truncated(51, 0);
    CHECK(decodeMtfPalette(truncated, decoded, error) == false);
    CHECK(error.code == "invalid_palette");
  }

  TEST_CASE("Rejects nonzero reserved bytes and zeroes them on encode") {
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfPalette(makePalette(), bytes, error) == true);
    bytes[2] = 0x42;
    MtfPalette decoded;
    CHECK(decodeMtfPalette(bytes, decoded, error) == false);
    CHECK(error.code == "invalid_palette");
  }
}

TEST_SUITE("MTF tileset codec") {
  TEST_CASE("Serializes exact rows, patterns, and colors") {
    MtfTileset tileset;
    tileset.tileCount = 2;
    tileset.tileLimit = 2;
    tileset.tiles.push_back(makeTile(0xA0, 3, 4));
    tileset.tiles.push_back(makeTile(0x40, 5, 6));

    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfTileset(tileset, bytes, error) == true);
    REQUIRE(bytes.size() == 5 + 2 * 8 * 2);
    CHECK(bytes[0] == 2);
    CHECK(bytes[1] == 2);
    CHECK(bytes[2] == 0);
    CHECK(bytes[3] == 0);
    CHECK(bytes[4] == 0);
    CHECK(bytes[5] == 0xA0);
    CHECK(bytes[12] == 0);
    CHECK(bytes[13] == 0x40);
    CHECK(bytes[20] == 0);
    CHECK(bytes[21] == 0x34);
    CHECK(bytes[22] == 0x34);
    CHECK(bytes[28] == 0x34);
    CHECK(bytes[29] == 0x56);
    CHECK(bytes[36] == 0x56);

    MtfTileset decoded;
    REQUIRE(decodeMtfTileset(bytes, decoded, error) == true);
    CHECK(decoded.tileCount == 2);
    CHECK(decoded.tileLimit == 2);
    REQUIRE(decoded.tiles.size() == 2);
    CHECK(decoded.tiles[0].rows[0].bits == "10100000");
    CHECK(decoded.tiles[0].rows[0].fg == 3);
    CHECK(decoded.tiles[0].rows[0].bg == 4);
    CHECK(decoded.tiles[1].rows[0].bits == "01000000");
    CHECK(decoded.tiles[1].rows[0].fg == 5);
    CHECK(decoded.tiles[1].rows[0].bg == 6);

    std::vector<unsigned char> roundTrip;
    REQUIRE(encodeMtfTileset(decoded, roundTrip, error) == true);
    CHECK(roundTrip == bytes);
  }

  TEST_CASE("Encodes 256 tiles and limit with zero header bytes") {
    MtfTileset tileset = makeTileset(256, 256);
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfTileset(tileset, bytes, error) == true);
    REQUIRE(bytes.size() == 5 + 256 * 8 * 2);
    CHECK(bytes[0] == 0);
    CHECK(bytes[1] == 0);
    CHECK(bytes[2] == 0);
    CHECK(bytes[3] == 0);
    CHECK(bytes[4] == 0);

    MtfTileset decoded;
    REQUIRE(decodeMtfTileset(bytes, decoded, error) == true);
    CHECK(decoded.tileCount == 256);
    CHECK(decoded.tileLimit == 256);
    CHECK(decoded.tiles.size() == 256);
  }

  TEST_CASE("Rejects truncated and invalid structures") {
    MtfTileset tileset = makeTileset(2, 2);
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfTileset(tileset, bytes, error) == true);

    std::vector<unsigned char> truncated = bytes;
    truncated.pop_back();
    MtfTileset decoded;
    CHECK(decodeMtfTileset(truncated, decoded, error) == false);
    CHECK(error.code == "invalid_tileset");

    std::vector<unsigned char> extra = bytes;
    extra.push_back(0);
    CHECK(decodeMtfTileset(extra, decoded, error) == false);
    CHECK(error.code == "invalid_tileset");

    MtfTileset badBits = tileset;
    badBits.tiles[0].rows[2].bits = "1010101";
    CHECK(encodeMtfTileset(badBits, bytes, error) == false);
    CHECK(error.code == "invalid_tileset");

    badBits = tileset;
    badBits.tiles[0].rows[2].bits = "1010100X";
    CHECK(encodeMtfTileset(badBits, bytes, error) == false);
    CHECK(error.code == "invalid_tileset");

    MtfTileset badColors = tileset;
    badColors.tiles[0].rows[0].fg = 16;
    CHECK(encodeMtfTileset(badColors, bytes, error) == false);
    CHECK(error.code == "invalid_tileset");

    MtfTileset shortRows = tileset;
    shortRows.tiles[0].rows.pop_back();
    CHECK(encodeMtfTileset(shortRows, bytes, error) == false);
    CHECK(error.code == "invalid_tileset");

    MtfTileset overLimit = tileset;
    overLimit.tileLimit = 1;
    CHECK(encodeMtfTileset(overLimit, bytes, error) == false);
    CHECK(error.code == "invalid_tileset");

    MtfTileset tooMany;
    tooMany.tileCount = 257;
    tooMany.tileLimit = 257;
    CHECK(encodeMtfTileset(tooMany, bytes, error) == false);
    CHECK(error.code == "invalid_tileset");
  }
}

TEST_SUITE("MTF supertile codec") {
  TEST_CASE("Uses one-byte count for 17 supertiles") {
    MtfSupertiles supertiles = makeSupertiles(17, 2, 3, 17);
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfSupertiles(supertiles, bytes, error) == true);
    REQUIRE(bytes.size() == 7 + 17 * 6);
    CHECK(bytes[0] == 17);
    CHECK(bytes[1] == 2);
    CHECK(bytes[2] == 3);
    CHECK(bytes[3] == 17);
    CHECK(bytes[4] == 0);
    CHECK(bytes[5] == 0);
    CHECK(bytes[6] == 0);

    MtfSupertiles decoded;
    int indexByteSize = 0;
    REQUIRE(decodeMtfSupertiles(bytes, decoded, indexByteSize, error) == true);
    CHECK(indexByteSize == 1);
    CHECK(decoded.count == 17);
    CHECK(decoded.gridWidth == 2);
    CHECK(decoded.gridHeight == 3);
    CHECK(decoded.limit == 17);
    CHECK(decoded.supertiles.size() == 17);

    std::vector<unsigned char> roundTrip;
    REQUIRE(encodeMtfSupertiles(decoded, roundTrip, error) == true);
    CHECK(roundTrip == bytes);
  }

  TEST_CASE("Uses three-byte count for 256 supertiles") {
    MtfSupertiles supertiles = makeSupertiles(256, 1, 1, 256);
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfSupertiles(supertiles, bytes, error) == true);
    REQUIRE(bytes.size() == 9 + 256);
    CHECK(bytes[0] == 0);
    CHECK(bytes[1] == 0);
    CHECK(bytes[2] == 1);
    CHECK(bytes[3] == 1);
    CHECK(bytes[4] == 1);
    CHECK(bytes[5] == 0);
    CHECK(bytes[6] == 1);
    CHECK(bytes[7] == 0);
    CHECK(bytes[8] == 0);

    MtfSupertiles decoded;
    int indexByteSize = 0;
    REQUIRE(decodeMtfSupertiles(bytes, decoded, indexByteSize, error) == true);
    CHECK(indexByteSize == 2);
    CHECK(decoded.count == 256);
    CHECK(decoded.supertiles.size() == 256);
    CHECK(decoded.supertiles[255].tiles[0] == (255 % 256));
  }

  TEST_CASE("Rejects out-of-range and malformed supertile documents") {
    std::vector<unsigned char> bytes;
    WorkspaceError error;

    MtfSupertiles invalid = makeSupertiles(1, 1, 1, 1);
    invalid.count = 0;
    invalid.supertiles.clear();
    CHECK(encodeMtfSupertiles(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_supertiles");

    invalid = makeSupertiles(1, 1, 1, 1);
    invalid.gridWidth = 33;
    CHECK(encodeMtfSupertiles(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_supertiles");

    invalid = makeSupertiles(2, 1, 1, 1);
    CHECK(encodeMtfSupertiles(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_supertiles");

    invalid = makeSupertiles(1, 1, 1, 1);
    invalid.supertiles[0].tiles[0] = 256;
    CHECK(encodeMtfSupertiles(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_supertiles");

    invalid = makeSupertiles(1, 2, 2, 1);
    invalid.supertiles[0].tiles.pop_back();
    CHECK(encodeMtfSupertiles(invalid, bytes, error) == false);
    CHECK(error.code == "invalid_supertiles");

    MtfSupertiles decoded;
    int indexByteSize = 0;
    std::vector<unsigned char> truncated(6, 0);
    CHECK(decodeMtfSupertiles(truncated, decoded, indexByteSize, error) ==
          false);
    CHECK(error.code == "invalid_supertiles");

    MtfSupertiles valid = makeSupertiles(1, 1, 1, 1);
    REQUIRE(encodeMtfSupertiles(valid, bytes, error) == true);
    bytes.push_back(0);
    CHECK(decodeMtfSupertiles(bytes, decoded, indexByteSize, error) == false);
    CHECK(error.code == "invalid_supertiles");

    REQUIRE(encodeMtfSupertiles(valid, bytes, error) == true);
    bytes[5] = 1;
    CHECK(decodeMtfSupertiles(bytes, decoded, indexByteSize, error) == false);
    CHECK(error.code == "invalid_supertiles");
  }
}

TEST_SUITE("MTF map codec") {
  TEST_CASE("Uses sibling index width and validates cells") {
    MtfSupertilesReference reference = makeReference(17, 4, 4, 1);
    MtfMap map;
    map.width = 2;
    map.height = 2;
    map.cells.push_back(0);
    map.cells.push_back(1);
    map.cells.push_back(2);
    map.cells.push_back(16);
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfMap(map, reference, bytes, error) == true);
    REQUIRE(bytes.size() == 8 + 4);
    CHECK(bytes[0] == 2);
    CHECK(bytes[1] == 0);
    CHECK(bytes[2] == 2);
    CHECK(bytes[3] == 0);
    for (int i = 4; i < 8; i++) CHECK(bytes[static_cast<std::size_t>(i)] == 0);
    CHECK(bytes[8] == 0);
    CHECK(bytes[9] == 1);
    CHECK(bytes[10] == 2);
    CHECK(bytes[11] == 16);

    MtfMap decoded;
    REQUIRE(decodeMtfMap(bytes, reference, decoded, error) == true);
    CHECK(decoded.width == 2);
    CHECK(decoded.height == 2);
    CHECK(decoded.cells == map.cells);

    MtfSupertilesReference wide = makeReference(256, 1, 1, 2);
    MtfMap wideMap;
    wideMap.width = 2;
    wideMap.height = 1;
    wideMap.cells.push_back(255);
    wideMap.cells.push_back(1);
    REQUIRE(encodeMtfMap(wideMap, wide, bytes, error) == true);
    REQUIRE(bytes.size() == 12);
    CHECK(bytes[8] == 0xFF);
    CHECK(bytes[9] == 0);
    CHECK(bytes[10] == 1);
    CHECK(bytes[11] == 0);
    MtfMap wideDecoded;
    REQUIRE(decodeMtfMap(bytes, wide, wideDecoded, error) == true);
    CHECK(wideDecoded.cells == wideMap.cells);
  }

  TEST_CASE("Rejects malformed maps and compiler-block overflow") {
    MtfSupertilesReference reference = makeReference(4, 4, 4, 1);
    MtfMap map;
    map.width = 1;
    map.height = 1;
    map.cells.push_back(0);
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfMap(map, reference, bytes, error) == true);

    MtfMap decoded;
    std::vector<unsigned char> truncated = bytes;
    truncated.pop_back();
    CHECK(decodeMtfMap(truncated, reference, decoded, error) == false);
    CHECK(error.code == "invalid_map");

    std::vector<unsigned char> reserved = bytes;
    reserved[4] = 1;
    CHECK(decodeMtfMap(reserved, reference, decoded, error) == false);
    CHECK(error.code == "invalid_map");

    std::vector<unsigned char> trailing = bytes;
    trailing.push_back(0);
    CHECK(decodeMtfMap(trailing, reference, decoded, error) == false);
    CHECK(error.code == "invalid_map");

    MtfMap outOfRange = map;
    outOfRange.cells[0] = 4;
    CHECK(encodeMtfMap(outOfRange, reference, bytes, error) == false);
    CHECK(error.code == "index_out_of_range");

    MtfMap zeroWidth = map;
    zeroWidth.width = 0;
    CHECK(encodeMtfMap(zeroWidth, reference, bytes, error) == false);
    CHECK(error.code == "invalid_map");

    MtfMap tooWide = map;
    tooWide.width = 1025;
    tooWide.cells.assign(1025, 0);
    CHECK(encodeMtfMap(tooWide, reference, bytes, error) == false);
    CHECK(error.code == "invalid_map");

    MtfSupertilesReference wideGrid = makeReference(4, 32, 32, 1);
    MtfMap oversizedLine;
    oversizedLine.width = 1024;
    oversizedLine.height = 1;
    oversizedLine.cells.assign(1024, 0);
    CHECK(encodeMtfMap(oversizedLine, wideGrid, bytes, error) == false);
    CHECK(error.code == "compiler_compatibility");

    MtfMap oversizedHeader;
    oversizedHeader.width = 1;
    oversizedHeader.height = 1024;
    oversizedHeader.cells.assign(1024, 0);
    CHECK(encodeMtfMap(oversizedHeader, wideGrid, bytes, error) == false);
    CHECK(error.code == "compiler_compatibility");
  }
}

// NOLINTEND
