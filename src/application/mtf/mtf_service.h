#ifndef MTF_SERVICE_H_INCLUDED
#define MTF_SERVICE_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "mtf_document.h"
#include "workspace_error.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

struct MtfRelatedFile {
  std::string path;
  std::string role;
  std::string revision;
};

struct MtfMutationResult {
  std::string path;
  std::string revision;
  std::vector<MtfRelatedFile> relatedFiles;
  int tileCount;
  int tileLimit;
  int supertileCount;
  int gridWidth;
  int gridHeight;
  int supertileLimit;
  int mapWidth;
  int mapHeight;
  int indexByteSize;
  int tileWidth;
  int tileHeight;
  bool hasSiblingSupertiles;
  MtfSupertilesReference siblingSupertiles;

  MtfMutationResult()
      : tileCount(0),
        tileLimit(0),
        supertileCount(0),
        gridWidth(0),
        gridHeight(0),
        supertileLimit(0),
        mapWidth(0),
        mapHeight(0),
        indexByteSize(0),
        tileWidth(0),
        tileHeight(0),
        hasSiblingSupertiles(false) {}
};

struct MtfPaletteReadResult {
  std::string path;
  std::string revision;
  MtfPalette palette;
  std::vector<std::string> warnings;
};

struct MtfTilesetTileResult {
  int index;
  MtfTile tile;

  MtfTilesetTileResult() : index(0) {}
};

struct MtfTilesetReadResult {
  std::string path;
  std::string revision;
  int tileCount;
  int tileLimit;
  std::vector<MtfTilesetTileResult> tiles;
  std::vector<std::string> warnings;

  MtfTilesetReadResult() : tileCount(0), tileLimit(0) {}
};

struct MtfSupertileReadResult {
  int index;
  std::vector<std::vector<int>> rows;

  MtfSupertileReadResult() : index(0) {}
};

struct MtfSupertilesReadResult {
  std::string path;
  std::string revision;
  int count;
  int limit;
  int gridWidth;
  int gridHeight;
  int offset;
  int pageSize;
  int total;
  bool hasNext;
  int nextOffset;
  std::vector<MtfSupertileReadResult> supertiles;
  std::vector<std::string> warnings;

  MtfSupertilesReadResult()
      : count(0),
        limit(0),
        gridWidth(0),
        gridHeight(0),
        offset(0),
        pageSize(0),
        total(0),
        hasNext(false),
        nextOffset(0) {}
};

struct MtfMapReadResult {
  std::string path;
  std::string revision;
  int mapWidth;
  int mapHeight;
  int indexByteSize;
  int tileWidth;
  int tileHeight;
  int windowX;
  int windowY;
  int windowWidth;
  int windowHeight;
  bool hasMore;
  int nextY;
  std::vector<std::vector<int>> rows;
  MtfSupertilesReference siblingSupertiles;
  std::vector<std::string> warnings;

  MtfMapReadResult()
      : mapWidth(0),
        mapHeight(0),
        indexByteSize(0),
        tileWidth(0),
        tileHeight(0),
        windowX(0),
        windowY(0),
        windowWidth(0),
        windowHeight(0),
        hasMore(false),
        nextY(0) {}
};

enum class MtfPaletteEditKind { SetColor, SetColors };

struct MtfPaletteColorEntry {
  int index;
  MtfColor color;

  MtfPaletteColorEntry() : index(0) {}
};

struct MtfPaletteEditOperation {
  MtfPaletteEditKind kind;
  int index;
  bool hasIndex;
  MtfColor color;
  bool hasColor;
  std::vector<MtfPaletteColorEntry> entries;

  MtfPaletteEditOperation()
      : kind(MtfPaletteEditKind::SetColor),
        index(0),
        hasIndex(false),
        hasColor(false) {}
};

enum class MtfTilesetEditKind {
  SetTile,
  InsertTile,
  DeleteTile,
  SetTileLimit
};

struct MtfTilesetEditOperation {
  MtfTilesetEditKind kind;
  int index;
  bool hasIndex;
  MtfTile tile;
  bool hasTile;
  int tileLimit;
  bool hasTileLimit;
  int replacement;
  bool hasReplacement;

  MtfTilesetEditOperation()
      : kind(MtfTilesetEditKind::SetTile),
        index(0),
        hasIndex(false),
        hasTile(false),
        tileLimit(0),
        hasTileLimit(false),
        replacement(0),
        hasReplacement(false) {}
};

enum class MtfSupertilesEditKind {
  SetSupertile,
  InsertSupertile,
  DeleteSupertile,
  SetLimit
};

struct MtfSupertilesEditOperation {
  MtfSupertilesEditKind kind;
  int index;
  bool hasIndex;
  MtfSupertile supertile;
  bool hasSupertile;
  int limit;
  bool hasLimit;
  int replacement;
  bool hasReplacement;

  MtfSupertilesEditOperation()
      : kind(MtfSupertilesEditKind::SetSupertile),
        index(0),
        hasIndex(false),
        hasSupertile(false),
        limit(0),
        hasLimit(false),
        replacement(0),
        hasReplacement(false) {}
};

enum class MtfMapEditKind { SetCell, FillRect, SetCells, Resize };

struct MtfMapCellEdit {
  int x;
  int y;
  int value;

  MtfMapCellEdit() : x(0), y(0), value(0) {}
  MtfMapCellEdit(int cellX, int cellY, int cellValue)
      : x(cellX), y(cellY), value(cellValue) {}
};

struct MtfMapEditOperation {
  MtfMapEditKind kind;
  int x;
  int y;
  bool hasX;
  bool hasY;
  int value;
  bool hasValue;
  int width;
  int height;
  bool hasWidth;
  bool hasHeight;
  std::vector<MtfMapCellEdit> cells;

  MtfMapEditOperation()
      : kind(MtfMapEditKind::SetCell),
        x(0),
        y(0),
        hasX(false),
        hasY(false),
        value(0),
        hasValue(false),
        width(0),
        height(0),
        hasWidth(false),
        hasHeight(false) {}
};

class MtfService {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;

  bool resolvePathWithExtension(const std::string& path,
                                const std::string& extension,
                                std::string& canonical, std::string& relative,
                                WorkspaceError& error) const;
  bool checkRevision(const std::string& expectedRevision,
                     const std::string& currentRevision,
                     WorkspaceError& error) const;
  bool loadExistingBinary(const std::string& path,
                          const std::string& extension,
                          std::string& canonical, std::string& relative,
                          std::vector<unsigned char>& bytes,
                          std::string& revision,
                          WorkspaceError& error) const;
  bool siblingPath(const std::string& primaryCanonical,
                   const std::string& extension,
                   std::string& canonicalSibling,
                   std::string& relativeSibling,
                   WorkspaceError& error) const;
  bool loadSiblingSupertiles(const std::string& primaryCanonical,
                             bool& found, MtfSupertiles& supertiles,
                             int& indexByteSize,
                             std::vector<unsigned char>& raw,
                             std::string& canonicalSibling,
                             std::string& relativeSibling,
                             WorkspaceError& error) const;
  bool loadSiblingTileset(const std::string& primaryCanonical, bool& found,
                          MtfTileset& tileset,
                          std::string& canonicalSibling,
                          std::string& relativeSibling,
                          WorkspaceError& error) const;
  bool loadSiblingMap(const std::string& primaryCanonical, bool& found,
                      std::vector<unsigned char>& raw,
                      std::string& canonicalSibling,
                      std::string& relativeSibling,
                      WorkspaceError& error) const;
  bool validateSupertileReferences(const MtfSupertiles& supertiles,
                                   bool hasTileset,
                                   const MtfTileset& tileset,
                                   WorkspaceError& error) const;
  bool writeFiles(const std::vector<std::string>& canonicalPaths,
                  const std::vector<std::vector<unsigned char>>& contents,
                  WorkspaceError& error) const;

 public:
  MtfService(std::shared_ptr<WorkspaceFileSystem> fileSystem,
             std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool readPalette(const std::string& path, MtfPaletteReadResult& result,
                   WorkspaceError& error) const;
  bool writePalette(const std::string& path, const MtfPalette& palette,
                    const std::string& expectedRevision,
                    MtfMutationResult& result, WorkspaceError& error);
  bool editPalette(const std::string& path,
                   const MtfPaletteEditOperation& operation,
                   const std::string& expectedRevision,
                   MtfMutationResult& result, WorkspaceError& error);

  bool readTileset(const std::string& path, bool hasTile, int tile,
                   MtfTilesetReadResult& result, WorkspaceError& error) const;
  bool writeTileset(const std::string& path, const MtfTileset& tileset,
                    const std::string& expectedRevision,
                    MtfMutationResult& result, WorkspaceError& error);
  bool editTileset(const std::string& path,
                   const MtfTilesetEditOperation& operation,
                   const std::string& expectedRevision,
                   MtfMutationResult& result, WorkspaceError& error);

  bool readSupertiles(const std::string& path, bool hasIndex, int index,
                      int offset, int pageSize,
                      MtfSupertilesReadResult& result,
                      WorkspaceError& error) const;
  bool writeSupertiles(const std::string& path,
                       const MtfSupertiles& supertiles,
                       const std::string& expectedRevision,
                       MtfMutationResult& result, WorkspaceError& error);
  bool editSupertiles(const std::string& path,
                      const MtfSupertilesEditOperation& operation,
                      const std::string& expectedRevision,
                      MtfMutationResult& result, WorkspaceError& error);

  bool readMap(const std::string& path, int x, int y, int width, int height,
               MtfMapReadResult& result, WorkspaceError& error) const;
  bool writeMap(const std::string& path, const MtfMap& map,
                const std::string& expectedRevision,
                MtfMutationResult& result, WorkspaceError& error);
  bool editMap(const std::string& path,
               const MtfMapEditOperation& operation,
               const std::string& expectedRevision,
               MtfMutationResult& result, WorkspaceError& error);
};

#endif  // MTF_SERVICE_H_INCLUDED
