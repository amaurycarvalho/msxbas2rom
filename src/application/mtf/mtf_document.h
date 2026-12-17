#ifndef MTF_DOCUMENT_H_INCLUDED
#define MTF_DOCUMENT_H_INCLUDED

#include <string>
#include <vector>

namespace mtf_limits {
const int PaletteColorCount = 16;
const int PaletteChannelMin = 0;
const int PaletteChannelMax = 7;
const int PaletteReservedBytes = 4;
const int PaletteFileSize = 52;

const int TileCountMin = 1;
const int TileCountMax = 256;
const int TileRowCount = 8;
const int TileColorMax = 15;

const int SupertileCountMin = 1;
const int SupertileCountMax = 65535;
const int SupertileGridMin = 1;
const int SupertileGridMax = 32;
const int SupertileTileIndexMax = 255;

const int MapDimensionMin = 1;
const int MapDimensionMax = 1024;
const int MapCompilerBlockLimit = 0x4000;
const int MapTrailingTiles = 31;
}  // namespace mtf_limits

struct MtfColor {
  int r;
  int g;
  int b;

  MtfColor() : r(0), g(0), b(0) {}
  MtfColor(int red, int green, int blue) : r(red), g(green), b(blue) {}
};

struct MtfPalette {
  std::vector<MtfColor> colors;
};

struct MtfTileRow {
  std::string bits;
  int fg;
  int bg;

  MtfTileRow() : fg(0), bg(0) {}
};

struct MtfTile {
  std::vector<MtfTileRow> rows;
};

struct MtfTileset {
  int tileCount;
  int tileLimit;
  std::vector<MtfTile> tiles;

  MtfTileset() : tileCount(0), tileLimit(256) {}
};

struct MtfSupertile {
  std::vector<int> tiles;
  int rowCount;
  int columnCount;

  MtfSupertile() : rowCount(0), columnCount(0) {}
};

struct MtfSupertiles {
  int count;
  int gridWidth;
  int gridHeight;
  int limit;
  std::vector<MtfSupertile> supertiles;

  MtfSupertiles() : count(0), gridWidth(1), gridHeight(1), limit(1) {}
};

struct MtfSupertilesReference {
  int count;
  int gridWidth;
  int gridHeight;
  int indexByteSize;

  MtfSupertilesReference()
      : count(0), gridWidth(1), gridHeight(1), indexByteSize(1) {}
};

struct MtfMap {
  int width;
  int height;
  std::vector<int> cells;

  MtfMap() : width(0), height(0) {}
};

#endif  // MTF_DOCUMENT_H_INCLUDED
