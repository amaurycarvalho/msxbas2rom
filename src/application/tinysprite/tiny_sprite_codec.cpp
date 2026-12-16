#include "tiny_sprite_codec.h"

#include <cctype>

namespace {

std::string lowerAscii(const std::string& value) {
  std::string result;
  for (std::size_t i = 0; i < value.size(); i++) {
    result.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(value[i]))));
  }
  return result;
}

char canonicalColorChar(unsigned char color) {
  if (color == 0) return '.';
  if (color < 10) return static_cast<char>('0' + color);
  return static_cast<char>('A' + (color - 10));
}

bool parseColorCell(char value, unsigned char& color, bool& nonCanonical) {
  if (value == '.') {
    color = 0;
    return true;
  }
  if (value == '0') {
    color = 0;
    nonCanonical = true;
    return true;
  }
  if (value >= '1' && value <= '9') {
    color = static_cast<unsigned char>(value - '0');
    return true;
  }
  if (value >= 'A' && value <= 'F') {
    color = static_cast<unsigned char>(10 + value - 'A');
    return true;
  }
  if (value >= 'a' && value <= 'f') {
    color = static_cast<unsigned char>(10 + value - 'a');
    nonCanonical = true;
    return true;
  }
  return false;
}

void addDiagnostic(std::vector<TinySpriteDiagnostic>& diagnostics,
                   const std::string& code, const std::string& message,
                   int slot, int row) {
  diagnostics.push_back(TinySpriteDiagnostic(code, message, slot, row));
}

bool normalizeRows(const std::vector<std::string>& rows, int slotIndex,
                   TinySpriteSlot& normalized,
                   std::vector<TinySpriteDiagnostic>& diagnostics,
                   std::vector<std::string>& warnings) {
  if (rows.size() != 16) {
    addDiagnostic(diagnostics, "invalid_grid",
                  "slot " + std::to_string(slotIndex) + " has " +
                      std::to_string(rows.size()) + " rows; expected 16",
                  slotIndex, -1);
    return false;
  }

  bool nonCanonicalCells = false;
  normalized.rows.clear();
  for (std::size_t rowIndex = 0; rowIndex < rows.size(); rowIndex++) {
    const std::string& row = rows[rowIndex];
    if (row.size() != 16) {
      addDiagnostic(diagnostics, "invalid_grid",
                    "slot " + std::to_string(slotIndex) + " row " +
                        std::to_string(rowIndex) + ": expected 16 characters, got " +
                        std::to_string(row.size()),
                    slotIndex, static_cast<int>(rowIndex));
      return false;
    }
    std::string canonicalRow;
    for (std::size_t column = 0; column < row.size(); column++) {
      unsigned char color = 0;
      bool nonCanonical = false;
      if (!parseColorCell(row[column], color, nonCanonical)) {
        addDiagnostic(diagnostics, "invalid_grid",
                      "slot " + std::to_string(slotIndex) + " row " +
                          std::to_string(rowIndex) + " column " +
                          std::to_string(column) + ": unsupported character '" +
                          std::string(1, row[column]) + "'",
                      slotIndex, static_cast<int>(rowIndex));
        return false;
      }
      if (nonCanonical) nonCanonicalCells = true;
      canonicalRow.push_back(canonicalColorChar(color));
    }
    normalized.rows.push_back(canonicalRow);
  }
  if (nonCanonicalCells) {
    warnings.push_back("slot " + std::to_string(slotIndex) +
                       " contains non-canonical cell characters; normalized");
  }
  return true;
}

std::string diagnosticAtLine(const std::string& message, int line) {
  return message + " (line " + std::to_string(line) + ")";
}

}  // namespace

TinySpriteDiagnostic::TinySpriteDiagnostic() : slot(-1), row(-1) {}

TinySpriteDiagnostic::TinySpriteDiagnostic(const std::string& diagnosticCode,
                                           const std::string& diagnosticMessage,
                                           int diagnosticSlot,
                                           int diagnosticRow)
    : code(diagnosticCode),
      message(diagnosticMessage),
      slot(diagnosticSlot),
      row(diagnosticRow) {}

TinySpriteParseResult::TinySpriteParseResult() : ok(false) {}

std::vector<std::string> tinySpriteSlotColors(const TinySpriteSlot& slot) {
  bool used[16] = {false};
  for (std::size_t row = 0; row < slot.rows.size(); row++) {
    const std::string& line = slot.rows[row];
    for (std::size_t column = 0; column < line.size(); column++) {
      unsigned char color = 0;
      bool nonCanonical = false;
      if (parseColorCell(line[column], color, nonCanonical) && color != 0) {
        used[color] = true;
      }
    }
  }
  std::vector<std::string> colors;
  for (int color = 1; color < 16; color++) {
    if (used[color]) {
      colors.push_back(std::string(1, canonicalColorChar(
                                        static_cast<unsigned char>(color))));
    }
  }
  return colors;
}

bool normalizeTinySpriteDocument(const TinySpriteDocument& input,
                                 TinySpriteDocument& normalized,
                                 std::vector<TinySpriteDiagnostic>& diagnostics,
                                 std::vector<std::string>& warnings) {
  normalized = TinySpriteDocument();
  normalized.type = input.type;
  normalized.newline = input.newline.empty() ? "\n" : input.newline;
  normalized.finalNewline = input.finalNewline;
  diagnostics.clear();
  warnings.clear();

  if (input.slots.empty()) {
    addDiagnostic(diagnostics, "invalid_structure",
                  "TinySprite document requires at least one slot", -1, -1);
    return false;
  }

  for (std::size_t i = 0; i < input.slots.size(); i++) {
    TinySpriteSlot slot;
    if (!normalizeRows(input.slots[i].rows, static_cast<int>(i), slot,
                       diagnostics, warnings)) {
      return false;
    }
    normalized.slots.push_back(slot);
  }
  return true;
}

TinySpriteParseResult parseTinySpriteText(const std::string& content) {
  TinySpriteParseResult result;
  TinySpriteDocument document;

  std::size_t firstNewline = content.find('\n');
  if (firstNewline != std::string::npos && firstNewline > 0 &&
      content[firstNewline - 1] == '\r') {
    document.newline = "\r\n";
  }
  document.finalNewline = !content.empty() && content[content.size() - 1] == '\n';

  enum class State { Header, Type, SlotHeader, Rows };
  State state = State::Header;
  int currentSlot = -1;
  int currentRow = 0;
  bool nonCanonicalType = false;
  bool sawNonCanonicalHeader = false;
  bool sawNonCanonicalCells = false;
  int lineNumber = 0;

  std::size_t offset = 0;
  while (offset < content.size()) {
    std::size_t newlinePos = content.find('\n', offset);
    std::string line;
    if (newlinePos == std::string::npos) {
      line = content.substr(offset);
      offset = content.size();
    } else {
      line = content.substr(offset, newlinePos - offset);
      if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
      }
      offset = newlinePos + 1;
    }
    lineNumber++;

    if (line.empty()) {
      result.warnings.push_back("ignored blank line " +
                                std::to_string(lineNumber));
      continue;
    }

    if (state == State::Header) {
      if (lowerAscii(line) != "!type") {
        result.diagnostics.push_back(TinySpriteDiagnostic(
            "missing_type",
            diagnosticAtLine("Missing !type header; got '" + line + "'",
                             lineNumber),
            -1, -1));
        return result;
      }
      state = State::Type;
      continue;
    }

    if (state == State::Type) {
      TinySpriteType type = TinySpriteType::Msx1;
      if (!parseTinySpriteTypeName(line, type)) {
        result.diagnostics.push_back(TinySpriteDiagnostic(
            "unknown_type",
            diagnosticAtLine("Unknown TinySprite type '" + line +
                                 "'; expected msx1 or msx2",
                             lineNumber),
            -1, -1));
        return result;
      }
      document.type = type;
      if (line != tinySpriteTypeName(type)) nonCanonicalType = true;
      state = State::SlotHeader;
      continue;
    }

    if (state == State::SlotHeader) {
      if (line[0] != '#') {
        result.diagnostics.push_back(TinySpriteDiagnostic(
            "invalid_structure",
            diagnosticAtLine("Expected #Slot header; got '" + line + "'",
                             lineNumber),
            -1, -1));
        return result;
      }
      document.slots.push_back(TinySpriteSlot());
      currentSlot = static_cast<int>(document.slots.size()) - 1;
      currentRow = 0;
      if (line != "#Slot " + std::to_string(currentSlot)) {
        sawNonCanonicalHeader = true;
      }
      state = State::Rows;
      continue;
    }

    if (line[0] == '#') {
      if (currentRow != 16) {
        result.diagnostics.push_back(TinySpriteDiagnostic(
            "invalid_grid",
            diagnosticAtLine("slot " + std::to_string(currentSlot) + " has " +
                                 std::to_string(currentRow) +
                                 " rows; expected 16 before next slot",
                             lineNumber),
            currentSlot, currentRow));
        return result;
      }
      document.slots.push_back(TinySpriteSlot());
      currentSlot = static_cast<int>(document.slots.size()) - 1;
      currentRow = 0;
      if (line != "#Slot " + std::to_string(currentSlot)) {
        sawNonCanonicalHeader = true;
      }
      continue;
    }

    if (currentRow >= 16) {
      result.diagnostics.push_back(TinySpriteDiagnostic(
          "invalid_structure",
          diagnosticAtLine("slot " + std::to_string(currentSlot) +
                               " has more than 16 rows",
                           lineNumber),
          currentSlot, currentRow));
      return result;
    }

    if (line.size() != 16) {
      result.diagnostics.push_back(TinySpriteDiagnostic(
          "invalid_grid",
          diagnosticAtLine("slot " + std::to_string(currentSlot) + " row " +
                               std::to_string(currentRow) +
                               ": expected 16 characters, got " +
                               std::to_string(line.size()),
                           lineNumber),
          currentSlot, currentRow));
      return result;
    }

    std::string canonicalRow;
    for (std::size_t column = 0; column < line.size(); column++) {
      unsigned char color = 0;
      bool nonCanonical = false;
      if (!parseColorCell(line[column], color, nonCanonical)) {
        result.diagnostics.push_back(TinySpriteDiagnostic(
            "invalid_grid",
            diagnosticAtLine("slot " + std::to_string(currentSlot) + " row " +
                                 std::to_string(currentRow) + " column " +
                                 std::to_string(column) +
                                 ": unsupported character '" +
                                 std::string(1, line[column]) + "'",
                             lineNumber),
            currentSlot, currentRow));
        return result;
      }
      if (nonCanonical) sawNonCanonicalCells = true;
      canonicalRow.push_back(canonicalColorChar(color));
    }
    document.slots[currentSlot].rows.push_back(canonicalRow);
    currentRow++;
  }

  if (state == State::Header) {
    result.diagnostics.push_back(
        TinySpriteDiagnostic("missing_type", "Missing !type header", -1, -1));
    return result;
  }
  if (state == State::Type) {
    result.diagnostics.push_back(TinySpriteDiagnostic(
        "missing_type", "Missing TinySprite type after !type", -1, -1));
    return result;
  }
  if (document.slots.empty()) {
    result.diagnostics.push_back(TinySpriteDiagnostic(
        "invalid_structure", "TinySprite document requires at least one slot",
        -1, -1));
    return result;
  }
  if (currentRow != 16) {
    result.diagnostics.push_back(TinySpriteDiagnostic(
        "invalid_grid",
        "slot " + std::to_string(currentSlot) + " has " +
            std::to_string(currentRow) + " rows; expected 16",
        currentSlot, currentRow));
    return result;
  }

  if (nonCanonicalType) {
    result.warnings.push_back(
        "type name is not canonical lowercase; normalized");
  }
  if (sawNonCanonicalHeader) {
    result.warnings.push_back(
        "slot headers are not canonical #Slot N; normalized");
  }
  if (sawNonCanonicalCells) {
    result.warnings.push_back(
        "cell characters are not canonical; normalized to uppercase hex and '.'");
  }

  result.document = document;
  result.ok = true;
  return result;
}

std::string serializeTinySpriteText(const TinySpriteDocument& document) {
  std::string newline = document.newline.empty() ? "\n" : document.newline;
  std::vector<std::string> lines;
  lines.push_back("!type");
  lines.push_back(tinySpriteTypeName(document.type));
  for (std::size_t i = 0; i < document.slots.size(); i++) {
    lines.push_back("#Slot " + std::to_string(i));
    for (std::size_t row = 0; row < document.slots[i].rows.size(); row++) {
      lines.push_back(document.slots[i].rows[row]);
    }
  }

  std::string content;
  for (std::size_t i = 0; i < lines.size(); i++) {
    if (i) content += newline;
    content += lines[i];
  }
  if (document.finalNewline) content += newline;
  return content;
}
