#include "tiny_sprite_service.h"

#include <cctype>

#include "source_revision.h"
#include "tiny_sprite_codec.h"
#include "workspace_file_classifier.h"
#include "workspace_path_policy.h"

namespace {

bool hasSprExtension(const std::string& path) {
  std::string name = workspace_path::filename(path);
  std::size_t pos = name.find_last_of('.');
  if (pos == std::string::npos) return false;
  std::string extension = name.substr(pos);
  for (std::size_t i = 0; i < extension.size(); i++) {
    extension[i] = static_cast<char>(
        std::tolower(static_cast<unsigned char>(extension[i])));
  }
  return extension == ".spr";
}

void detectTextStyle(const std::string& content, std::string& newline,
                     bool& finalNewline) {
  newline = "\n";
  std::size_t firstNewline = content.find('\n');
  if (firstNewline != std::string::npos && firstNewline > 0 &&
      content[firstNewline - 1] == '\r') {
    newline = "\r\n";
  }
  finalNewline =
      content.empty() ? true : content[content.size() - 1] == '\n';
}

}  // namespace

TinySpriteService::TinySpriteService(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

bool TinySpriteService::resolveSprPath(const std::string& path,
                                       std::string& canonical,
                                       std::string& relative,
                                       WorkspaceError& error) const {
  if (!fs || !resolver) {
    error = WorkspaceError("invalid_workspace",
                           "Workspace services are not configured");
    return false;
  }
  if (!resolver->resolvePath(path, "", canonical, error)) return false;
  if (!hasSprExtension(canonical)) {
    error = WorkspaceError(
        "invalid_extension",
        "TinySprite path must end with .spr: " + path,
        "Use a .spr text file path inside the workspace.");
    return false;
  }
  relative = resolver->relativePath(canonical);
  error = WorkspaceError();
  return true;
}

bool TinySpriteService::checkRevision(const std::string& expectedRevision,
                                      const std::string& currentRevision,
                                      WorkspaceError& error) const {
  if (expectedRevision.empty() || expectedRevision == currentRevision) {
    return true;
  }
  error = WorkspaceError(
      "revision_mismatch",
      "Expected revision does not match the current TinySprite revision",
      "Read the sprite again with get_tiny_sprite and retry with the current revision.");
  return false;
}

bool TinySpriteService::loadExisting(const std::string& path,
                                     std::string& canonical,
                                     std::string& relative,
                                     std::string& content,
                                     std::string& revision,
                                     TinySpriteDocument& document,
                                     std::vector<std::string>& warnings,
                                     WorkspaceError& error) const {
  if (!resolveSprPath(path, canonical, relative, error)) return false;
  if (!fs->exists(canonical)) {
    error = WorkspaceError("file_not_found",
                           "File not found: " + path,
                           "Check the sprite path inside the workspace.");
    return false;
  }
  if (!fs->isRegularFile(canonical)) {
    error = WorkspaceError("not_a_file",
                           "Path is not a regular file: " + path,
                           "Select a workspace .spr file.");
    return false;
  }

  std::string readError;
  if (!fs->readText(canonical, content, readError)) {
    error = WorkspaceError(
        "read_error",
        readError.empty() ? "Cannot read file: " + path : readError,
        "Check file permissions and encoding.");
    return false;
  }

  WorkspaceFileKind kind =
      WorkspaceFileClassifier::classify(canonical, content, true);
  if (kind == WorkspaceFileKind::Generated) {
    error = WorkspaceError(
        "generated_file",
        "Generated artifact is not editable as text: " + path,
        "Choose a source or TinySprite .spr file instead.");
    return false;
  }
  if (kind == WorkspaceFileKind::Binary) {
    error = WorkspaceError(
        "binary_file",
        "Binary content is not editable as a TinySprite text file: " + path,
        "Use a plain-text TinySprite .spr file.");
    return false;
  }

  TinySpriteParseResult parsed = parseTinySpriteText(content);
  if (!parsed.ok) {
    std::string detail = parsed.diagnostics.empty()
                             ? "Invalid TinySprite structure"
                             : parsed.diagnostics[0].message;
    error = WorkspaceError(
        "invalid_tiny_sprite", detail,
        "Fix !type/msx1|msx2/#Slot headers and ensure each slot has 16 rows of 16 hex or '.' cells.");
    return false;
  }

  relative = resolver->relativePath(canonical);
  revision = contentRevision(content);
  document = parsed.document;
  warnings = parsed.warnings;
  error = WorkspaceError();
  return true;
}

bool TinySpriteService::validateForMutation(
    const TinySpriteDocument& input, TinySpriteDocument& normalized,
    TinySpriteExpansionResult& expansion, WorkspaceError& error) const {
  std::vector<TinySpriteDiagnostic> diagnostics;
  std::vector<std::string> warnings;
  if (!normalizeTinySpriteDocument(input, normalized, diagnostics,
                                   warnings)) {
    std::string detail = diagnostics.empty() ? "Invalid TinySprite document"
                                             : diagnostics[0].message;
    error = WorkspaceError(
        "invalid_tiny_sprite", detail,
        "Ensure the type is msx1/msx2 and every slot has 16 rows of 16 hex or '.' cells.");
    return false;
  }
  if (normalized.slots.empty() || normalized.slots.size() > 64) {
    error = WorkspaceError(
        "invalid_tiny_sprite",
        "TinySprite document must contain between 1 and 64 slots",
        "Use between 1 and 64 slots.");
    return false;
  }

  expansion = expandTinySprite(normalized);
  if (expansion.overflow) {
    error = WorkspaceError(
        "pattern_overflow",
        "TinySprite expands to " +
            std::to_string(expansion.requestedPatterns) +
            " hardware patterns; the compiler limit is " +
            std::to_string(expansion.patternLimit),
        "Reduce colors per row (MSX2) or colors per slot (MSX1) so the document fits within 64 patterns.");
    return false;
  }
  error = WorkspaceError();
  return true;
}

bool TinySpriteService::writeMutation(
    const std::string& canonical, const std::string& relative,
    const TinySpriteDocument& document,
    const TinySpriteExpansionResult& expansion,
    TinySpriteMutationResult& result, WorkspaceError& error) const {
  std::string content = serializeTinySpriteText(document);
  std::string writeError;
  if (!fs->writeTextAtomic(canonical, content, writeError)) {
    error = WorkspaceError(
        "write_error",
        writeError.empty() ? "Cannot write TinySprite file" : writeError,
        "Check file permissions and available space.");
    return false;
  }

  result = TinySpriteMutationResult();
  result.path = relative;
  result.revision = contentRevision(content);
  result.type = document.type;
  result.slotCount = static_cast<int>(document.slots.size());
  result.hardwarePatterns = expansion.requestedPatterns;
  result.emittedHardwarePatterns = expansion.emittedPatterns;
  result.patternLimit = expansion.patternLimit;
  error = WorkspaceError();
  return true;
}

bool TinySpriteService::read(const std::string& path, bool hasSlot, int slot,
                             TinySpriteReadResult& result,
                             WorkspaceError& error) const {
  std::string canonical, relative, content, revision;
  TinySpriteDocument document;
  std::vector<std::string> warnings;
  if (!loadExisting(path, canonical, relative, content, revision, document,
                    warnings, error)) {
    return false;
  }

  TinySpriteExpansionResult expansion = expandTinySprite(document);
  int slotCount = static_cast<int>(document.slots.size());
  if (hasSlot && (slot < 0 || slot >= slotCount)) {
    error = WorkspaceError(
        "slot_out_of_range",
        "Slot index " + std::to_string(slot) + " is outside 0.." +
            std::to_string(slotCount - 1),
        "Read the sprite to inspect slotCount and use a valid 0-based slot.");
    return false;
  }

  result = TinySpriteReadResult();
  result.path = relative;
  result.revision = revision;
  result.type = document.type;
  result.slotCount = slotCount;
  result.hardwarePatterns = expansion.requestedPatterns;
  result.emittedHardwarePatterns = expansion.emittedPatterns;
  result.patternLimit = expansion.patternLimit;
  result.warnings = warnings;
  if (expansion.overflow) {
    result.warnings.push_back(
        "hardware pattern overflow: " +
        std::to_string(expansion.requestedPatterns) +
        " requested, compiler limit is " +
        std::to_string(expansion.patternLimit) +
        " (compiler emits the first " +
        std::to_string(expansion.emittedPatterns) + ")");
  }

  for (int i = 0; i < slotCount; i++) {
    if (hasSlot && i != slot) continue;
    TinySpriteSlotReadResult slotResult;
    slotResult.index = i;
    slotResult.rows = document.slots[i].rows;
    slotResult.colors = tinySpriteSlotColors(document.slots[i]);
    if (i < static_cast<int>(expansion.slotPatterns.size())) {
      slotResult.hardwarePatterns = expansion.slotPatterns[i];
    }
    result.slots.push_back(slotResult);
  }

  error = WorkspaceError();
  return true;
}

bool TinySpriteService::write(const std::string& path,
                              const TinySpriteDocument& document,
                              const std::string& expectedRevision,
                              TinySpriteMutationResult& result,
                              WorkspaceError& error) {
  std::string canonical, relative;
  if (!resolveSprPath(path, canonical, relative, error)) return false;

  bool exists = fs->exists(canonical);
  std::string newline = "\n";
  bool finalNewline = true;
  if (exists) {
    if (!fs->isRegularFile(canonical)) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " + path,
                             "Select a workspace .spr file.");
      return false;
    }
    std::string existingContent;
    std::string readError;
    if (!fs->readText(canonical, existingContent, readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + path : readError,
          "Check file permissions and encoding.");
      return false;
    }
    WorkspaceFileKind kind =
        WorkspaceFileClassifier::classify(canonical, existingContent, true);
    if (kind == WorkspaceFileKind::Generated) {
      error = WorkspaceError(
          "generated_file",
          "Generated artifact cannot be replaced as TinySprite text: " + path,
          "Choose a TinySprite .spr file instead.");
      return false;
    }
    if (kind == WorkspaceFileKind::Binary) {
      error = WorkspaceError(
          "binary_file",
          "Binary content cannot be replaced as TinySprite text: " + path,
          "Use a plain-text TinySprite .spr file.");
      return false;
    }
    if (expectedRevision.empty()) {
      error = WorkspaceError(
          "file_exists",
          "File already exists: " + path,
          "Read the current revision with get_tiny_sprite and pass expectedRevision to replace it.");
      return false;
    }
    std::string currentRevision = contentRevision(existingContent);
    if (!checkRevision(expectedRevision, currentRevision, error)) {
      return false;
    }
    detectTextStyle(existingContent, newline, finalNewline);
  }

  TinySpriteDocument normalized;
  TinySpriteExpansionResult expansion;
  if (!validateForMutation(document, normalized, expansion, error)) {
    return false;
  }
  normalized.newline = newline;
  normalized.finalNewline = finalNewline;
  return writeMutation(canonical, relative, normalized, expansion, result,
                       error);
}

bool TinySpriteService::edit(const std::string& path,
                             const TinySpriteEditOperation& operation,
                             const std::string& expectedRevision,
                             TinySpriteMutationResult& result,
                             WorkspaceError& error) {
  std::string canonical, relative, content, revision;
  TinySpriteDocument document;
  std::vector<std::string> warnings;
  if (!loadExisting(path, canonical, relative, content, revision, document,
                    warnings, error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;

  TinySpriteDocument updated = document;
  switch (operation.kind) {
    case TinySpriteEditKind::SetType:
      if (!operation.hasType) {
        error = WorkspaceError(
            "invalid_operation",
            "setType requires a type field",
            "Provide type as msx1 or msx2.");
        return false;
      }
      updated.type = operation.type;
      break;

    case TinySpriteEditKind::SetSlot:
      if (!operation.hasIndex || !operation.hasSlot) {
        error = WorkspaceError(
            "invalid_operation",
            "setSlot requires index and rows fields",
            "Provide a 0-based index and a 16x16 rows grid.");
        return false;
      }
      if (operation.index < 0 ||
          operation.index >= static_cast<int>(updated.slots.size())) {
        error = WorkspaceError(
            "slot_out_of_range",
            "Slot index " + std::to_string(operation.index) +
                " is outside 0.." +
                std::to_string(static_cast<int>(updated.slots.size()) - 1),
            "Use a valid 0-based slot index.");
        return false;
      }
      updated.slots[operation.index] = operation.slot;
      break;

    case TinySpriteEditKind::InsertSlot:
      if (!operation.hasIndex || !operation.hasSlot) {
        error = WorkspaceError(
            "invalid_operation",
            "insertSlot requires index and rows fields",
            "Provide a 0-based insertion index and a 16x16 rows grid.");
        return false;
      }
      if (operation.index < 0 ||
          operation.index > static_cast<int>(updated.slots.size())) {
        error = WorkspaceError(
            "slot_out_of_range",
            "Insertion index " + std::to_string(operation.index) +
                " is outside 0.." +
                std::to_string(static_cast<int>(updated.slots.size())),
            "Use 0..slotCount to insert a slot.");
        return false;
      }
      if (updated.slots.size() >= 64) {
        error = WorkspaceError(
            "invalid_tiny_sprite",
            "TinySprite document cannot contain more than 64 slots",
            "Delete a slot before inserting another.");
        return false;
      }
      updated.slots.insert(updated.slots.begin() + operation.index,
                           operation.slot);
      break;

    case TinySpriteEditKind::DeleteSlot:
      if (!operation.hasIndex) {
        error = WorkspaceError(
            "invalid_operation",
            "deleteSlot requires an index field",
            "Provide a 0-based slot index.");
        return false;
      }
      if (operation.index < 0 ||
          operation.index >= static_cast<int>(updated.slots.size())) {
        error = WorkspaceError(
            "slot_out_of_range",
            "Slot index " + std::to_string(operation.index) +
                " is outside 0.." +
                std::to_string(static_cast<int>(updated.slots.size()) - 1),
            "Use a valid 0-based slot index.");
        return false;
      }
      if (updated.slots.size() == 1) {
        error = WorkspaceError(
            "last_slot_cannot_be_deleted",
            "Deleting the last TinySprite slot is not allowed",
            "Keep at least one slot in the document.");
        return false;
      }
      updated.slots.erase(updated.slots.begin() + operation.index);
      break;
  }

  TinySpriteDocument normalized;
  TinySpriteExpansionResult expansion;
  if (!validateForMutation(updated, normalized, expansion, error)) {
    return false;
  }
  normalized.newline = document.newline;
  normalized.finalNewline = document.finalNewline;
  return writeMutation(canonical, relative, normalized, expansion, result,
                       error);
}
