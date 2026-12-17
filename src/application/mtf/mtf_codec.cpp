#include "mtf_codec.h"

namespace {

bool fail(WorkspaceError& error, const std::string& code,
          const std::string& message, const std::string& hint) {
  error = WorkspaceError(code, message, hint);
  return false;
}

int readWordLE(const std::vector<unsigned char>& bytes, std::size_t offset) {
  return static_cast<int>(bytes[offset]) |
         (static_cast<int>(bytes[offset + 1]) << 8);
}

void appendWordLE(std::vector<unsigned char>& bytes, int value) {
  bytes.push_back(static_cast<unsigned char>(value & 0xFF));
  bytes.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
}

bool bitsStringToByte(const std::string& bits, unsigned char& value) {
  if (bits.size() != 8) return false;
  unsigned char result = 0;
  for (std::size_t i = 0; i < bits.size(); i++) {
    if (bits[i] != '0' && bits[i] != '1') return false;
    result = static_cast<unsigned char>(result << 1);
    if (bits[i] == '1') result = static_cast<unsigned char>(result | 1);
  }
  value = result;
  return true;
}

std::string byteToBitsString(unsigned char value) {
  std::string bits;
  bits.reserve(8);
  for (int bit = 7; bit >= 0; bit--) {
    bits.push_back((value & (1 << bit)) ? '1' : '0');
  }
  return bits;
}

bool validateBitsString(const std::string& bits, const std::string& context,
                        WorkspaceError& error) {
  if (bits.size() != 8) {
    return fail(error, "invalid_tileset",
                context + ": pattern bits must contain exactly 8 characters",
                "Provide an 8-character binary string for each tile row.");
  }
  for (std::size_t i = 0; i < bits.size(); i++) {
    if (bits[i] != '0' && bits[i] != '1') {
      return fail(error, "invalid_tileset",
                  context + ": pattern bits must contain only '0' or '1'",
                  "Provide an 8-character binary string for each tile row.");
    }
  }
  return true;
}

}  // namespace

bool validateMtfColor(const MtfColor& color, WorkspaceError& error) {
  if (color.r < mtf_limits::PaletteChannelMin ||
      color.r > mtf_limits::PaletteChannelMax ||
      color.g < mtf_limits::PaletteChannelMin ||
      color.g > mtf_limits::PaletteChannelMax ||
      color.b < mtf_limits::PaletteChannelMin ||
      color.b > mtf_limits::PaletteChannelMax) {
    return fail(error, "invalid_palette",
                "Palette color channels must be within 0..7",
                "Use 3-bit RGB channels between 0 and 7.");
  }
  return true;
}

bool validateMtfPalette(const MtfPalette& palette, WorkspaceError& error) {
  if (static_cast<int>(palette.colors.size()) !=
      mtf_limits::PaletteColorCount) {
    return fail(error, "invalid_palette",
                "Palette must contain exactly 16 colors",
                "Provide exactly 16 RGB entries in 0-based order.");
  }
  for (std::size_t i = 0; i < palette.colors.size(); i++) {
    if (!validateMtfColor(palette.colors[i], error)) {
      error.message = "Palette color " + std::to_string(i) + ": " +
                      error.message;
      return false;
    }
  }
  return true;
}

bool validateMtfTileset(const MtfTileset& tileset, WorkspaceError& error) {
  if (tileset.tileCount < mtf_limits::TileCountMin ||
      tileset.tileCount > mtf_limits::TileCountMax) {
    return fail(error, "invalid_tileset",
                "Tile count must be within 1..256",
                "Use between 1 and 256 tiles.");
  }
  if (tileset.tileLimit < mtf_limits::TileCountMin ||
      tileset.tileLimit > mtf_limits::TileCountMax) {
    return fail(error, "invalid_tileset",
                "Tile limit must be within 1..256",
                "Use a tile limit between 1 and 256.");
  }
  if (tileset.tileCount > tileset.tileLimit) {
    return fail(error, "invalid_tileset",
                "Tile count exceeds the project tile limit",
                "Increase tileLimit or reduce the number of tiles.");
  }
  if (static_cast<int>(tileset.tiles.size()) != tileset.tileCount) {
    return fail(error, "invalid_tileset",
                "Tileset tile array size does not match tileCount",
                "Provide exactly tileCount tiles.");
  }
  for (std::size_t tileIndex = 0; tileIndex < tileset.tiles.size();
       tileIndex++) {
    const MtfTile& tile = tileset.tiles[tileIndex];
    if (static_cast<int>(tile.rows.size()) != mtf_limits::TileRowCount) {
      return fail(error, "invalid_tileset",
                  "Tile " + std::to_string(tileIndex) +
                      " must contain exactly 8 rows",
                  "Provide 8 rows per tile.");
    }
    for (std::size_t rowIndex = 0; rowIndex < tile.rows.size(); rowIndex++) {
      const MtfTileRow& row = tile.rows[rowIndex];
      std::string context = "Tile " + std::to_string(tileIndex) + " row " +
                            std::to_string(rowIndex);
      if (!validateBitsString(row.bits, context, error)) return false;
      if (row.fg < 0 || row.fg > mtf_limits::TileColorMax || row.bg < 0 ||
          row.bg > mtf_limits::TileColorMax) {
        return fail(error, "invalid_tileset",
                    context + ": foreground/background colors must be in 0..15",
                    "Use palette color indices between 0 and 15.");
      }
    }
  }
  return true;
}

bool validateMtfSupertiles(const MtfSupertiles& supertiles,
                           WorkspaceError& error) {
  if (supertiles.count < mtf_limits::SupertileCountMin ||
      supertiles.count > mtf_limits::SupertileCountMax) {
    return fail(error, "invalid_supertiles",
                "Supertile count must be within 1..65535",
                "Use between 1 and 65535 supertiles.");
  }
  if (supertiles.limit < mtf_limits::SupertileCountMin ||
      supertiles.limit > mtf_limits::SupertileCountMax) {
    return fail(error, "invalid_supertiles",
                "Supertile limit must be within 1..65535",
                "Use a supertile limit between 1 and 65535.");
  }
  if (supertiles.count > supertiles.limit) {
    return fail(error, "invalid_supertiles",
                "Supertile count exceeds the project supertile limit",
                "Increase limit or reduce the supertile count.");
  }
  if (supertiles.gridWidth < mtf_limits::SupertileGridMin ||
      supertiles.gridWidth > mtf_limits::SupertileGridMax ||
      supertiles.gridHeight < mtf_limits::SupertileGridMin ||
      supertiles.gridHeight > mtf_limits::SupertileGridMax) {
    return fail(error, "invalid_supertiles",
                "Supertile grid dimensions must be within 1..32",
                "Use width and height between 1 and 32 tiles.");
  }
  if (static_cast<int>(supertiles.supertiles.size()) != supertiles.count) {
    return fail(error, "invalid_supertiles",
                "Supertile array size does not match count",
                "Provide exactly count supertile grids.");
  }
  const std::size_t expectedCells = static_cast<std::size_t>(
      supertiles.gridWidth * supertiles.gridHeight);
  for (std::size_t index = 0; index < supertiles.supertiles.size(); index++) {
    const MtfSupertile& supertile = supertiles.supertiles[index];
    if ((supertile.rowCount != 0 &&
         supertile.rowCount != supertiles.gridHeight) ||
        (supertile.columnCount != 0 &&
         supertile.columnCount != supertiles.gridWidth)) {
      return fail(error, "invalid_supertiles",
                  "Supertile " + std::to_string(index) +
                      " grid shape does not match gridHeight by gridWidth",
                  "Provide a row-major grid matching gridWidth and gridHeight.");
    }
    if (supertile.tiles.size() != expectedCells) {
      return fail(error, "invalid_supertiles",
                  "Supertile " + std::to_string(index) +
                      " must contain gridWidth * gridHeight tile indices",
                  "Provide a row-major grid matching gridWidth and gridHeight.");
    }
    for (std::size_t cell = 0; cell < supertile.tiles.size(); cell++) {
      int tileIndex = supertile.tiles[cell];
      if (tileIndex < 0 ||
          tileIndex > mtf_limits::SupertileTileIndexMax) {
        return fail(error, "invalid_supertiles",
                    "Supertile " + std::to_string(index) + " cell " +
                        std::to_string(cell) +
                        " has a tile index outside 0..255",
                    "Use tile indices between 0 and 255.");
      }
    }
  }
  return true;
}

bool validateMtfSupertileReference(const MtfSupertilesReference& sibling,
                                   WorkspaceError& error) {
  if (sibling.count < mtf_limits::SupertileCountMin ||
      sibling.count > mtf_limits::SupertileCountMax ||
      sibling.gridWidth < mtf_limits::SupertileGridMin ||
      sibling.gridWidth > mtf_limits::SupertileGridMax ||
      sibling.gridHeight < mtf_limits::SupertileGridMin ||
      sibling.gridHeight > mtf_limits::SupertileGridMax ||
      (sibling.indexByteSize != 1 && sibling.indexByteSize != 2)) {
    return fail(error, "invalid_supertiles",
                "Sibling supertile metadata is invalid",
                "Ensure the sibling .SC4Super file is a valid MTF document.");
  }
  return true;
}

bool validateMtfMapCompilerLimits(int mapWidth, int mapHeight,
                                  const MtfSupertilesReference& sibling,
                                  WorkspaceError& error) {
  if (!validateMtfSupertileReference(sibling, error)) return false;
  long long headerBlock =
      5 + 3LL * static_cast<long long>(mapHeight) * sibling.gridHeight;
  if (headerBlock > mtf_limits::MapCompilerBlockLimit) {
    return fail(error, "compiler_compatibility",
                "Map header block expands to " + std::to_string(headerBlock) +
                    " bytes, exceeding the compiler 16 KiB block limit",
                "Reduce map height or sibling supertile grid height.");
  }
  long long lineBlock =
      static_cast<long long>(mapWidth) * sibling.gridWidth +
      mtf_limits::MapTrailingTiles + 3;
  if (lineBlock > mtf_limits::MapCompilerBlockLimit) {
    return fail(error, "compiler_compatibility",
                "Map line expands to " + std::to_string(lineBlock) +
                    " bytes, exceeding the compiler 16 KiB block limit",
                "Reduce map width or sibling supertile grid width.");
  }
  return true;
}

bool validateMtfMap(const MtfMap& map,
                    const MtfSupertilesReference& sibling,
                    WorkspaceError& error) {
  if (!validateMtfSupertileReference(sibling, error)) return false;
  if (map.width < mtf_limits::MapDimensionMin ||
      map.width > mtf_limits::MapDimensionMax ||
      map.height < mtf_limits::MapDimensionMin ||
      map.height > mtf_limits::MapDimensionMax) {
    return fail(error, "invalid_map",
                "Map dimensions must be within 1..1024",
                "Use width and height between 1 and 1024 supertiles.");
  }
  std::size_t expectedCells =
      static_cast<std::size_t>(map.width) * map.height;
  if (map.cells.size() != expectedCells) {
    return fail(error, "invalid_map",
                "Map cell count does not match width * height",
                "Provide rows whose total cells equal width * height.");
  }
  for (std::size_t i = 0; i < map.cells.size(); i++) {
    if (map.cells[i] < 0 || map.cells[i] >= sibling.count) {
      int y = static_cast<int>(i / static_cast<std::size_t>(map.width));
      int x = static_cast<int>(i % static_cast<std::size_t>(map.width));
      return fail(error, "index_out_of_range",
                  "Map cell (" + std::to_string(x) + "," +
                      std::to_string(y) + ") references supertile " +
                      std::to_string(map.cells[i]) +
                      " outside 0.." + std::to_string(sibling.count - 1),
                  "Use supertile indices within the sibling .SC4Super count.");
    }
  }
  return validateMtfMapCompilerLimits(map.width, map.height, sibling, error);
}

bool encodeMtfPalette(const MtfPalette& palette,
                      std::vector<unsigned char>& bytes,
                      WorkspaceError& error) {
  if (!validateMtfPalette(palette, error)) return false;
  bytes.clear();
  bytes.reserve(mtf_limits::PaletteFileSize);
  for (int i = 0; i < mtf_limits::PaletteReservedBytes; i++) {
    bytes.push_back(0);
  }
  for (std::size_t i = 0; i < palette.colors.size(); i++) {
    bytes.push_back(static_cast<unsigned char>(palette.colors[i].r));
    bytes.push_back(static_cast<unsigned char>(palette.colors[i].g));
    bytes.push_back(static_cast<unsigned char>(palette.colors[i].b));
  }
  return true;
}

bool decodeMtfPalette(const std::vector<unsigned char>& bytes,
                      MtfPalette& palette, WorkspaceError& error) {
  palette = MtfPalette();
  if (bytes.size() !=
      static_cast<std::size_t>(mtf_limits::PaletteFileSize)) {
    return fail(error, "invalid_palette",
                "Palette file must be exactly 52 bytes, got " +
                    std::to_string(bytes.size()),
                "Use a canonical .SC4Pal file with 4 reserved bytes and 16 RGB "
                "entries.");
  }
  for (int i = 0; i < mtf_limits::PaletteReservedBytes; i++) {
    if (bytes[static_cast<std::size_t>(i)] != 0) {
      return fail(error, "invalid_palette",
                  "Palette reserved bytes must be zero",
                  "Rewrite the palette through the MTF palette tool to "
                  "canonicalize reserved bytes.");
    }
  }
  std::size_t offset = mtf_limits::PaletteReservedBytes;
  for (int i = 0; i < mtf_limits::PaletteColorCount; i++) {
    MtfColor color(bytes[offset], bytes[offset + 1], bytes[offset + 2]);
    offset += 3;
    if (!validateMtfColor(color, error)) {
      error.message = "Palette color " + std::to_string(i) + ": " +
                      error.message;
      return false;
    }
    palette.colors.push_back(color);
  }
  return true;
}

bool encodeMtfTileset(const MtfTileset& tileset,
                      std::vector<unsigned char>& bytes,
                      WorkspaceError& error) {
  if (!validateMtfTileset(tileset, error)) return false;
  bytes.clear();
  bytes.reserve(5 + tileset.tileCount * 8 * 2);
  bytes.push_back(static_cast<unsigned char>(
      tileset.tileCount == mtf_limits::TileCountMax ? 0
                                                     : tileset.tileCount));
  bytes.push_back(static_cast<unsigned char>(
      tileset.tileLimit == mtf_limits::TileCountMax ? 0
                                                     : tileset.tileLimit));
  bytes.push_back(0);
  bytes.push_back(0);
  bytes.push_back(0);
  for (std::size_t tileIndex = 0; tileIndex < tileset.tiles.size();
       tileIndex++) {
    const MtfTile& tile = tileset.tiles[tileIndex];
    for (std::size_t rowIndex = 0; rowIndex < tile.rows.size(); rowIndex++) {
      unsigned char pattern = 0;
      bitsStringToByte(tile.rows[rowIndex].bits, pattern);
      bytes.push_back(pattern);
    }
  }
  for (std::size_t tileIndex = 0; tileIndex < tileset.tiles.size();
       tileIndex++) {
    const MtfTile& tile = tileset.tiles[tileIndex];
    for (std::size_t rowIndex = 0; rowIndex < tile.rows.size(); rowIndex++) {
      unsigned char color = static_cast<unsigned char>(
          ((tile.rows[rowIndex].fg & 0x0F) << 4) |
          (tile.rows[rowIndex].bg & 0x0F));
      bytes.push_back(color);
    }
  }
  return true;
}

bool decodeMtfTileset(const std::vector<unsigned char>& bytes,
                      MtfTileset& tileset, WorkspaceError& error) {
  tileset = MtfTileset();
  if (bytes.size() < 5) {
    return fail(error, "invalid_tileset",
                "Tileset file is truncated: missing 5-byte header",
                "Use a complete canonical .SC4Tiles file.");
  }
  int tileCount = bytes[0] == 0 ? mtf_limits::TileCountMax : bytes[0];
  int tileLimit = bytes[1] == 0 ? mtf_limits::TileCountMax : bytes[1];
  for (int i = 2; i < 5; i++) {
    if (bytes[static_cast<std::size_t>(i)] != 0) {
      return fail(error, "invalid_tileset",
                  "Tileset reserved header bytes must be zero",
                  "Rewrite the tileset through the MTF tileset tool to "
                  "canonicalize reserved bytes.");
    }
  }
  if (tileCount > tileLimit) {
    return fail(error, "invalid_tileset",
                "Tileset tile count exceeds the project tile limit",
                "Regenerate the tileset with tileCount <= tileLimit.");
  }
  std::size_t expectedSize =
      5 + static_cast<std::size_t>(tileCount) * 8 * 2;
  if (bytes.size() != expectedSize) {
    return fail(error, "invalid_tileset",
                "Tileset file size is " + std::to_string(bytes.size()) +
                    " bytes; expected " + std::to_string(expectedSize),
                "Ensure the file has exactly num_tiles * 8 pattern and color "
                "bytes.");
  }
  std::size_t patternBase = 5;
  std::size_t colorBase = 5 + static_cast<std::size_t>(tileCount) * 8;
  for (int tileIndex = 0; tileIndex < tileCount; tileIndex++) {
    MtfTile tile;
    for (int rowIndex = 0; rowIndex < 8; rowIndex++) {
      std::size_t patternOffset =
          patternBase + static_cast<std::size_t>(tileIndex) * 8 +
          static_cast<std::size_t>(rowIndex);
      std::size_t colorOffset =
          colorBase + static_cast<std::size_t>(tileIndex) * 8 +
          static_cast<std::size_t>(rowIndex);
      MtfTileRow row;
      row.bits = byteToBitsString(bytes[patternOffset]);
      unsigned char color = bytes[colorOffset];
      row.fg = (color >> 4) & 0x0F;
      row.bg = color & 0x0F;
      tile.rows.push_back(row);
    }
    tileset.tiles.push_back(tile);
  }
  tileset.tileCount = tileCount;
  tileset.tileLimit = tileLimit;
  return true;
}

bool encodeMtfSupertiles(const MtfSupertiles& supertiles,
                         std::vector<unsigned char>& bytes,
                         WorkspaceError& error) {
  if (!validateMtfSupertiles(supertiles, error)) return false;
  bytes.clear();
  bool threeByteCount = supertiles.count > 255;
  bytes.reserve((threeByteCount ? 9 : 7) +
                static_cast<std::size_t>(supertiles.count) *
                    supertiles.gridWidth * supertiles.gridHeight);
  if (threeByteCount) {
    bytes.push_back(0);
    appendWordLE(bytes, supertiles.count);
  } else {
    bytes.push_back(static_cast<unsigned char>(supertiles.count));
  }
  bytes.push_back(static_cast<unsigned char>(supertiles.gridWidth));
  bytes.push_back(static_cast<unsigned char>(supertiles.gridHeight));
  appendWordLE(bytes, supertiles.limit);
  bytes.push_back(0);
  bytes.push_back(0);
  for (std::size_t index = 0; index < supertiles.supertiles.size(); index++) {
    const MtfSupertile& supertile = supertiles.supertiles[index];
    for (std::size_t cell = 0; cell < supertile.tiles.size(); cell++) {
      bytes.push_back(static_cast<unsigned char>(supertile.tiles[cell]));
    }
  }
  return true;
}

bool decodeMtfSupertiles(const std::vector<unsigned char>& bytes,
                         MtfSupertiles& supertiles, int& indexByteSize,
                         WorkspaceError& error) {
  supertiles = MtfSupertiles();
  indexByteSize = 1;
  if (bytes.empty()) {
    return fail(error, "invalid_supertiles",
                "Supertile file is empty",
                "Use a complete canonical .SC4Super file.");
  }
  int count = 0;
  int headerSize = 0;
  std::size_t widthOffset = 0;
  if (bytes[0] != 0) {
    indexByteSize = 1;
    count = bytes[0];
    headerSize = 7;
    widthOffset = 1;
    if (bytes.size() < static_cast<std::size_t>(headerSize)) {
      return fail(error, "invalid_supertiles",
                  "Supertile file is truncated: missing header",
                  "Use a complete canonical .SC4Super file.");
    }
  } else {
    indexByteSize = 2;
    headerSize = 9;
    widthOffset = 3;
    if (bytes.size() < static_cast<std::size_t>(headerSize)) {
      return fail(error, "invalid_supertiles",
                  "Supertile file is truncated: missing 3-byte count header",
                  "Use a complete canonical .SC4Super file.");
    }
    count = readWordLE(bytes, 1);
  }
  int gridWidth = bytes[widthOffset];
  int gridHeight = bytes[widthOffset + 1];
  int limit = readWordLE(bytes, widthOffset + 2);
  std::size_t reservedOffset = widthOffset + 4;
  if (bytes[reservedOffset] != 0 || bytes[reservedOffset + 1] != 0) {
    return fail(error, "invalid_supertiles",
                "Supertile reserved header bytes must be zero",
                "Rewrite the supertiles through the MTF supertiles tool to "
                "canonicalize reserved bytes.");
  }
  if (count < mtf_limits::SupertileCountMin ||
      count > mtf_limits::SupertileCountMax) {
    return fail(error, "invalid_supertiles",
                "Supertile count must be within 1..65535",
                "Use between 1 and 65535 supertiles.");
  }
  if (gridWidth < mtf_limits::SupertileGridMin ||
      gridWidth > mtf_limits::SupertileGridMax ||
      gridHeight < mtf_limits::SupertileGridMin ||
      gridHeight > mtf_limits::SupertileGridMax) {
    return fail(error, "invalid_supertiles",
                "Supertile grid dimensions must be within 1..32",
                "Use width and height between 1 and 32 tiles.");
  }
  if (limit < mtf_limits::SupertileCountMin ||
      limit > mtf_limits::SupertileCountMax || count > limit) {
    return fail(error, "invalid_supertiles",
                "Supertile limit must be within 1..65535 and at least the "
                "supertile count",
                "Use a limit between count and 65535.");
  }
  std::size_t blockSize =
      static_cast<std::size_t>(gridWidth) * gridHeight;
  std::size_t expectedSize =
      static_cast<std::size_t>(headerSize) +
      static_cast<std::size_t>(count) * blockSize;
  if (bytes.size() != expectedSize) {
    return fail(error, "invalid_supertiles",
                "Supertile file size is " + std::to_string(bytes.size()) +
                    " bytes; expected " + std::to_string(expectedSize),
                "Ensure the file matches count * width * height exactly.");
  }
  supertiles.count = count;
  supertiles.gridWidth = gridWidth;
  supertiles.gridHeight = gridHeight;
  supertiles.limit = limit;
  std::size_t offset = static_cast<std::size_t>(headerSize);
  for (int index = 0; index < count; index++) {
    MtfSupertile supertile;
    supertile.tiles.reserve(blockSize);
    for (std::size_t cell = 0; cell < blockSize; cell++) {
      supertile.tiles.push_back(bytes[offset++]);
    }
    supertiles.supertiles.push_back(supertile);
  }
  return true;
}

MtfSupertilesReference mtfSupertilesReference(
    const MtfSupertiles& supertiles, int indexByteSize) {
  MtfSupertilesReference reference;
  reference.count = supertiles.count;
  reference.gridWidth = supertiles.gridWidth;
  reference.gridHeight = supertiles.gridHeight;
  reference.indexByteSize = indexByteSize;
  return reference;
}

bool encodeMtfMap(const MtfMap& map,
                  const MtfSupertilesReference& sibling,
                  std::vector<unsigned char>& bytes,
                  WorkspaceError& error) {
  if (!validateMtfMap(map, sibling, error)) return false;
  bytes.clear();
  bytes.reserve(8 + map.cells.size() *
                        static_cast<std::size_t>(sibling.indexByteSize));
  appendWordLE(bytes, map.width);
  appendWordLE(bytes, map.height);
  bytes.push_back(0);
  bytes.push_back(0);
  bytes.push_back(0);
  bytes.push_back(0);
  for (std::size_t i = 0; i < map.cells.size(); i++) {
    if (sibling.indexByteSize == 1) {
      bytes.push_back(static_cast<unsigned char>(map.cells[i]));
    } else {
      appendWordLE(bytes, map.cells[i]);
    }
  }
  return true;
}

bool decodeMtfMap(const std::vector<unsigned char>& bytes,
                  const MtfSupertilesReference& sibling, MtfMap& map,
                  WorkspaceError& error) {
  map = MtfMap();
  if (!validateMtfSupertileReference(sibling, error)) return false;
  if (bytes.size() < 8) {
    return fail(error, "invalid_map",
                "Map file is truncated: missing 8-byte header",
                "Use a complete canonical .SC4Map file.");
  }
  int width = readWordLE(bytes, 0);
  int height = readWordLE(bytes, 2);
  for (std::size_t i = 4; i < 8; i++) {
    if (bytes[i] != 0) {
      return fail(error, "invalid_map",
                  "Map reserved header bytes must be zero",
                  "Rewrite the map through the MTF map tool to canonicalize "
                  "reserved bytes.");
    }
  }
  if (width < mtf_limits::MapDimensionMin ||
      width > mtf_limits::MapDimensionMax ||
      height < mtf_limits::MapDimensionMin ||
      height > mtf_limits::MapDimensionMax) {
    return fail(error, "invalid_map",
                "Map dimensions must be within 1..1024",
                "Use width and height between 1 and 1024 supertiles.");
  }
  unsigned long long cellCount =
      static_cast<unsigned long long>(width) *
      static_cast<unsigned long long>(height);
  unsigned long long expectedSize =
      8ULL + cellCount *
                 static_cast<unsigned long long>(sibling.indexByteSize);
  if (static_cast<unsigned long long>(bytes.size()) != expectedSize) {
    return fail(error, "invalid_map",
                "Map file size is " + std::to_string(bytes.size()) +
                    " bytes; expected " + std::to_string(expectedSize),
                "Ensure the file matches width * height * index width "
                "exactly.");
  }
  std::size_t offset = 8;
  map.width = width;
  map.height = height;
  map.cells.reserve(static_cast<std::size_t>(cellCount));
  for (unsigned long long i = 0; i < cellCount; i++) {
    int value = 0;
    if (sibling.indexByteSize == 1) {
      value = bytes[offset++];
    } else {
      value = readWordLE(bytes, offset);
      offset += 2;
    }
    if (value < 0 || value >= sibling.count) {
      int x = static_cast<int>(
          i % static_cast<unsigned long long>(width));
      int y = static_cast<int>(
          i / static_cast<unsigned long long>(width));
      return fail(error, "index_out_of_range",
                  "Map cell (" + std::to_string(x) + "," +
                      std::to_string(y) + ") references supertile " +
                      std::to_string(value) + " outside 0.." +
                      std::to_string(sibling.count - 1),
                  "Use supertile indices within the sibling .SC4Super count.");
    }
    map.cells.push_back(value);
  }
  return validateMtfMapCompilerLimits(map.width, map.height, sibling, error);
}
