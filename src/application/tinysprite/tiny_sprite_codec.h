#ifndef TINY_SPRITE_CODEC_H_INCLUDED
#define TINY_SPRITE_CODEC_H_INCLUDED

#include <string>
#include <vector>

#include "tiny_sprite_document.h"

struct TinySpriteDiagnostic {
  std::string code;
  std::string message;
  int slot;
  int row;

  TinySpriteDiagnostic();
  TinySpriteDiagnostic(const std::string& code, const std::string& message,
                       int slot, int row);
};

struct TinySpriteParseResult {
  bool ok;
  TinySpriteDocument document;
  std::vector<TinySpriteDiagnostic> diagnostics;
  std::vector<std::string> warnings;

  TinySpriteParseResult();
};

TinySpriteParseResult parseTinySpriteText(const std::string& content);
bool normalizeTinySpriteDocument(const TinySpriteDocument& input,
                                 TinySpriteDocument& normalized,
                                 std::vector<TinySpriteDiagnostic>& diagnostics,
                                 std::vector<std::string>& warnings);
std::string serializeTinySpriteText(const TinySpriteDocument& document);
std::vector<std::string> tinySpriteSlotColors(const TinySpriteSlot& slot);

#endif  // TINY_SPRITE_CODEC_H_INCLUDED
