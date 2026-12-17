#ifndef TINY_SPRITE_EXPANSION_H_INCLUDED
#define TINY_SPRITE_EXPANSION_H_INCLUDED

#include <vector>

#include "tiny_sprite_document.h"

struct TinySpriteExpansionResult {
  std::vector<unsigned char> bytes;
  int requestedPatterns;
  int emittedPatterns;
  int patternLimit;
  bool overflow;
  std::vector<int> slotPatterns;

  TinySpriteExpansionResult();
};

TinySpriteExpansionResult expandTinySprite(const TinySpriteDocument& document);

#endif  // TINY_SPRITE_EXPANSION_H_INCLUDED
