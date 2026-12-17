#include "mtf_service.h"

#include <algorithm>
#include <cctype>

#include "mtf_codec.h"
#include "source_revision.h"
#include "workspace_path_policy.h"

namespace {

std::string lowerAscii(const std::string& value) {
  std::string result;
  for (std::size_t i = 0; i < value.size(); i++) {
    result.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(value[i]))));
  }
  return result;
}

bool hasExactExtension(const std::string& canonical,
                       const std::string& extension) {
  std::string name = workspace_path::filename(canonical);
  std::size_t pos = name.find_last_of('.');
  if (pos == std::string::npos) return false;
  return name.substr(pos) == extension;
}

std::vector<std::vector<int>> supertileRows(
    const MtfSupertile& supertile, int width, int height) {
  std::vector<std::vector<int>> rows;
  for (int y = 0; y < height; y++) {
    std::vector<int> row;
    for (int x = 0; x < width; x++) {
      row.push_back(
          supertile.tiles[static_cast<std::size_t>(y * width + x)]);
    }
    rows.push_back(row);
  }
  return rows;
}

int canonicalIndexByteSize(int count) { return count > 255 ? 2 : 1; }

}  // namespace

MtfService::MtfService(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                       std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

bool MtfService::resolvePathWithExtension(const std::string& path,
                                          const std::string& extension,
                                          std::string& canonical,
                                          std::string& relative,
                                          WorkspaceError& error) const {
  if (!fs || !resolver) {
    error = WorkspaceError("invalid_workspace",
                           "Workspace services are not configured");
    return false;
  }
  if (!resolver->resolvePath(path, "", canonical, error)) return false;
  if (!hasExactExtension(canonical, extension)) {
    std::string actual = workspace_path::filename(canonical);
    std::string lowerActual = lowerAscii(actual);
    std::string lowerExtension = lowerAscii(extension);
    std::string hint = "Use a workspace path ending with " + extension + ".";
    if (lowerActual.size() >= lowerExtension.size() &&
        lowerActual.compare(lowerActual.size() - lowerExtension.size(),
                            lowerExtension.size(), lowerExtension) == 0) {
      hint = "Use the canonical mixed-case extension " + extension + ".";
    }
    error = WorkspaceError("invalid_extension",
                           "MTF path must end with " + extension + ": " + path,
                           hint);
    return false;
  }
  relative = resolver->relativePath(canonical);
  return true;
}

bool MtfService::checkRevision(const std::string& expectedRevision,
                               const std::string& currentRevision,
                               WorkspaceError& error) const {
  if (expectedRevision.empty() || expectedRevision == currentRevision) {
    return true;
  }
  error = WorkspaceError(
      "revision_mismatch",
      "Expected revision does not match the current MTF document revision",
      "Read the MTF resource again and retry with the current revision.");
  return false;
}

bool MtfService::loadExistingBinary(const std::string& path,
                                    const std::string& extension,
                                    std::string& canonical,
                                    std::string& relative,
                                    std::vector<unsigned char>& bytes,
                                    std::string& revision,
                                    WorkspaceError& error) const {
  if (!resolvePathWithExtension(path, extension, canonical, relative, error)) {
    return false;
  }
  if (!fs->exists(canonical)) {
    error = WorkspaceError("file_not_found", "File not found: " + path,
                           "Check the MTF resource path inside the workspace.");
    return false;
  }
  if (!fs->isRegularFile(canonical)) {
    error = WorkspaceError("not_a_file",
                           "Path is not a regular file: " + path,
                           "Select a workspace MTF resource file.");
    return false;
  }
  std::string readError;
  if (!fs->readBinary(canonical, bytes, readError)) {
    error = WorkspaceError(
        "read_error",
        readError.empty() ? "Cannot read file: " + path : readError,
        "Check file permissions and available space.");
    return false;
  }
  revision = contentRevision(bytes);
  return true;
}

bool MtfService::siblingPath(const std::string& primaryCanonical,
                             const std::string& extension,
                             std::string& canonicalSibling,
                             std::string& relativeSibling,
                             WorkspaceError& error) const {
  std::string name = workspace_path::filename(primaryCanonical);
  std::size_t pos = name.find_last_of('.');
  std::string base = pos == std::string::npos ? name : name.substr(0, pos);
  std::string siblingName = base + extension;
  std::string parent = workspace_path::parent(primaryCanonical);
  std::string candidate =
      workspace_path::join(parent, siblingName);
  if (!resolver->resolvePath(candidate, "", canonicalSibling, error)) {
    return false;
  }
  relativeSibling = resolver->relativePath(canonicalSibling);
  return true;
}

bool MtfService::loadSiblingSupertiles(
    const std::string& primaryCanonical, bool& found,
    MtfSupertiles& supertiles, int& indexByteSize,
    std::vector<unsigned char>& raw, std::string& canonicalSibling,
    std::string& relativeSibling, WorkspaceError& error) const {
  found = false;
  if (!siblingPath(primaryCanonical, ".SC4Super", canonicalSibling,
                   relativeSibling, error)) {
    return false;
  }
  if (!fs->exists(canonicalSibling)) return true;
  if (!fs->isRegularFile(canonicalSibling)) {
    error = WorkspaceError(
        "not_a_file",
        "Sibling supertile path is not a regular file: " + relativeSibling,
        "Ensure the sibling .SC4Super is a regular workspace file.");
    return false;
  }
  std::string readError;
  if (!fs->readBinary(canonicalSibling, raw, readError)) {
    error = WorkspaceError(
        "read_error",
        readError.empty() ? "Cannot read sibling supertile file: " +
                                relativeSibling
                          : readError,
        "Check file permissions and available space.");
    return false;
  }
  if (!decodeMtfSupertiles(raw, supertiles, indexByteSize, error)) return false;
  found = true;
  return true;
}

bool MtfService::loadSiblingTileset(const std::string& primaryCanonical,
                                    bool& found, MtfTileset& tileset,
                                    std::string& canonicalSibling,
                                    std::string& relativeSibling,
                                    WorkspaceError& error) const {
  found = false;
  if (!siblingPath(primaryCanonical, ".SC4Tiles", canonicalSibling,
                   relativeSibling, error)) {
    return false;
  }
  if (!fs->exists(canonicalSibling)) return true;
  if (!fs->isRegularFile(canonicalSibling)) {
    error = WorkspaceError(
        "not_a_file",
        "Sibling tileset path is not a regular file: " + relativeSibling,
        "Ensure the sibling .SC4Tiles is a regular workspace file.");
    return false;
  }
  std::vector<unsigned char> raw;
  std::string readError;
  if (!fs->readBinary(canonicalSibling, raw, readError)) {
    error = WorkspaceError(
        "read_error",
        readError.empty() ? "Cannot read sibling tileset file: " +
                                relativeSibling
                          : readError,
        "Check file permissions and available space.");
    return false;
  }
  if (!decodeMtfTileset(raw, tileset, error)) return false;
  found = true;
  return true;
}

bool MtfService::loadSiblingMap(const std::string& primaryCanonical,
                                bool& found,
                                std::vector<unsigned char>& raw,
                                std::string& canonicalSibling,
                                std::string& relativeSibling,
                                WorkspaceError& error) const {
  found = false;
  if (!siblingPath(primaryCanonical, ".SC4Map", canonicalSibling,
                   relativeSibling, error)) {
    return false;
  }
  if (!fs->exists(canonicalSibling)) return true;
  if (!fs->isRegularFile(canonicalSibling)) {
    error = WorkspaceError(
        "not_a_file",
        "Sibling map path is not a regular file: " + relativeSibling,
        "Ensure the sibling .SC4Map is a regular workspace file.");
    return false;
  }
  std::string readError;
  if (!fs->readBinary(canonicalSibling, raw, readError)) {
    error = WorkspaceError(
        "read_error",
        readError.empty() ? "Cannot read sibling map file: " + relativeSibling
                          : readError,
        "Check file permissions and available space.");
    return false;
  }
  found = true;
  return true;
}

bool MtfService::validateSupertileReferences(const MtfSupertiles& supertiles,
                                             bool hasTileset,
                                             const MtfTileset& tileset,
                                             WorkspaceError& error) const {
  if (!hasTileset) return true;
  for (std::size_t superIndex = 0; superIndex < supertiles.supertiles.size();
       superIndex++) {
    const MtfSupertile& supertile = supertiles.supertiles[superIndex];
    for (std::size_t cell = 0; cell < supertile.tiles.size(); cell++) {
      int tileIndex = supertile.tiles[cell];
      if (tileIndex < 0 || tileIndex >= tileset.tileCount) {
        error = WorkspaceError(
            "index_out_of_range",
            "Supertile " + std::to_string(superIndex) + " cell " +
                std::to_string(cell) + " references tile " +
                std::to_string(tileIndex) + " outside 0.." +
                std::to_string(tileset.tileCount - 1),
            "Use tile indices within the sibling .SC4Tiles tileCount or "
            "enlarge the tileset.");
        return false;
      }
    }
  }
  return true;
}

bool MtfService::writeFiles(
    const std::vector<std::string>& canonicalPaths,
    const std::vector<std::vector<unsigned char>>& contents,
    WorkspaceError& error) const {
  if (canonicalPaths.size() != contents.size()) {
    error = WorkspaceError("internal_error", "MTF write transaction mismatch",
                           "Retry the operation.");
    return false;
  }
  std::vector<bool> existed(canonicalPaths.size(), false);
  std::vector<std::vector<unsigned char>> originals(canonicalPaths.size());
  for (std::size_t i = 0; i < canonicalPaths.size(); i++) {
    if (!fs->exists(canonicalPaths[i])) continue;
    if (!fs->isRegularFile(canonicalPaths[i])) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " +
                                 canonicalPaths[i],
                             "Select a workspace MTF resource file.");
      return false;
    }
    std::string readError;
    if (!fs->readBinary(canonicalPaths[i], originals[i], readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + canonicalPaths[i]
                            : readError,
          "Check file permissions and available space.");
      return false;
    }
    existed[i] = true;
  }

  std::vector<std::size_t> written;
  for (std::size_t i = 0; i < canonicalPaths.size(); i++) {
    std::string writeError;
    if (!fs->writeBinaryAtomic(canonicalPaths[i], contents[i], writeError)) {
      std::string detail = writeError.empty()
                               ? "Cannot write file: " + canonicalPaths[i]
                               : writeError;
      for (std::size_t r = written.size(); r > 0; r--) {
        std::size_t index = written[r - 1];
        if (!existed[index]) continue;
        std::string restoreError;
        fs->writeBinaryAtomic(canonicalPaths[index], originals[index],
                              restoreError);
      }
      error = WorkspaceError(
          "write_error", detail,
          "Check file permissions and available space; no partial changes "
          "were kept.");
      return false;
    }
    written.push_back(i);
  }
  error = WorkspaceError();
  return true;
}

bool MtfService::readPalette(const std::string& path,
                             MtfPaletteReadResult& result,
                             WorkspaceError& error) const {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Pal", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  MtfPalette palette;
  if (!decodeMtfPalette(bytes, palette, error)) return false;
  result = MtfPaletteReadResult();
  result.path = relative;
  result.revision = revision;
  result.palette = palette;
  return true;
}

bool MtfService::writePalette(const std::string& path,
                              const MtfPalette& palette,
                              const std::string& expectedRevision,
                              MtfMutationResult& result,
                              WorkspaceError& error) {
  std::string canonical, relative;
  if (!resolvePathWithExtension(path, ".SC4Pal", canonical, relative, error)) {
    return false;
  }
  if (fs->exists(canonical)) {
    if (!fs->isRegularFile(canonical)) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " + path,
                             "Select a workspace .SC4Pal file.");
      return false;
    }
    std::vector<unsigned char> existing;
    std::string readError;
    if (!fs->readBinary(canonical, existing, readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + path : readError,
          "Check file permissions and available space.");
      return false;
    }
    if (expectedRevision.empty()) {
      error = WorkspaceError(
          "file_exists", "File already exists: " + path,
          "Read the current revision with get_mtf_palette and pass "
          "expectedRevision to replace it.");
      return false;
    }
    if (!checkRevision(expectedRevision, contentRevision(existing), error)) {
      return false;
    }
  }
  std::vector<unsigned char> bytes;
  if (!encodeMtfPalette(palette, bytes, error)) return false;
  if (!writeFiles(std::vector<std::string>(1, canonical),
                  std::vector<std::vector<unsigned char>>(1, bytes), error)) {
    return false;
  }
  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(bytes);
  return true;
}

bool MtfService::editPalette(const std::string& path,
                             const MtfPaletteEditOperation& operation,
                             const std::string& expectedRevision,
                             MtfMutationResult& result,
                             WorkspaceError& error) {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Pal", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;
  MtfPalette palette;
  if (!decodeMtfPalette(bytes, palette, error)) return false;
  MtfPalette updated = palette;
  if (operation.kind == MtfPaletteEditKind::SetColor) {
    if (!operation.hasIndex || !operation.hasColor) {
      error = WorkspaceError("invalid_operation",
                             "setColor requires index and color fields",
                             "Provide index 0..15 and an RGB color object.");
      return false;
    }
    if (operation.index < 0 ||
        operation.index >= mtf_limits::PaletteColorCount) {
      error = WorkspaceError(
          "index_out_of_range",
          "Palette index " + std::to_string(operation.index) +
              " is outside 0..15",
          "Use a 0-based palette index between 0 and 15.");
      return false;
    }
    updated.colors[static_cast<std::size_t>(operation.index)] =
        operation.color;
  } else {
    if (operation.entries.empty()) {
      error = WorkspaceError(
          "invalid_operation",
          "setColors requires at least one color entry",
          "Provide entries with index and color values.");
      return false;
    }
    for (std::size_t i = 0; i < operation.entries.size(); i++) {
      const MtfPaletteColorEntry& entry = operation.entries[i];
      if (entry.index < 0 ||
          entry.index >= mtf_limits::PaletteColorCount) {
        error = WorkspaceError(
            "index_out_of_range",
            "Palette index " + std::to_string(entry.index) +
                " is outside 0..15",
            "Use 0-based palette indices between 0 and 15.");
        return false;
      }
      updated.colors[static_cast<std::size_t>(entry.index)] = entry.color;
    }
  }
  std::vector<unsigned char> updatedBytes;
  if (!encodeMtfPalette(updated, updatedBytes, error)) return false;
  if (!writeFiles(std::vector<std::string>(1, canonical),
                  std::vector<std::vector<unsigned char>>(1, updatedBytes),
                  error)) {
    return false;
  }
  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(updatedBytes);
  return true;
}

bool MtfService::readTileset(const std::string& path, bool hasTile, int tile,
                             MtfTilesetReadResult& result,
                             WorkspaceError& error) const {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Tiles", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  MtfTileset tileset;
  if (!decodeMtfTileset(bytes, tileset, error)) return false;
  if (hasTile && (tile < 0 || tile >= tileset.tileCount)) {
    error = WorkspaceError(
        "index_out_of_range",
        "Tile index " + std::to_string(tile) + " is outside 0.." +
            std::to_string(tileset.tileCount - 1),
        "Read the tileset metadata and use a valid 0-based tile index.");
    return false;
  }
  result = MtfTilesetReadResult();
  result.path = relative;
  result.revision = revision;
  result.tileCount = tileset.tileCount;
  result.tileLimit = tileset.tileLimit;
  for (int i = 0; i < tileset.tileCount; i++) {
    if (hasTile && i != tile) continue;
    MtfTilesetTileResult entry;
    entry.index = i;
    entry.tile = tileset.tiles[static_cast<std::size_t>(i)];
    result.tiles.push_back(entry);
  }

  bool hasSiblingSupertiles = false;
  MtfSupertiles sibling;
  int siblingIndexByteSize = 1;
  std::vector<unsigned char> siblingRaw;
  std::string siblingCanonical, siblingRelative;
  WorkspaceError siblingError;
  if (loadSiblingSupertiles(canonical, hasSiblingSupertiles, sibling,
                            siblingIndexByteSize, siblingRaw,
                            siblingCanonical, siblingRelative,
                            siblingError)) {
    if (hasSiblingSupertiles) {
      for (std::size_t superIndex = 0;
           superIndex < sibling.supertiles.size(); superIndex++) {
        const MtfSupertile& supertile = sibling.supertiles[superIndex];
        for (std::size_t cell = 0; cell < supertile.tiles.size(); cell++) {
          if (supertile.tiles[cell] >= tileset.tileCount) {
            result.warnings.push_back(
                "sibling .SC4Super supertile " +
                std::to_string(superIndex) + " cell " +
                std::to_string(cell) + " references tile " +
                std::to_string(supertile.tiles[cell]) +
                " outside this tileset's tileCount");
            superIndex = sibling.supertiles.size();
            break;
          }
        }
      }
    }
  } else if (siblingError.code != "file_not_found") {
    result.warnings.push_back("sibling .SC4Super could not be read: " +
                              siblingError.message);
  }
  return true;
}

bool MtfService::writeTileset(const std::string& path,
                              const MtfTileset& tileset,
                              const std::string& expectedRevision,
                              MtfMutationResult& result,
                              WorkspaceError& error) {
  std::string canonical, relative;
  if (!resolvePathWithExtension(path, ".SC4Tiles", canonical, relative,
                                error)) {
    return false;
  }
  if (fs->exists(canonical)) {
    if (!fs->isRegularFile(canonical)) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " + path,
                             "Select a workspace .SC4Tiles file.");
      return false;
    }
    std::vector<unsigned char> existing;
    std::string readError;
    if (!fs->readBinary(canonical, existing, readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + path : readError,
          "Check file permissions and available space.");
      return false;
    }
    if (expectedRevision.empty()) {
      error = WorkspaceError(
          "file_exists", "File already exists: " + path,
          "Read the current revision with get_mtf_tileset and pass "
          "expectedRevision to replace it.");
      return false;
    }
    if (!checkRevision(expectedRevision, contentRevision(existing), error)) {
      return false;
    }
  }
  std::vector<unsigned char> bytes;
  if (!encodeMtfTileset(tileset, bytes, error)) return false;

  bool hasSiblingSupertiles = false;
  MtfSupertiles sibling;
  int siblingIndexByteSize = 1;
  std::vector<unsigned char> siblingRaw;
  std::string siblingCanonical, siblingRelative;
  if (!loadSiblingSupertiles(canonical, hasSiblingSupertiles, sibling,
                             siblingIndexByteSize, siblingRaw,
                             siblingCanonical, siblingRelative, error)) {
    return false;
  }
  if (hasSiblingSupertiles) {
    if (!validateSupertileReferences(sibling, true, tileset, error)) {
      return false;
    }
  }
  if (!writeFiles(std::vector<std::string>(1, canonical),
                  std::vector<std::vector<unsigned char>>(1, bytes), error)) {
    return false;
  }
  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(bytes);
  result.tileCount = tileset.tileCount;
  result.tileLimit = tileset.tileLimit;
  return true;
}

bool MtfService::editTileset(const std::string& path,
                             const MtfTilesetEditOperation& operation,
                             const std::string& expectedRevision,
                             MtfMutationResult& result,
                             WorkspaceError& error) {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Tiles", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;
  MtfTileset tileset;
  if (!decodeMtfTileset(bytes, tileset, error)) return false;
  MtfTileset updated = tileset;

  bool needSupertiles = operation.kind == MtfTilesetEditKind::InsertTile ||
                        operation.kind == MtfTilesetEditKind::DeleteTile;
  bool hasSiblingSupertiles = false;
  MtfSupertiles sibling;
  int siblingIndexByteSize = 1;
  std::vector<unsigned char> siblingRaw;
  std::string siblingCanonical, siblingRelative;
  if (needSupertiles) {
    if (!loadSiblingSupertiles(canonical, hasSiblingSupertiles, sibling,
                               siblingIndexByteSize, siblingRaw,
                               siblingCanonical, siblingRelative, error)) {
      return false;
    }
  }

  bool siblingChanged = false;
  std::vector<unsigned char> updatedSiblingBytes;

  switch (operation.kind) {
    case MtfTilesetEditKind::SetTile: {
      if (!operation.hasIndex || !operation.hasTile) {
        error = WorkspaceError("invalid_operation",
                               "setTile requires index and tile fields",
                               "Provide a 0-based tile index and 8-row tile.");
        return false;
      }
      if (operation.index < 0 || operation.index >= updated.tileCount) {
        error = WorkspaceError(
            "index_out_of_range",
            "Tile index " + std::to_string(operation.index) +
                " is outside 0.." + std::to_string(updated.tileCount - 1),
            "Use a valid 0-based tile index.");
        return false;
      }
      updated.tiles[static_cast<std::size_t>(operation.index)] =
          operation.tile;
      break;
    }
    case MtfTilesetEditKind::InsertTile: {
      if (!operation.hasIndex || !operation.hasTile) {
        error = WorkspaceError(
            "invalid_operation",
            "insertTile requires index and tile fields",
            "Provide a 0..tileCount insertion index and 8-row tile.");
        return false;
      }
      if (operation.index < 0 || operation.index > updated.tileCount) {
        error = WorkspaceError(
            "index_out_of_range",
            "Insertion index " + std::to_string(operation.index) +
                " is outside 0.." + std::to_string(updated.tileCount),
            "Use 0..tileCount to insert a tile.");
        return false;
      }
      if (updated.tileCount >= mtf_limits::TileCountMax) {
        error = WorkspaceError(
            "invalid_tileset", "Tileset cannot contain more than 256 tiles",
            "Delete a tile before inserting another.");
        return false;
      }
      if (updated.tileCount + 1 > updated.tileLimit) {
        error = WorkspaceError(
            "invalid_tileset",
            "Inserting a tile would exceed the project tile limit",
            "Increase tileLimit first or delete another tile.");
        return false;
      }
      updated.tiles.insert(updated.tiles.begin() + operation.index,
                           operation.tile);
      updated.tileCount++;
      if (hasSiblingSupertiles) {
        for (std::size_t s = 0; s < sibling.supertiles.size(); s++) {
          for (std::size_t c = 0; c < sibling.supertiles[s].tiles.size();
               c++) {
            int& tileIndex = sibling.supertiles[s].tiles[c];
            if (tileIndex >= operation.index) tileIndex++;
          }
        }
        if (!encodeMtfSupertiles(sibling, updatedSiblingBytes, error)) {
          return false;
        }
        siblingChanged = updatedSiblingBytes != siblingRaw;
      }
      break;
    }
    case MtfTilesetEditKind::DeleteTile: {
      if (!operation.hasIndex) {
        error = WorkspaceError("invalid_operation",
                               "deleteTile requires an index field",
                               "Provide a 0-based tile index.");
        return false;
      }
      if (operation.index < 0 || operation.index >= updated.tileCount) {
        error = WorkspaceError(
            "index_out_of_range",
            "Tile index " + std::to_string(operation.index) +
                " is outside 0.." + std::to_string(updated.tileCount - 1),
            "Use a valid 0-based tile index.");
        return false;
      }
      if (updated.tileCount == 1) {
        error = WorkspaceError("invalid_tileset",
                               "Cannot delete the last tile",
                               "Keep at least one tile in the tileset.");
        return false;
      }
      int replacementNewIndex = -1;
      if (operation.hasReplacement) {
        if (operation.replacement < 0 ||
            operation.replacement >= updated.tileCount ||
            operation.replacement == operation.index) {
          error = WorkspaceError(
              "index_out_of_range",
              "Replacement tile index must reference another existing tile",
              "Provide a replacement index between 0 and tileCount-1 other "
              "than the deleted index.");
          return false;
        }
        replacementNewIndex = operation.replacement > operation.index
                                  ? operation.replacement - 1
                                  : operation.replacement;
      }
      bool referenced = false;
      if (hasSiblingSupertiles) {
        for (std::size_t s = 0; s < sibling.supertiles.size(); s++) {
          for (std::size_t c = 0; c < sibling.supertiles[s].tiles.size();
               c++) {
            if (sibling.supertiles[s].tiles[c] == operation.index) {
              referenced = true;
            }
          }
        }
        if (referenced && !operation.hasReplacement) {
          error = WorkspaceError(
              "referenced_item",
              "Tile index " + std::to_string(operation.index) +
                  " is referenced by sibling .SC4Super",
              "Pass a replacement tile index or edit the sibling supertiles "
              "first.");
          return false;
        }
        for (std::size_t s = 0; s < sibling.supertiles.size(); s++) {
          for (std::size_t c = 0; c < sibling.supertiles[s].tiles.size();
               c++) {
            int& tileIndex = sibling.supertiles[s].tiles[c];
            if (tileIndex == operation.index) {
              tileIndex = replacementNewIndex;
            } else if (tileIndex > operation.index) {
              tileIndex--;
            }
          }
        }
      }
      updated.tiles.erase(updated.tiles.begin() + operation.index);
      updated.tileCount--;
      if (hasSiblingSupertiles) {
        if (!encodeMtfSupertiles(sibling, updatedSiblingBytes, error)) {
          return false;
        }
        siblingChanged = updatedSiblingBytes != siblingRaw;
      }
      break;
    }
    case MtfTilesetEditKind::SetTileLimit: {
      if (!operation.hasTileLimit) {
        error = WorkspaceError("invalid_operation",
                               "setTileLimit requires a tileLimit field",
                               "Provide tileLimit between 1 and 256.");
        return false;
      }
      if (operation.tileLimit < mtf_limits::TileCountMin ||
          operation.tileLimit > mtf_limits::TileCountMax) {
        error = WorkspaceError("invalid_tileset",
                               "Tile limit must be within 1..256",
                               "Use a tile limit between 1 and 256.");
        return false;
      }
      if (operation.tileLimit < updated.tileCount) {
        error = WorkspaceError(
            "invalid_tileset",
            "Tile limit cannot be lower than the current tile count",
            "Use a tile limit at least equal to tileCount.");
        return false;
      }
      updated.tileLimit = operation.tileLimit;
      break;
    }
  }

  std::vector<unsigned char> updatedBytes;
  if (!encodeMtfTileset(updated, updatedBytes, error)) return false;
  if (hasSiblingSupertiles) {
    if (!validateSupertileReferences(sibling, true, updated, error)) {
      return false;
    }
    if (siblingChanged) {
      if (!encodeMtfSupertiles(sibling, updatedSiblingBytes, error)) {
        return false;
      }
    }
  }

  std::vector<std::string> paths;
  std::vector<std::vector<unsigned char>> contents;
  std::vector<std::string> roles;
  if (siblingChanged) {
    paths.push_back(siblingCanonical);
    contents.push_back(updatedSiblingBytes);
    roles.push_back("siblingSupertiles");
  }
  paths.push_back(canonical);
  contents.push_back(updatedBytes);
  roles.push_back("primary");
  if (!writeFiles(paths, contents, error)) return false;

  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(updatedBytes);
  result.tileCount = updated.tileCount;
  result.tileLimit = updated.tileLimit;
  if (siblingChanged) {
    MtfRelatedFile related;
    related.path = siblingRelative;
    related.role = "siblingSupertiles";
    related.revision = contentRevision(updatedSiblingBytes);
    result.relatedFiles.push_back(related);
  }
  return true;
}

bool MtfService::readSupertiles(const std::string& path, bool hasIndex,
                                int index, int offset, int pageSize,
                                MtfSupertilesReadResult& result,
                                WorkspaceError& error) const {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Super", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  MtfSupertiles supertiles;
  int indexByteSize = 1;
  if (!decodeMtfSupertiles(bytes, supertiles, indexByteSize, error)) {
    return false;
  }
  std::vector<std::string> warnings;
  bool hasTileset = false;
  MtfTileset tileset;
  std::string siblingCanonical, siblingRelative;
  WorkspaceError tilesetError;
  if (loadSiblingTileset(canonical, hasTileset, tileset, siblingCanonical,
                         siblingRelative, tilesetError)) {
    if (hasTileset) {
      for (std::size_t s = 0; s < supertiles.supertiles.size(); s++) {
        const MtfSupertile& supertile = supertiles.supertiles[s];
        bool warned = false;
        for (std::size_t c = 0; c < supertile.tiles.size(); c++) {
          if (supertile.tiles[c] >= tileset.tileCount) {
            warnings.push_back(
                "supertile " + std::to_string(s) + " cell " +
                std::to_string(c) + " references tile " +
                std::to_string(supertile.tiles[c]) +
                " outside sibling .SC4Tiles tileCount");
            warned = true;
            break;
          }
        }
        if (warned) continue;
      }
    } else {
      warnings.push_back(
          "sibling .SC4Tiles not found; tile references were not validated");
    }
  } else {
    warnings.push_back("sibling .SC4Tiles could not be read: " +
                       tilesetError.message);
  }

  result = MtfSupertilesReadResult();
  result.path = relative;
  result.revision = revision;
  result.count = supertiles.count;
  result.limit = supertiles.limit;
  result.gridWidth = supertiles.gridWidth;
  result.gridHeight = supertiles.gridHeight;
  result.warnings = warnings;

  if (hasIndex) {
    if (index < 0 || index >= supertiles.count) {
      error = WorkspaceError(
          "index_out_of_range",
          "Supertile index " + std::to_string(index) + " is outside 0.." +
              std::to_string(supertiles.count - 1),
          "Read supertile metadata and use a valid 0-based index.");
      return false;
    }
    result.offset = index;
    result.pageSize = 1;
    result.total = 1;
    result.hasNext = false;
    MtfSupertileReadResult entry;
    entry.index = index;
    entry.rows = supertileRows(
        supertiles.supertiles[static_cast<std::size_t>(index)],
        supertiles.gridWidth, supertiles.gridHeight);
    result.supertiles.push_back(entry);
    return true;
  }

  if (offset < 0 || offset > supertiles.count) {
    error = WorkspaceError(
        "index_out_of_range",
        "Supertile offset " + std::to_string(offset) +
            " is outside 0.." + std::to_string(supertiles.count),
        "Use a non-negative offset within the supertile count.");
    return false;
  }
  if (pageSize <= 0) pageSize = 16;
  if (pageSize > 64) pageSize = 64;
  int end = offset + pageSize;
  if (end > supertiles.count) end = supertiles.count;
  result.offset = offset;
  result.pageSize = pageSize;
  result.total = supertiles.count;
  result.hasNext = end < supertiles.count;
  result.nextOffset = result.hasNext ? end : 0;
  for (int i = offset; i < end; i++) {
    MtfSupertileReadResult entry;
    entry.index = i;
    entry.rows = supertileRows(
        supertiles.supertiles[static_cast<std::size_t>(i)],
        supertiles.gridWidth, supertiles.gridHeight);
    result.supertiles.push_back(entry);
  }
  return true;
}

bool MtfService::writeSupertiles(const std::string& path,
                                 const MtfSupertiles& supertiles,
                                 const std::string& expectedRevision,
                                 MtfMutationResult& result,
                                 WorkspaceError& error) {
  std::string canonical, relative;
  if (!resolvePathWithExtension(path, ".SC4Super", canonical, relative,
                                error)) {
    return false;
  }
  bool existed = fs->exists(canonical);
  std::vector<unsigned char> existing;
  if (existed) {
    if (!fs->isRegularFile(canonical)) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " + path,
                             "Select a workspace .SC4Super file.");
      return false;
    }
    std::string readError;
    if (!fs->readBinary(canonical, existing, readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + path : readError,
          "Check file permissions and available space.");
      return false;
    }
    if (expectedRevision.empty()) {
      error = WorkspaceError(
          "file_exists", "File already exists: " + path,
          "Read the current revision with get_mtf_supertiles and pass "
          "expectedRevision to replace it.");
      return false;
    }
    if (!checkRevision(expectedRevision, contentRevision(existing), error)) {
      return false;
    }
  }

  std::vector<unsigned char> bytes;
  if (!encodeMtfSupertiles(supertiles, bytes, error)) return false;

  bool hasTileset = false;
  MtfTileset tileset;
  std::string tilesetCanonical, tilesetRelative;
  if (!loadSiblingTileset(canonical, hasTileset, tileset, tilesetCanonical,
                          tilesetRelative, error)) {
    return false;
  }
  if (!validateSupertileReferences(supertiles, hasTileset, tileset, error)) {
    return false;
  }

  bool hasMap = false;
  std::vector<unsigned char> mapRaw;
  std::string mapCanonical, mapRelative;
  bool mapChanged = false;
  std::vector<unsigned char> updatedMapBytes;
  if (!loadSiblingMap(canonical, hasMap, mapRaw, mapCanonical, mapRelative,
                      error)) {
    return false;
  }
  if (hasMap) {
    MtfSupertiles oldSupertiles;
    int oldIndexByteSize = 1;
    if (!existed ||
        !decodeMtfSupertiles(existing, oldSupertiles, oldIndexByteSize,
                             error)) {
      error = WorkspaceError(
          "sibling_missing",
          "Sibling .SC4Map exists but the current .SC4Super is missing or "
          "invalid: " + relative,
          "Write or repair the .SC4Super before updating a sibling map.");
      return false;
    }
    MtfMap map;
    if (!decodeMtfMap(mapRaw,
                      mtfSupertilesReference(oldSupertiles, oldIndexByteSize),
                      map, error)) {
      return false;
    }
    MtfSupertilesReference newReference =
        mtfSupertilesReference(supertiles, canonicalIndexByteSize(supertiles.count));
    if (!encodeMtfMap(map, newReference, updatedMapBytes, error)) return false;
    mapChanged = updatedMapBytes != mapRaw;
  }

  std::vector<std::string> paths;
  std::vector<std::vector<unsigned char>> contents;
  if (mapChanged) {
    paths.push_back(mapCanonical);
    contents.push_back(updatedMapBytes);
  }
  paths.push_back(canonical);
  contents.push_back(bytes);
  if (!writeFiles(paths, contents, error)) return false;

  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(bytes);
  result.supertileCount = supertiles.count;
  result.gridWidth = supertiles.gridWidth;
  result.gridHeight = supertiles.gridHeight;
  result.supertileLimit = supertiles.limit;
  if (mapChanged) {
    MtfRelatedFile related;
    related.path = mapRelative;
    related.role = "siblingMap";
    related.revision = contentRevision(updatedMapBytes);
    result.relatedFiles.push_back(related);
  }
  return true;
}

bool MtfService::editSupertiles(
    const std::string& path, const MtfSupertilesEditOperation& operation,
    const std::string& expectedRevision, MtfMutationResult& result,
    WorkspaceError& error) {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Super", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;
  MtfSupertiles oldSupertiles;
  int oldIndexByteSize = 1;
  if (!decodeMtfSupertiles(bytes, oldSupertiles, oldIndexByteSize, error)) {
    return false;
  }
  MtfSupertiles updated = oldSupertiles;

  switch (operation.kind) {
    case MtfSupertilesEditKind::SetSupertile: {
      if (!operation.hasIndex || !operation.hasSupertile) {
        error = WorkspaceError(
            "invalid_operation",
            "setSupertile requires index and supertile/grid fields",
            "Provide a 0-based index and a height-by-width tile grid.");
        return false;
      }
      if (operation.index < 0 || operation.index >= updated.count) {
        error = WorkspaceError(
            "index_out_of_range",
            "Supertile index " + std::to_string(operation.index) +
                " is outside 0.." + std::to_string(updated.count - 1),
            "Use a valid 0-based supertile index.");
        return false;
      }
      updated.supertiles[static_cast<std::size_t>(operation.index)] =
          operation.supertile;
      break;
    }
    case MtfSupertilesEditKind::InsertSupertile: {
      if (!operation.hasIndex || !operation.hasSupertile) {
        error = WorkspaceError(
            "invalid_operation",
            "insertSupertile requires index and supertile/grid fields",
            "Provide a 0..count insertion index and a tile grid.");
        return false;
      }
      if (operation.index < 0 || operation.index > updated.count) {
        error = WorkspaceError(
            "index_out_of_range",
            "Insertion index " + std::to_string(operation.index) +
                " is outside 0.." + std::to_string(updated.count),
            "Use 0..count to insert a supertile.");
        return false;
      }
      if (updated.count >= mtf_limits::SupertileCountMax) {
        error = WorkspaceError(
            "invalid_supertiles",
            "Supertiles cannot contain more than 65535 entries",
            "Delete a supertile before inserting another.");
        return false;
      }
      if (updated.count + 1 > updated.limit) {
        error = WorkspaceError(
            "invalid_supertiles",
            "Inserting a supertile would exceed the project limit",
            "Increase the supertile limit first or delete another supertile.");
        return false;
      }
      updated.supertiles.insert(
          updated.supertiles.begin() + operation.index, operation.supertile);
      updated.count++;
      break;
    }
    case MtfSupertilesEditKind::DeleteSupertile: {
      if (!operation.hasIndex) {
        error = WorkspaceError("invalid_operation",
                               "deleteSupertile requires an index field",
                               "Provide a 0-based supertile index.");
        return false;
      }
      if (operation.index < 0 || operation.index >= updated.count) {
        error = WorkspaceError(
            "index_out_of_range",
            "Supertile index " + std::to_string(operation.index) +
                " is outside 0.." + std::to_string(updated.count - 1),
            "Use a valid 0-based supertile index.");
        return false;
      }
      if (updated.count == 1) {
        error = WorkspaceError("invalid_supertiles",
                               "Cannot delete the last supertile",
                               "Keep at least one supertile in the document.");
        return false;
      }
      if (operation.hasReplacement) {
        if (operation.replacement < 0 ||
            operation.replacement >= updated.count ||
            operation.replacement == operation.index) {
          error = WorkspaceError(
              "index_out_of_range",
              "Replacement supertile index must reference another existing "
              "supertile",
              "Provide a replacement index between 0 and count-1 other than "
              "the deleted index.");
          return false;
        }
      }
      updated.supertiles.erase(updated.supertiles.begin() + operation.index);
      updated.count--;
      break;
    }
    case MtfSupertilesEditKind::SetLimit: {
      if (!operation.hasLimit) {
        error = WorkspaceError("invalid_operation",
                               "setLimit requires a limit field",
                               "Provide limit between 1 and 65535.");
        return false;
      }
      if (operation.limit < mtf_limits::SupertileCountMin ||
          operation.limit > mtf_limits::SupertileCountMax) {
        error = WorkspaceError("invalid_supertiles",
                               "Supertile limit must be within 1..65535",
                               "Use a supertile limit between 1 and 65535.");
        return false;
      }
      if (operation.limit < updated.count) {
        error = WorkspaceError(
            "invalid_supertiles",
            "Supertile limit cannot be lower than the current count",
            "Use a limit at least equal to the supertile count.");
        return false;
      }
      updated.limit = operation.limit;
      break;
    }
  }

  if (!validateMtfSupertiles(updated, error)) return false;

  bool hasTileset = false;
  MtfTileset tileset;
  std::string tilesetCanonical, tilesetRelative;
  if (!loadSiblingTileset(canonical, hasTileset, tileset, tilesetCanonical,
                          tilesetRelative, error)) {
    return false;
  }
  if (!validateSupertileReferences(updated, hasTileset, tileset, error)) {
    return false;
  }

  bool hasMap = false;
  std::vector<unsigned char> mapRaw;
  std::string mapCanonical, mapRelative;
  if (!loadSiblingMap(canonical, hasMap, mapRaw, mapCanonical, mapRelative,
                      error)) {
    return false;
  }

  bool mapChanged = false;
  std::vector<unsigned char> updatedMapBytes;
  bool countChanged =
      operation.kind == MtfSupertilesEditKind::InsertSupertile ||
      operation.kind == MtfSupertilesEditKind::DeleteSupertile;
  if (hasMap && countChanged) {
    MtfSupertilesReference oldReference =
        mtfSupertilesReference(oldSupertiles, oldIndexByteSize);
    MtfMap map;
    if (!decodeMtfMap(mapRaw, oldReference, map, error)) return false;
    if (operation.kind == MtfSupertilesEditKind::InsertSupertile) {
      for (std::size_t i = 0; i < map.cells.size(); i++) {
        if (map.cells[i] >= operation.index) map.cells[i]++;
      }
    } else {
      int replacementNewIndex = -1;
      if (operation.hasReplacement) {
        replacementNewIndex = operation.replacement > operation.index
                                  ? operation.replacement - 1
                                  : operation.replacement;
      }
      bool referenced = false;
      for (std::size_t i = 0; i < map.cells.size(); i++) {
        if (map.cells[i] == operation.index) referenced = true;
      }
      if (referenced && !operation.hasReplacement) {
        error = WorkspaceError(
            "referenced_item",
            "Supertile index " + std::to_string(operation.index) +
                " is referenced by sibling .SC4Map",
            "Pass a replacement supertile index or edit the sibling map "
            "first.");
        return false;
      }
      for (std::size_t i = 0; i < map.cells.size(); i++) {
        if (map.cells[i] == operation.index) {
          map.cells[i] = replacementNewIndex;
        } else if (map.cells[i] > operation.index) {
          map.cells[i]--;
        }
      }
    }
    MtfSupertilesReference newReference = mtfSupertilesReference(
        updated, canonicalIndexByteSize(updated.count));
    if (!encodeMtfMap(map, newReference, updatedMapBytes, error)) return false;
    mapChanged = updatedMapBytes != mapRaw;
  }

  std::vector<unsigned char> updatedBytes;
  if (!encodeMtfSupertiles(updated, updatedBytes, error)) return false;

  std::vector<std::string> paths;
  std::vector<std::vector<unsigned char>> contents;
  if (mapChanged) {
    paths.push_back(mapCanonical);
    contents.push_back(updatedMapBytes);
  }
  paths.push_back(canonical);
  contents.push_back(updatedBytes);
  if (!writeFiles(paths, contents, error)) return false;

  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(updatedBytes);
  result.supertileCount = updated.count;
  result.gridWidth = updated.gridWidth;
  result.gridHeight = updated.gridHeight;
  result.supertileLimit = updated.limit;
  if (mapChanged) {
    MtfRelatedFile related;
    related.path = mapRelative;
    related.role = "siblingMap";
    related.revision = contentRevision(updatedMapBytes);
    result.relatedFiles.push_back(related);
  }
  return true;
}

bool MtfService::readMap(const std::string& path, int x, int y, int width,
                         int height, MtfMapReadResult& result,
                         WorkspaceError& error) const {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Map", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  bool hasSupertiles = false;
  MtfSupertiles supertiles;
  int indexByteSize = 1;
  std::vector<unsigned char> supertilesRaw;
  std::string supertilesCanonical, supertilesRelative;
  if (!loadSiblingSupertiles(canonical, hasSupertiles, supertiles,
                             indexByteSize, supertilesRaw,
                             supertilesCanonical, supertilesRelative, error)) {
    return false;
  }
  if (!hasSupertiles) {
    error = WorkspaceError(
        "sibling_missing",
        "Sibling .SC4Super not found for map: " + relative,
        "Create a same-basename .SC4Super beside the .SC4Map file.");
    return false;
  }
  MtfSupertilesReference reference =
      mtfSupertilesReference(supertiles, indexByteSize);
  MtfMap map;
  if (!decodeMtfMap(bytes, reference, map, error)) return false;

  if (x < 0 || y < 0 || x >= map.width || y >= map.height) {
    error = WorkspaceError(
        "index_out_of_range",
        "Map window origin (" + std::to_string(x) + "," +
            std::to_string(y) + ") is outside map dimensions",
        "Use x within 0..mapWidth-1 and y within 0..mapHeight-1.");
    return false;
  }
  int requestedWidth = width <= 0 ? 16 : width;
  int requestedHeight = height <= 0 ? 16 : height;
  if (requestedWidth > 64) requestedWidth = 64;
  if (requestedHeight > 64) requestedHeight = 64;
  int windowWidth = std::min(requestedWidth, map.width - x);
  int windowHeight = std::min(requestedHeight, map.height - y);

  result = MtfMapReadResult();
  result.path = relative;
  result.revision = revision;
  result.mapWidth = map.width;
  result.mapHeight = map.height;
  result.indexByteSize = indexByteSize;
  result.tileWidth = map.width * supertiles.gridWidth;
  result.tileHeight = map.height * supertiles.gridHeight;
  result.windowX = x;
  result.windowY = y;
  result.windowWidth = windowWidth;
  result.windowHeight = windowHeight;
  result.siblingSupertiles = reference;
  result.hasMore = y + windowHeight < map.height;
  result.nextY = result.hasMore ? y + windowHeight : 0;
  for (int rowIndex = y; rowIndex < y + windowHeight; rowIndex++) {
    std::vector<int> row;
    for (int column = x; column < x + windowWidth; column++) {
      row.push_back(
          map.cells[static_cast<std::size_t>(rowIndex * map.width + column)]);
    }
    result.rows.push_back(row);
  }
  return true;
}

bool MtfService::writeMap(const std::string& path, const MtfMap& map,
                          const std::string& expectedRevision,
                          MtfMutationResult& result,
                          WorkspaceError& error) {
  std::string canonical, relative;
  if (!resolvePathWithExtension(path, ".SC4Map", canonical, relative, error)) {
    return false;
  }
  if (fs->exists(canonical)) {
    if (!fs->isRegularFile(canonical)) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " + path,
                             "Select a workspace .SC4Map file.");
      return false;
    }
    std::vector<unsigned char> existing;
    std::string readError;
    if (!fs->readBinary(canonical, existing, readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + path : readError,
          "Check file permissions and available space.");
      return false;
    }
    if (expectedRevision.empty()) {
      error = WorkspaceError(
          "file_exists", "File already exists: " + path,
          "Read the current revision with get_mtf_map and pass "
          "expectedRevision to replace it.");
      return false;
    }
    if (!checkRevision(expectedRevision, contentRevision(existing), error)) {
      return false;
    }
  }

  bool hasSupertiles = false;
  MtfSupertiles supertiles;
  int indexByteSize = 1;
  std::vector<unsigned char> supertilesRaw;
  std::string supertilesCanonical, supertilesRelative;
  if (!loadSiblingSupertiles(canonical, hasSupertiles, supertiles,
                             indexByteSize, supertilesRaw,
                             supertilesCanonical, supertilesRelative, error)) {
    return false;
  }
  if (!hasSupertiles) {
    error = WorkspaceError(
        "sibling_missing",
        "Sibling .SC4Super not found for map: " + relative,
        "Create a same-basename .SC4Super beside the .SC4Map file.");
    return false;
  }
  MtfSupertilesReference reference =
      mtfSupertilesReference(supertiles, indexByteSize);
  std::vector<unsigned char> bytes;
  if (!encodeMtfMap(map, reference, bytes, error)) return false;
  if (!writeFiles(std::vector<std::string>(1, canonical),
                  std::vector<std::vector<unsigned char>>(1, bytes), error)) {
    return false;
  }
  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(bytes);
  result.mapWidth = map.width;
  result.mapHeight = map.height;
  result.indexByteSize = indexByteSize;
  result.tileWidth = map.width * supertiles.gridWidth;
  result.tileHeight = map.height * supertiles.gridHeight;
  result.hasSiblingSupertiles = true;
  result.siblingSupertiles = reference;
  return true;
}

bool MtfService::editMap(const std::string& path,
                         const MtfMapEditOperation& operation,
                         const std::string& expectedRevision,
                         MtfMutationResult& result,
                         WorkspaceError& error) {
  std::string canonical, relative, revision;
  std::vector<unsigned char> bytes;
  if (!loadExistingBinary(path, ".SC4Map", canonical, relative, bytes,
                          revision, error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;
  bool hasSupertiles = false;
  MtfSupertiles supertiles;
  int indexByteSize = 1;
  std::vector<unsigned char> supertilesRaw;
  std::string supertilesCanonical, supertilesRelative;
  if (!loadSiblingSupertiles(canonical, hasSupertiles, supertiles,
                             indexByteSize, supertilesRaw,
                             supertilesCanonical, supertilesRelative, error)) {
    return false;
  }
  if (!hasSupertiles) {
    error = WorkspaceError(
        "sibling_missing",
        "Sibling .SC4Super not found for map: " + relative,
        "Create a same-basename .SC4Super beside the .SC4Map file.");
    return false;
  }
  MtfSupertilesReference reference =
      mtfSupertilesReference(supertiles, indexByteSize);
  MtfMap map;
  if (!decodeMtfMap(bytes, reference, map, error)) return false;
  MtfMap updated = map;

  if (operation.kind == MtfMapEditKind::SetCell) {
    if (!operation.hasX || !operation.hasY || !operation.hasValue) {
      error = WorkspaceError(
          "invalid_operation",
          "setCell requires x, y, and value fields",
          "Provide map coordinates and a supertile index.");
      return false;
    }
    if (operation.x < 0 || operation.x >= updated.width ||
        operation.y < 0 || operation.y >= updated.height) {
      error = WorkspaceError(
          "index_out_of_range",
          "Map cell coordinates are outside the map dimensions",
          "Use x within 0..mapWidth-1 and y within 0..mapHeight-1.");
      return false;
    }
    if (operation.value < 0 || operation.value >= supertiles.count) {
      error = WorkspaceError(
          "index_out_of_range",
          "Supertile index " + std::to_string(operation.value) +
              " is outside 0.." + std::to_string(supertiles.count - 1),
          "Use supertile indices within the sibling .SC4Super count.");
      return false;
    }
    updated.cells[static_cast<std::size_t>(
        operation.y * updated.width + operation.x)] = operation.value;
  } else if (operation.kind == MtfMapEditKind::FillRect) {
    if (!operation.hasX || !operation.hasY || !operation.hasWidth ||
        !operation.hasHeight || !operation.hasValue) {
      error = WorkspaceError(
          "invalid_operation",
          "fillRect requires x, y, width, height, and value fields",
          "Provide a valid map rectangle and supertile index.");
      return false;
    }
    if (operation.width < 1 || operation.height < 1 ||
        operation.x < 0 || operation.y < 0 ||
        operation.x + operation.width > updated.width ||
        operation.y + operation.height > updated.height) {
      error = WorkspaceError(
          "index_out_of_range",
          "fillRect rectangle is outside the map dimensions",
          "Use a rectangle fully contained in the map.");
      return false;
    }
    if (operation.value < 0 || operation.value >= supertiles.count) {
      error = WorkspaceError(
          "index_out_of_range",
          "Supertile index " + std::to_string(operation.value) +
              " is outside 0.." + std::to_string(supertiles.count - 1),
          "Use supertile indices within the sibling .SC4Super count.");
      return false;
    }
    for (int row = operation.y; row < operation.y + operation.height; row++) {
      for (int column = operation.x;
           column < operation.x + operation.width; column++) {
        updated.cells[static_cast<std::size_t>(row * updated.width +
                                               column)] = operation.value;
      }
    }
  } else if (operation.kind == MtfMapEditKind::SetCells) {
    if (operation.cells.empty()) {
      error = WorkspaceError(
          "invalid_operation",
          "setCells requires at least one cell entry",
          "Provide cells with x, y, and value.");
      return false;
    }
    for (std::size_t i = 0; i < operation.cells.size(); i++) {
      const MtfMapCellEdit& cell = operation.cells[i];
      if (cell.x < 0 || cell.x >= updated.width || cell.y < 0 ||
          cell.y >= updated.height) {
        error = WorkspaceError(
            "index_out_of_range",
            "setCells entry " + std::to_string(i) +
                " has coordinates outside the map dimensions",
            "Use x within 0..mapWidth-1 and y within 0..mapHeight-1.");
        return false;
      }
      if (cell.value < 0 || cell.value >= supertiles.count) {
        error = WorkspaceError(
            "index_out_of_range",
            "setCells entry " + std::to_string(i) +
                " has supertile index outside the sibling supertile count",
            "Use supertile indices within the sibling .SC4Super count.");
        return false;
      }
    }
    for (std::size_t i = 0; i < operation.cells.size(); i++) {
      const MtfMapCellEdit& cell = operation.cells[i];
      updated.cells[static_cast<std::size_t>(cell.y * updated.width +
                                             cell.x)] = cell.value;
    }
  } else {
    if (!operation.hasWidth || !operation.hasHeight) {
      error = WorkspaceError("invalid_operation",
                             "resize requires width and height fields",
                             "Provide new map width and height.");
      return false;
    }
    if (operation.width < mtf_limits::MapDimensionMin ||
        operation.width > mtf_limits::MapDimensionMax ||
        operation.height < mtf_limits::MapDimensionMin ||
        operation.height > mtf_limits::MapDimensionMax) {
      error = WorkspaceError(
          "invalid_map", "Map dimensions must be within 1..1024",
          "Use width and height between 1 and 1024 supertiles.");
      return false;
    }
    MtfMap resized;
    resized.width = operation.width;
    resized.height = operation.height;
    resized.cells.assign(
        static_cast<std::size_t>(resized.width) * resized.height, 0);
    int copyWidth = std::min(updated.width, resized.width);
    int copyHeight = std::min(updated.height, resized.height);
    for (int row = 0; row < copyHeight; row++) {
      for (int column = 0; column < copyWidth; column++) {
        resized.cells[static_cast<std::size_t>(row * resized.width +
                                               column)] =
            updated.cells[static_cast<std::size_t>(row * updated.width +
                                                   column)];
      }
    }
    updated = resized;
  }

  std::vector<unsigned char> updatedBytes;
  if (!encodeMtfMap(updated, reference, updatedBytes, error)) return false;
  if (!writeFiles(std::vector<std::string>(1, canonical),
                  std::vector<std::vector<unsigned char>>(1, updatedBytes),
                  error)) {
    return false;
  }
  result = MtfMutationResult();
  result.path = relative;
  result.revision = contentRevision(updatedBytes);
  result.mapWidth = updated.width;
  result.mapHeight = updated.height;
  result.indexByteSize = indexByteSize;
  result.tileWidth = updated.width * supertiles.gridWidth;
  result.tileHeight = updated.height * supertiles.gridHeight;
  result.hasSiblingSupertiles = true;
  result.siblingSupertiles = reference;
  return true;
}
