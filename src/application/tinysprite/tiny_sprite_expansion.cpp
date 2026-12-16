#include "tiny_sprite_expansion.h"

#include <cstring>

namespace {

unsigned char colorFromCell(char value) {
  if (value >= '1' && value <= '9') return static_cast<unsigned char>(value - '0');
  if (value >= 'A' && value <= 'F') {
    return static_cast<unsigned char>(10 + value - 'A');
  }
  if (value >= 'a' && value <= 'f') {
    return static_cast<unsigned char>(10 + value - 'a');
  }
  return 0;
}

unsigned char cellAt(const TinySpriteSlot& slot, int x, int y) {
  if (y < 0 || y >= static_cast<int>(slot.rows.size())) return 0;
  const std::string& row = slot.rows[static_cast<std::size_t>(y)];
  if (x < 0 || x >= static_cast<int>(row.size())) return 0;
  return colorFromCell(row[static_cast<std::size_t>(x)]);
}

void appendPattern(std::vector<unsigned char>& output,
                   const unsigned char pattern[4][8]) {
  for (int plane = 0; plane < 4; plane++) {
    for (int row = 0; row < 8; row++) {
      output.push_back(pattern[plane][row]);
    }
  }
}

}  // namespace

TinySpriteExpansionResult::TinySpriteExpansionResult()
    : requestedPatterns(0),
      emittedPatterns(0),
      patternLimit(tinySpritePatternLimit()),
      overflow(false) {}

TinySpriteExpansionResult expandTinySprite(
    const TinySpriteDocument& document) {
  TinySpriteExpansionResult result;
  std::vector<unsigned char> storedPatterns;
  std::vector<unsigned char> storedAttrs;
  const int limit = result.patternLimit;

  for (std::size_t slotIndex = 0; slotIndex < document.slots.size();
       slotIndex++) {
    const TinySpriteSlot& slot = document.slots[slotIndex];
    unsigned char spriteData[16][4][8];
    std::memset(spriteData, 0, sizeof(spriteData));
    bool usedColor[16] = {false};

    for (int y = 0; y < 16; y++) {
      for (int x = 0; x < 16; x++) {
        unsigned char color = cellAt(slot, x, y);
        if (!color) continue;
        int plane = 0;
        if (y < 8) {
          plane = x < 8 ? 0 : 2;
        } else {
          plane = x < 8 ? 1 : 3;
        }
        int bitRow = y % 8;
        unsigned char bit = static_cast<unsigned char>(1 << (7 - (x % 8)));
        spriteData[color][plane][bitRow] |= bit;
        usedColor[color] = true;
      }
    }

    int slotPatterns = 0;
    if (document.type == TinySpriteType::Msx2) {
      bool found = false;
      do {
        found = false;
        unsigned char pattern[4][8];
        std::memset(pattern, 0, sizeof(pattern));
        unsigned char rowColors[16] = {0};

        for (int y = 0; y < 16; y++) {
          int plane = y < 8 ? 0 : 1;
          int bitRow = y % 8;
          int otherPlane = plane + 2;
          for (int color = 1; color < 16; color++) {
            if (spriteData[color][plane][bitRow] ||
                spriteData[color][otherPlane][bitRow]) {
              pattern[plane][bitRow] = spriteData[color][plane][bitRow];
              pattern[otherPlane][bitRow] =
                  spriteData[color][otherPlane][bitRow];
              spriteData[color][plane][bitRow] = 0;
              spriteData[color][otherPlane][bitRow] = 0;
              rowColors[y] = static_cast<unsigned char>(color);
              found = true;
              break;
            }
          }
        }

        if (found) {
          slotPatterns++;
          result.requestedPatterns++;
          if (result.emittedPatterns < limit) {
            appendPattern(storedPatterns, pattern);
            for (int y = 0; y < 16; y++) {
              storedAttrs.push_back(rowColors[y]);
            }
            result.emittedPatterns++;
          }
        }
      } while (found);
    } else {
      for (int color = 1; color < 16; color++) {
        if (!usedColor[color]) continue;
        slotPatterns++;
        result.requestedPatterns++;
        if (result.emittedPatterns < limit) {
          appendPattern(storedPatterns, spriteData[color]);
          storedAttrs.push_back(static_cast<unsigned char>(color));
          result.emittedPatterns++;
        }
      }
    }
    result.slotPatterns.push_back(slotPatterns);
  }

  result.overflow = result.requestedPatterns > limit;
  result.bytes.clear();
  result.bytes.reserve(2 + storedPatterns.size() + storedAttrs.size());
  result.bytes.push_back(document.type == TinySpriteType::Msx2 ? 1 : 0);
  result.bytes.push_back(static_cast<unsigned char>(result.emittedPatterns));
  result.bytes.insert(result.bytes.end(), storedPatterns.begin(),
                      storedPatterns.end());
  result.bytes.insert(result.bytes.end(), storedAttrs.begin(),
                      storedAttrs.end());
  return result;
}
