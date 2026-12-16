#ifndef TINY_SPRITE_DOCUMENT_H_INCLUDED
#define TINY_SPRITE_DOCUMENT_H_INCLUDED

#include <string>
#include <vector>

enum class TinySpriteType { Msx1 = 0, Msx2 = 1 };

struct TinySpriteSlot {
  std::vector<std::string> rows;

  TinySpriteSlot();
};

struct TinySpriteDocument {
  TinySpriteType type;
  std::vector<TinySpriteSlot> slots;
  std::string newline;
  bool finalNewline;

  TinySpriteDocument();
};

std::string tinySpriteTypeName(TinySpriteType type);
bool parseTinySpriteTypeName(const std::string& name, TinySpriteType& type);
int tinySpritePatternLimit();

#endif  // TINY_SPRITE_DOCUMENT_H_INCLUDED
