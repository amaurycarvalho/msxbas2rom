#include "tiny_sprite_document.h"

#include <cctype>

TinySpriteSlot::TinySpriteSlot() {}

TinySpriteDocument::TinySpriteDocument()
    : type(TinySpriteType::Msx1), newline("\n"), finalNewline(true) {}

std::string tinySpriteTypeName(TinySpriteType type) {
  return type == TinySpriteType::Msx2 ? "msx2" : "msx1";
}

bool parseTinySpriteTypeName(const std::string& name, TinySpriteType& type) {
  std::string lower;
  for (std::size_t i = 0; i < name.size(); i++) {
    lower.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(name[i]))));
  }
  if (lower == "msx1") {
    type = TinySpriteType::Msx1;
    return true;
  }
  if (lower == "msx2") {
    type = TinySpriteType::Msx2;
    return true;
  }
  return false;
}

int tinySpritePatternLimit() { return 64; }
