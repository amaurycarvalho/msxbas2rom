// NOLINTBEGIN

#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "in_memory_workspace_file_system.h"
#include "mtf_codec.h"
#include "mtf_service.h"
#include "source_revision.h"
#include "workspace_path_resolver.h"

namespace {

MtfPalette makePalette() {
  MtfPalette palette;
  for (int i = 0; i < 16; i++) {
    palette.colors.push_back(MtfColor(i % 8, (i + 1) % 8, (i + 2) % 8));
  }
  return palette;
}

MtfTile makeTile(unsigned char pattern, int fg, int bg) {
  MtfTile tile;
  for (int row = 0; row < 8; row++) {
    MtfTileRow value;
    value.bits = "00000000";
    if (row == 0) {
      for (int bit = 0; bit < 8; bit++) {
        value.bits[static_cast<std::size_t>(bit)] =
            (pattern & (1 << (7 - bit))) ? '1' : '0';
      }
    }
    value.fg = fg;
    value.bg = bg;
    tile.rows.push_back(value);
  }
  return tile;
}

MtfTileset makeTileset(int count, int limit) {
  MtfTileset tileset;
  tileset.tileCount = count;
  tileset.tileLimit = limit;
  for (int i = 0; i < count; i++) {
    tileset.tiles.push_back(
        makeTile(static_cast<unsigned char>(i & 0xFF), i % 16, (i + 1) % 16));
  }
  return tileset;
}

MtfSupertiles makeSupertiles(int count, int width, int height, int limit) {
  MtfSupertiles supertiles;
  supertiles.count = count;
  supertiles.gridWidth = width;
  supertiles.gridHeight = height;
  supertiles.limit = limit;
  for (int i = 0; i < count; i++) {
    MtfSupertile supertile;
    for (int cell = 0; cell < width * height; cell++) {
      supertile.tiles.push_back(0);
    }
    supertiles.supertiles.push_back(supertile);
  }
  return supertiles;
}

MtfMap makeMap(int width, int height) {
  MtfMap map;
  map.width = width;
  map.height = height;
  map.cells.assign(static_cast<std::size_t>(width) * height, 0);
  return map;
}

struct MtfFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<MtfService> service;

  MtfFixture() {
    fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    resolver->initialize("/ws", error);
    service = std::make_shared<MtfService>(fs, resolver);
  }

  void addBinary(const std::string& relative,
                 const std::vector<unsigned char>& bytes) {
    fs->addBinaryFile("/ws/" + relative, bytes);
  }

  std::vector<unsigned char> readBytes(const std::string& relative) {
    std::vector<unsigned char> bytes;
    std::string error;
    REQUIRE(fs->readBinary("/ws/" + relative, bytes, error) == true);
    return bytes;
  }

  std::vector<unsigned char> encodePalette(const MtfPalette& palette) {
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfPalette(palette, bytes, error) == true);
    return bytes;
  }

  std::vector<unsigned char> encodeTileset(const MtfTileset& tileset) {
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfTileset(tileset, bytes, error) == true);
    return bytes;
  }

  std::vector<unsigned char> encodeSupertiles(
      const MtfSupertiles& supertiles) {
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfSupertiles(supertiles, bytes, error) == true);
    return bytes;
  }

  std::vector<unsigned char> encodeMap(const MtfMap& map, int supertileCount,
                                       int gridWidth, int gridHeight,
                                       int indexByteSize) {
    MtfSupertilesReference reference;
    reference.count = supertileCount;
    reference.gridWidth = gridWidth;
    reference.gridHeight = gridHeight;
    reference.indexByteSize = indexByteSize;
    std::vector<unsigned char> bytes;
    WorkspaceError error;
    REQUIRE(encodeMtfMap(map, reference, bytes, error) == true);
    return bytes;
  }
};

struct FailingWorkspaceFileSystem : public InMemoryWorkspaceFileSystem {
  std::string failPath;

  FailingWorkspaceFileSystem() : failPath() {}

  bool writeBinaryAtomic(const std::string& path,
                         const std::vector<unsigned char>& content,
                         std::string& error) override {
    if (path == failPath) {
      error = "simulated sibling write failure";
      return false;
    }
    return InMemoryWorkspaceFileSystem::writeBinaryAtomic(path, content,
                                                          error);
  }
};

}  // namespace

TEST_SUITE("MTF service palette") {
  TEST_CASE("Reads, writes, replaces, and edits palette with revisions") {
    MtfFixture fixture;
    MtfPalette palette = makePalette();
    MtfMutationResult mutation;
    WorkspaceError error;
    REQUIRE(fixture.service->writePalette("gfx.SC4Pal", palette, "", mutation,
                                          error) == true);
    CHECK(mutation.path == "gfx.SC4Pal");
    CHECK(mutation.revision == contentRevision(fixture.readBytes("gfx.SC4Pal")));
    CHECK(fixture.readBytes("gfx.SC4Pal").size() == 52);

    MtfPaletteReadResult read;
    REQUIRE(fixture.service->readPalette("gfx.SC4Pal", read, error) == true);
    CHECK(read.path == "gfx.SC4Pal");
    CHECK(read.revision == mutation.revision);
    REQUIRE(read.palette.colors.size() == 16);
    CHECK(read.palette.colors[5].r == 5);
    CHECK(read.palette.colors[5].g == 6);
    CHECK(read.palette.colors[5].b == 7);

    CHECK(fixture.service->writePalette("gfx.SC4Pal", palette, "", mutation,
                                        error) == false);
    CHECK(error.code == "file_exists");
    CHECK(fixture.service->writePalette("gfx.SC4Pal", palette, "bogus",
                                        mutation, error) == false);
    CHECK(error.code == "revision_mismatch");
    REQUIRE(fixture.service->writePalette("gfx.SC4Pal", palette,
                                          mutation.revision, mutation,
                                          error) == true);

    MtfPaletteEditOperation setColor;
    setColor.kind = MtfPaletteEditKind::SetColor;
    setColor.hasIndex = true;
    setColor.index = 2;
    setColor.hasColor = true;
    setColor.color = MtfColor(7, 0, 5);
    std::string before = mutation.revision;
    REQUIRE(fixture.service->editPalette("gfx.SC4Pal", setColor, before,
                                         mutation, error) == true);
    CHECK(mutation.revision != before);
    REQUIRE(fixture.service->readPalette("gfx.SC4Pal", read, error) == true);
    CHECK(read.palette.colors[2].r == 7);
    CHECK(read.palette.colors[2].g == 0);
    CHECK(read.palette.colors[2].b == 5);
    CHECK(read.palette.colors[1].r == 1);
    CHECK(read.palette.colors[3].r == 3);

    MtfPaletteEditOperation setColors;
    setColors.kind = MtfPaletteEditKind::SetColors;
    MtfPaletteColorEntry entry0;
    entry0.index = 0;
    entry0.color = MtfColor(4, 4, 4);
    MtfPaletteColorEntry entry1;
    entry1.index = 15;
    entry1.color = MtfColor(1, 1, 1);
    setColors.entries.push_back(entry0);
    setColors.entries.push_back(entry1);
    REQUIRE(fixture.service->editPalette("gfx.SC4Pal", setColors,
                                         mutation.revision, mutation,
                                         error) == true);
    REQUIRE(fixture.service->readPalette("gfx.SC4Pal", read, error) == true);
    CHECK(read.palette.colors[0].r == 4);
    CHECK(read.palette.colors[15].g == 1);
    CHECK(read.palette.colors[2].r == 7);

    CHECK(fixture.service->editPalette("gfx.SC4Pal", setColor, before,
                                       mutation, error) == false);
    CHECK(error.code == "revision_mismatch");

    setColor.index = 16;
    CHECK(fixture.service->editPalette("gfx.SC4Pal", setColor,
                                       mutation.revision, mutation,
                                       error) == false);
    CHECK(error.code == "index_out_of_range");

    setColor.index = 0;
    setColor.color = MtfColor(8, 0, 0);
    CHECK(fixture.service->editPalette("gfx.SC4Pal", setColor,
                                       mutation.revision, mutation,
                                       error) == false);
    CHECK(error.code == "invalid_palette");
  }

  TEST_CASE("Rejects bad paths and extensions without touching files") {
    MtfFixture fixture;
    MtfPalette palette = makePalette();
    MtfMutationResult mutation;
    WorkspaceError error;
    CHECK(fixture.service->writePalette("../escape.SC4Pal", palette, "",
                                        mutation, error) == false);
    CHECK(error.code == "path_outside_workspace");
    CHECK(fixture.service->writePalette("gfx.sc4pal", palette, "", mutation,
                                        error) == false);
    CHECK(error.code == "invalid_extension");
    CHECK(fixture.service->writePalette("gfx.txt", palette, "", mutation,
                                        error) == false);
    CHECK(error.code == "invalid_extension");
    CHECK(fixture.fs->exists("/ws/gfx.sc4pal") == false);
    CHECK(fixture.fs->exists("/ws/gfx.txt") == false);
  }
}

TEST_SUITE("MTF service tileset") {
  TEST_CASE("Reads, writes, and edits tiles preserving sibling references") {
    MtfFixture fixture;
    MtfTileset tileset = makeTileset(4, 5);
    MtfSupertiles supertiles = makeSupertiles(1, 2, 1, 1);
    supertiles.supertiles[0].tiles[0] = 1;
    supertiles.supertiles[0].tiles[1] = 3;
    fixture.addBinary("gfx.SC4Tiles", fixture.encodeTileset(tileset));
    fixture.addBinary("gfx.SC4Super", fixture.encodeSupertiles(supertiles));

    MtfTilesetReadResult read;
    WorkspaceError error;
    REQUIRE(fixture.service->readTileset("gfx.SC4Tiles", false, 0, read,
                                         error) == true);
    CHECK(read.tileCount == 4);
    CHECK(read.tileLimit == 5);
    CHECK(read.tiles.size() == 4);
    const std::string revision = read.revision;

    REQUIRE(fixture.service->readTileset("gfx.SC4Tiles", true, 2, read,
                                         error) == true);
    CHECK(read.tiles.size() == 1);
    CHECK(read.tiles[0].index == 2);
    CHECK(fixture.service->readTileset("gfx.SC4Tiles", true, 4, read,
                                       error) == false);
    CHECK(error.code == "index_out_of_range");

    MtfTilesetEditOperation setTile;
    setTile.kind = MtfTilesetEditKind::SetTile;
    setTile.hasIndex = true;
    setTile.index = 1;
    setTile.hasTile = true;
    setTile.tile = makeTile(0xF0, 2, 3);
    MtfMutationResult mutation;
    REQUIRE(fixture.service->editTileset("gfx.SC4Tiles", setTile, revision,
                                         mutation, error) == true);
    REQUIRE(fixture.service->readTileset("gfx.SC4Tiles", true, 1, read,
                                         error) == true);
    CHECK(read.tiles[0].tile.rows[0].bits == "11110000");
    CHECK(read.tiles[0].tile.rows[0].fg == 2);
    CHECK(read.tiles[0].tile.rows[0].bg == 3);
    CHECK(mutation.relatedFiles.empty());

    MtfTilesetEditOperation insertTile;
    insertTile.kind = MtfTilesetEditKind::InsertTile;
    insertTile.hasIndex = true;
    insertTile.index = 2;
    insertTile.hasTile = true;
    insertTile.tile = makeTile(0x0F, 1, 1);
    std::string beforeInsert = mutation.revision;
    REQUIRE(fixture.service->editTileset("gfx.SC4Tiles", insertTile,
                                         beforeInsert, mutation, error) ==
            true);
    CHECK(mutation.tileCount == 5);
    CHECK(mutation.revision != beforeInsert);
    REQUIRE(mutation.relatedFiles.size() == 1);
    CHECK(mutation.relatedFiles[0].path == "gfx.SC4Super");
    CHECK(mutation.relatedFiles[0].role == "siblingSupertiles");
    CHECK(mutation.relatedFiles[0].revision ==
          contentRevision(fixture.readBytes("gfx.SC4Super")));
    std::vector<unsigned char> superBytes = fixture.readBytes("gfx.SC4Super");
    MtfSupertiles updatedSibling;
    int indexByteSize = 0;
    REQUIRE(decodeMtfSupertiles(superBytes, updatedSibling, indexByteSize,
                                error) == true);
    CHECK(updatedSibling.supertiles[0].tiles[0] == 1);
    CHECK(updatedSibling.supertiles[0].tiles[1] == 4);

    MtfTilesetEditOperation deleteReferenced;
    deleteReferenced.kind = MtfTilesetEditKind::DeleteTile;
    deleteReferenced.hasIndex = true;
    deleteReferenced.index = 1;
    CHECK(fixture.service->editTileset("gfx.SC4Tiles", deleteReferenced,
                                       mutation.revision, mutation,
                                       error) == false);
    CHECK(error.code == "referenced_item");

    MtfTilesetEditOperation deleteWithReplacement = deleteReferenced;
    deleteWithReplacement.hasReplacement = true;
    deleteWithReplacement.replacement = 2;
    std::string beforeDelete = mutation.revision;
    REQUIRE(fixture.service->editTileset("gfx.SC4Tiles",
                                         deleteWithReplacement, beforeDelete,
                                         mutation, error) == true);
    CHECK(mutation.tileCount == 4);
    REQUIRE(mutation.relatedFiles.size() == 1);
    superBytes = fixture.readBytes("gfx.SC4Super");
    REQUIRE(decodeMtfSupertiles(superBytes, updatedSibling, indexByteSize,
                                error) == true);
    CHECK(updatedSibling.supertiles[0].tiles[0] == 1);
    CHECK(updatedSibling.supertiles[0].tiles[1] == 3);

    MtfTilesetEditOperation deleteUnreferenced;
    deleteUnreferenced.kind = MtfTilesetEditKind::DeleteTile;
    deleteUnreferenced.hasIndex = true;
    deleteUnreferenced.index = 0;
    std::string beforeUnreferenced = mutation.revision;
    REQUIRE(fixture.service->editTileset("gfx.SC4Tiles", deleteUnreferenced,
                                         beforeUnreferenced, mutation,
                                         error) == true);
    CHECK(mutation.tileCount == 3);
    superBytes = fixture.readBytes("gfx.SC4Super");
    REQUIRE(decodeMtfSupertiles(superBytes, updatedSibling, indexByteSize,
                                error) == true);
    CHECK(updatedSibling.supertiles[0].tiles[0] == 0);
    CHECK(updatedSibling.supertiles[0].tiles[1] == 2);

    MtfTilesetEditOperation setLimit;
    setLimit.kind = MtfTilesetEditKind::SetTileLimit;
    setLimit.hasTileLimit = true;
    setLimit.tileLimit = 2;
    CHECK(fixture.service->editTileset("gfx.SC4Tiles", setLimit,
                                       mutation.revision, mutation,
                                       error) == false);
    CHECK(error.code == "invalid_tileset");
    setLimit.tileLimit = 10;
    REQUIRE(fixture.service->editTileset("gfx.SC4Tiles", setLimit,
                                         mutation.revision, mutation,
                                         error) == true);
    CHECK(mutation.tileLimit == 10);
  }

  TEST_CASE("Refuses invalid tileset edits and rollback on sibling failure") {
    MtfFixture fixture;
    fixture.addBinary("gfx.SC4Tiles", fixture.encodeTileset(makeTileset(2, 3)));
    fixture.addBinary("gfx.SC4Super",
                      fixture.encodeSupertiles(makeSupertiles(1, 1, 1, 1)));

    MtfTilesetEditOperation insertTile;
    insertTile.kind = MtfTilesetEditKind::InsertTile;
    insertTile.hasIndex = true;
    insertTile.index = 1;
    insertTile.hasTile = true;
    insertTile.tile = makeTile(0xAA, 0, 1);
    MtfMutationResult mutation;
    WorkspaceError error;
    MtfTilesetReadResult read;
    REQUIRE(fixture.service->readTileset("gfx.SC4Tiles", false, 0, read,
                                         error) == true);

    insertTile.index = 3;
    CHECK(fixture.service->editTileset("gfx.SC4Tiles", insertTile,
                                       read.revision, mutation, error) ==
          false);
    CHECK(error.code == "index_out_of_range");

    MtfTilesetEditOperation setTile;
    setTile.kind = MtfTilesetEditKind::SetTile;
    setTile.hasIndex = true;
    setTile.index = 1;
    setTile.hasTile = true;
    setTile.tile = makeTile(0x11, 0, 0);
    setTile.tile.rows[0].fg = 16;
    CHECK(fixture.service->editTileset("gfx.SC4Tiles", setTile, read.revision,
                                       mutation, error) == false);
    CHECK(error.code == "invalid_tileset");

    MtfTileset withInsufficientLimit = makeTileset(2, 2);
    CHECK(fixture.service->writeTileset("other.SC4Tiles",
                                        withInsufficientLimit, "", mutation,
                                        error) == true);
    MtfTileset shrink = makeTileset(1, 2);
    auto failingFs = std::make_shared<FailingWorkspaceFileSystem>();
    failingFs->addDirectory("/ws");
    failingFs->addBinaryFile("/ws/gfx.SC4Tiles",
                             fixture.readBytes("gfx.SC4Tiles"));
    failingFs->addBinaryFile("/ws/gfx.SC4Super",
                             fixture.readBytes("gfx.SC4Super"));
    failingFs->failPath = "/ws/gfx.SC4Tiles";
    auto failingResolver = std::make_shared<WorkspacePathResolver>(failingFs);
    WorkspaceError initError;
    failingResolver->initialize("/ws", initError);
    MtfService failingService(failingFs, failingResolver);
    MtfMutationResult failedMutation;
    REQUIRE(failingService.readTileset("gfx.SC4Tiles", false, 0, read,
                                       initError) == true);
    MtfTilesetEditOperation insert2;
    insert2.kind = MtfTilesetEditKind::InsertTile;
    insert2.hasIndex = true;
    insert2.index = 0;
    insert2.hasTile = true;
    insert2.tile = makeTile(0x22, 1, 1);
    CHECK(failingService.editTileset("gfx.SC4Tiles", insert2, read.revision,
                                     failedMutation, initError) == false);
    CHECK(initError.code == "write_error");
    std::vector<unsigned char> originalSuper = fixture.readBytes("gfx.SC4Super");
    std::vector<unsigned char> afterSuper;
    std::string readError;
    REQUIRE(failingFs->readBinary("/ws/gfx.SC4Super", afterSuper,
                                  readError) == true);
    CHECK(afterSuper == originalSuper);
    std::vector<unsigned char> afterTiles;
    REQUIRE(failingFs->readBinary("/ws/gfx.SC4Tiles", afterTiles,
                                  readError) == true);
    CHECK(afterTiles == fixture.readBytes("gfx.SC4Tiles"));

    (void)shrink;
  }
}

TEST_SUITE("MTF service supertiles") {
  TEST_CASE("Reads bounded pages and indexes with warnings") {
    MtfFixture fixture;
    MtfSupertiles supertiles = makeSupertiles(5, 2, 1, 5);
    fixture.addBinary("gfx.SC4Super", fixture.encodeSupertiles(supertiles));
    fixture.addBinary("gfx.SC4Tiles", fixture.encodeTileset(makeTileset(4, 4)));

    MtfSupertilesReadResult read;
    WorkspaceError error;
    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", true, 2, 0, 16,
                                            read, error) == true);
    CHECK(read.count == 5);
    CHECK(read.gridWidth == 2);
    CHECK(read.gridHeight == 1);
    CHECK(read.supertiles.size() == 1);
    CHECK(read.supertiles[0].index == 2);
    REQUIRE(read.supertiles[0].rows.size() == 1);
    CHECK(read.supertiles[0].rows[0].size() == 2);

    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 0, 2,
                                            read, error) == true);
    CHECK(read.offset == 0);
    CHECK(read.pageSize == 2);
    CHECK(read.total == 5);
    CHECK(read.supertiles.size() == 2);
    CHECK(read.hasNext == true);
    CHECK(read.nextOffset == 2);

    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 2, 2,
                                            read, error) == true);
    CHECK(read.supertiles[0].index == 2);
    CHECK(read.hasNext == true);
    CHECK(read.nextOffset == 4);

    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 4, 2,
                                            read, error) == true);
    CHECK(read.supertiles.size() == 1);
    CHECK(read.hasNext == false);
    CHECK(fixture.service->readSupertiles("gfx.SC4Super", true, 5, 0, 16,
                                          read, error) == false);
    CHECK(error.code == "index_out_of_range");
    CHECK(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 9, 2,
                                          read, error) == false);
    CHECK(error.code == "index_out_of_range");

    fixture.addBinary("other.SC4Super", fixture.encodeSupertiles(supertiles));
    REQUIRE(fixture.service->readSupertiles("other.SC4Super", false, 0, 0, 16,
                                            read, error) == true);
    REQUIRE(read.warnings.size() >= 1);
    CHECK(read.warnings[0].find("SC4Tiles") != std::string::npos);
  }

  TEST_CASE("Edits supertiles and shifts sibling map including 255 boundary") {
    MtfFixture fixture;
    MtfSupertiles supertiles = makeSupertiles(3, 1, 1, 5);
    supertiles.supertiles[0].tiles[0] = 1;
    supertiles.supertiles[1].tiles[0] = 0;
    supertiles.supertiles[2].tiles[0] = 2;
    fixture.addBinary("gfx.SC4Super", fixture.encodeSupertiles(supertiles));
    MtfMap map = makeMap(1, 1);
    map.cells[0] = 2;
    fixture.addBinary("gfx.SC4Map",
                      fixture.encodeMap(map, 3, 1, 1, 1));

    MtfSupertilesReadResult read;
    WorkspaceError error;
    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 0, 16,
                                            read, error) == true);
    const std::string revision = read.revision;

    MtfSupertilesEditOperation setSupertile;
    setSupertile.kind = MtfSupertilesEditKind::SetSupertile;
    setSupertile.hasIndex = true;
    setSupertile.index = 1;
    setSupertile.hasSupertile = true;
    setSupertile.supertile.tiles.push_back(2);
    MtfMutationResult mutation;
    REQUIRE(fixture.service->editSupertiles("gfx.SC4Super", setSupertile,
                                            revision, mutation, error) == true);
    CHECK(mutation.relatedFiles.empty());
    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", true, 1, 0, 16,
                                            read, error) == true);
    CHECK(read.supertiles[0].rows[0][0] == 2);

    MtfSupertilesEditOperation insertSupertile;
    insertSupertile.kind = MtfSupertilesEditKind::InsertSupertile;
    insertSupertile.hasIndex = true;
    insertSupertile.index = 1;
    insertSupertile.hasSupertile = true;
    insertSupertile.supertile.tiles.push_back(0);
    std::string beforeInsert = mutation.revision;
    REQUIRE(fixture.service->editSupertiles("gfx.SC4Super", insertSupertile,
                                            beforeInsert, mutation, error) ==
            true);
    CHECK(mutation.supertileCount == 4);
    REQUIRE(mutation.relatedFiles.size() == 1);
    CHECK(mutation.relatedFiles[0].path == "gfx.SC4Map");
    CHECK(mutation.relatedFiles[0].role == "siblingMap");
    MtfMap shifted;
    MtfSupertilesReference ref;
    ref.count = 4;
    ref.gridWidth = 1;
    ref.gridHeight = 1;
    ref.indexByteSize = 1;
    REQUIRE(decodeMtfMap(fixture.readBytes("gfx.SC4Map"), ref, shifted,
                         error) == true);
    CHECK(shifted.cells[0] == 3);

    MtfSupertilesEditOperation deleteReferenced;
    deleteReferenced.kind = MtfSupertilesEditKind::DeleteSupertile;
    deleteReferenced.hasIndex = true;
    deleteReferenced.index = 3;
    CHECK(fixture.service->editSupertiles("gfx.SC4Super", deleteReferenced,
                                          mutation.revision, mutation,
                                          error) == false);
    CHECK(error.code == "referenced_item");

    deleteReferenced.hasReplacement = true;
    deleteReferenced.replacement = 0;
    std::string beforeDelete = mutation.revision;
    REQUIRE(fixture.service->editSupertiles("gfx.SC4Super", deleteReferenced,
                                            beforeDelete, mutation, error) ==
            true);
    CHECK(mutation.supertileCount == 3);
    ref.count = 3;
    REQUIRE(decodeMtfMap(fixture.readBytes("gfx.SC4Map"), ref, shifted,
                         error) == true);
    CHECK(shifted.cells[0] == 0);

    MtfSupertilesEditOperation setLimit;
    setLimit.kind = MtfSupertilesEditKind::SetLimit;
    setLimit.hasLimit = true;
    setLimit.limit = 2;
    CHECK(fixture.service->editSupertiles("gfx.SC4Super", setLimit,
                                          mutation.revision, mutation,
                                          error) == false);
    CHECK(error.code == "invalid_supertiles");
    setLimit.limit = 10;
    REQUIRE(fixture.service->editSupertiles("gfx.SC4Super", setLimit,
                                            mutation.revision, mutation,
                                            error) == true);
    CHECK(mutation.supertileLimit == 10);
  }

  TEST_CASE("Crosses 255/256 boundary and rolls back sibling failures") {
    MtfFixture fixture;
    MtfSupertiles supertiles = makeSupertiles(255, 1, 1, 256);
    fixture.addBinary("gfx.SC4Super", fixture.encodeSupertiles(supertiles));
    MtfMap map = makeMap(1, 1);
    map.cells[0] = 254;
    fixture.addBinary("gfx.SC4Map", fixture.encodeMap(map, 255, 1, 1, 1));

    MtfSupertilesReadResult read;
    WorkspaceError error;
    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 0, 16,
                                            read, error) == true);
    MtfSupertilesEditOperation insertSupertile;
    insertSupertile.kind = MtfSupertilesEditKind::InsertSupertile;
    insertSupertile.hasIndex = true;
    insertSupertile.index = 0;
    insertSupertile.hasSupertile = true;
    insertSupertile.supertile.tiles.push_back(0);
    MtfMutationResult mutation;
    REQUIRE(fixture.service->editSupertiles(
                "gfx.SC4Super", insertSupertile, read.revision, mutation,
                error) == true);
    CHECK(mutation.supertileCount == 256);
    REQUIRE(mutation.relatedFiles.size() == 1);
    std::vector<unsigned char> superBytes = fixture.readBytes("gfx.SC4Super");
    CHECK(superBytes[0] == 0);
    CHECK(superBytes[1] == 0);
    CHECK(superBytes[2] == 1);
    std::vector<unsigned char> mapBytes = fixture.readBytes("gfx.SC4Map");
    CHECK(mapBytes.size() == 10);
    CHECK(mapBytes[8] == 0xFF);
    CHECK(mapBytes[9] == 0x00);

    MtfSupertilesReference wideRef;
    wideRef.count = 256;
    wideRef.gridWidth = 1;
    wideRef.gridHeight = 1;
    wideRef.indexByteSize = 2;
    MtfMap decoded;
    REQUIRE(decodeMtfMap(mapBytes, wideRef, decoded, error) == true);
    CHECK(decoded.cells[0] == 255);

    MtfSupertilesEditOperation deleteSupertile;
    deleteSupertile.kind = MtfSupertilesEditKind::DeleteSupertile;
    deleteSupertile.hasIndex = true;
    deleteSupertile.index = 0;
    REQUIRE(fixture.service->editSupertiles(
                "gfx.SC4Super", deleteSupertile, mutation.revision, mutation,
                error) == true);
    CHECK(mutation.supertileCount == 255);
    mapBytes = fixture.readBytes("gfx.SC4Map");
    CHECK(mapBytes.size() == 9);
    MtfSupertilesReference narrowRef;
    narrowRef.count = 255;
    narrowRef.gridWidth = 1;
    narrowRef.gridHeight = 1;
    narrowRef.indexByteSize = 1;
    REQUIRE(decodeMtfMap(mapBytes, narrowRef, decoded, error) == true);
    CHECK(decoded.cells[0] == 254);

    auto failingFs = std::make_shared<FailingWorkspaceFileSystem>();
    failingFs->addDirectory("/ws");
    failingFs->addBinaryFile("/ws/gfx.SC4Super", fixture.readBytes("gfx.SC4Super"));
    failingFs->addBinaryFile("/ws/gfx.SC4Map", fixture.readBytes("gfx.SC4Map"));
    failingFs->failPath = "/ws/gfx.SC4Map";
    auto failingResolver = std::make_shared<WorkspacePathResolver>(failingFs);
    WorkspaceError initError;
    failingResolver->initialize("/ws", initError);
    MtfService failingService(failingFs, failingResolver);
    MtfSupertilesReadResult failingRead;
    REQUIRE(failingService.readSupertiles("gfx.SC4Super", false, 0, 0, 16,
                                          failingRead, initError) == true);
    MtfSupertilesEditOperation insert2;
    insert2.kind = MtfSupertilesEditKind::InsertSupertile;
    insert2.hasIndex = true;
    insert2.index = 0;
    insert2.hasSupertile = true;
    insert2.supertile.tiles.push_back(0);
    MtfMutationResult failedMutation;
    CHECK(failingService.editSupertiles("gfx.SC4Super", insert2,
                                        failingRead.revision, failedMutation,
                                        initError) == false);
    CHECK(initError.code == "write_error");
    std::vector<unsigned char> afterSuper;
    std::string readError;
    REQUIRE(failingFs->readBinary("/ws/gfx.SC4Super", afterSuper,
                                  readError) == true);
    CHECK(afterSuper == fixture.readBytes("gfx.SC4Super"));
  }

  TEST_CASE("Writes supertiles and coordinates sibling map width") {
    MtfFixture fixture;
    MtfSupertiles oldSupertiles = makeSupertiles(3, 1, 1, 3);
    fixture.addBinary("gfx.SC4Super", fixture.encodeSupertiles(oldSupertiles));
    MtfMap map = makeMap(1, 2);
    map.cells[0] = 1;
    map.cells[1] = 2;
    fixture.addBinary("gfx.SC4Map", fixture.encodeMap(map, 3, 1, 1, 1));

    MtfSupertiles next = makeSupertiles(256, 1, 1, 256);
    MtfMutationResult mutation;
    WorkspaceError error;
    REQUIRE(fixture.service->writeSupertiles("gfx.SC4Super", next, "",
                                             mutation, error) == false);
    CHECK(error.code == "file_exists");
    MtfSupertilesReadResult read;
    REQUIRE(fixture.service->readSupertiles("gfx.SC4Super", false, 0, 0, 1,
                                            read, error) == true);
    REQUIRE(fixture.service->writeSupertiles("gfx.SC4Super", next,
                                             read.revision, mutation,
                                             error) == true);
    CHECK(mutation.relatedFiles.size() == 1);
    CHECK(fixture.readBytes("gfx.SC4Map").size() == 12);
    CHECK(fixture.readBytes("gfx.SC4Super")[0] == 0);
  }
}

TEST_SUITE("MTF service map") {
  TEST_CASE("Reads bounded windows and writes and edits map regions") {
    MtfFixture fixture;
    fixture.addBinary("gfx.SC4Super",
                      fixture.encodeSupertiles(makeSupertiles(4, 2, 1, 4)));
    MtfMap map = makeMap(4, 4);
    for (int i = 0; i < 16; i++) {
      map.cells[static_cast<std::size_t>(i)] = i % 4;
    }
    fixture.addBinary("gfx.SC4Map", fixture.encodeMap(map, 4, 2, 1, 1));

    MtfMapReadResult read;
    WorkspaceError error;
    REQUIRE(fixture.service->readMap("gfx.SC4Map", 1, 1, 2, 2, read, error) ==
            true);
    CHECK(read.mapWidth == 4);
    CHECK(read.mapHeight == 4);
    CHECK(read.indexByteSize == 1);
    CHECK(read.tileWidth == 8);
    CHECK(read.tileHeight == 4);
    CHECK(read.siblingSupertiles.count == 4);
    CHECK(read.windowX == 1);
    CHECK(read.windowY == 1);
    CHECK(read.windowWidth == 2);
    CHECK(read.windowHeight == 2);
    CHECK(read.rows.size() == 2);
    CHECK(read.rows[0][0] == 1);
    CHECK(read.rows[0][1] == 2);
    CHECK(read.rows[1][0] == 1);
    CHECK(read.rows[1][1] == 2);
    CHECK(read.hasMore == true);
    CHECK(read.nextY == 3);
    CHECK(fixture.service->readMap("gfx.SC4Map", 4, 0, 1, 1, read, error) ==
          false);
    CHECK(error.code == "index_out_of_range");

    REQUIRE(fixture.service->readMap("gfx.SC4Map", 0, 0, 64, 64, read,
                                     error) == true);
    CHECK(read.windowWidth == 4);
    CHECK(read.windowHeight == 4);
    CHECK(read.hasMore == false);

    MtfMapEditOperation setCell;
    setCell.kind = MtfMapEditKind::SetCell;
    setCell.hasX = true;
    setCell.hasY = true;
    setCell.hasValue = true;
    setCell.x = 1;
    setCell.y = 2;
    setCell.value = 3;
    MtfMutationResult mutation;
    REQUIRE(fixture.service->editMap("gfx.SC4Map", setCell, read.revision,
                                     mutation, error) == true);
    CHECK(mutation.mapWidth == 4);
    REQUIRE(fixture.service->readMap("gfx.SC4Map", 1, 2, 1, 1, read,
                                     error) == true);
    CHECK(read.rows[0][0] == 3);

    MtfMapEditOperation fillRect;
    fillRect.kind = MtfMapEditKind::FillRect;
    fillRect.hasX = fillRect.hasY = fillRect.hasWidth = fillRect.hasHeight =
        fillRect.hasValue = true;
    fillRect.x = 0;
    fillRect.y = 0;
    fillRect.width = 2;
    fillRect.height = 2;
    fillRect.value = 2;
    std::string beforeFill = mutation.revision;
    REQUIRE(fixture.service->editMap("gfx.SC4Map", fillRect, beforeFill,
                                     mutation, error) == true);
    REQUIRE(fixture.service->readMap("gfx.SC4Map", 0, 0, 2, 2, read,
                                     error) == true);
    CHECK(read.rows[0][0] == 2);
    CHECK(read.rows[0][1] == 2);
    CHECK(read.rows[1][0] == 2);
    CHECK(read.rows[1][1] == 2);

    MtfMapEditOperation setCells;
    setCells.kind = MtfMapEditKind::SetCells;
    setCells.cells.push_back(MtfMapCellEdit(0, 0, 0));
    setCells.cells.push_back(MtfMapCellEdit(3, 3, 1));
    std::string beforeCells = mutation.revision;
    REQUIRE(fixture.service->editMap("gfx.SC4Map", setCells, beforeCells,
                                     mutation, error) == true);
    REQUIRE(fixture.service->readMap("gfx.SC4Map", 0, 0, 4, 4, read,
                                     error) == true);
    CHECK(read.rows[0][0] == 0);
    CHECK(read.rows[3][3] == 1);

    MtfMapEditOperation resize;
    resize.kind = MtfMapEditKind::Resize;
    resize.hasWidth = resize.hasHeight = true;
    resize.width = 2;
    resize.height = 3;
    std::string beforeResize = mutation.revision;
    REQUIRE(fixture.service->editMap("gfx.SC4Map", resize, beforeResize,
                                     mutation, error) == true);
    CHECK(mutation.mapWidth == 2);
    CHECK(mutation.mapHeight == 3);
    REQUIRE(fixture.service->readMap("gfx.SC4Map", 0, 0, 2, 3, read,
                                     error) == true);
    CHECK(read.rows[0][0] == 0);
    CHECK(read.rows[0][1] == 2);
    CHECK(read.rows[2][1] == 3);

    MtfMapEditOperation badCell = setCell;
    badCell.value = 4;
    CHECK(fixture.service->editMap("gfx.SC4Map", badCell, mutation.revision,
                                   mutation, error) == false);
    CHECK(error.code == "index_out_of_range");
    MtfMapEditOperation badRect = fillRect;
    badRect.width = 10;
    CHECK(fixture.service->editMap("gfx.SC4Map", badRect, mutation.revision,
                                   mutation, error) == false);
    CHECK(error.code == "index_out_of_range");
    MtfMapEditOperation badResize = resize;
    badResize.width = 1025;
    CHECK(fixture.service->editMap("gfx.SC4Map", badResize,
                                   mutation.revision, mutation, error) ==
          false);
    CHECK(error.code == "invalid_map");
  }

  TEST_CASE("Requires sibling supertiles and validates map writes") {
    MtfFixture fixture;
    MtfMap map = makeMap(2, 2);
    MtfMutationResult mutation;
    WorkspaceError error;
    CHECK(fixture.service->writeMap("gfx.SC4Map", map, "", mutation, error) ==
          false);
    CHECK(error.code == "sibling_missing");

    fixture.addBinary("gfx.SC4Super",
                      fixture.encodeSupertiles(makeSupertiles(2, 1, 1, 2)));
    REQUIRE(fixture.service->writeMap("gfx.SC4Map", map, "", mutation,
                                      error) == true);
    CHECK(mutation.path == "gfx.SC4Map");
    CHECK(mutation.indexByteSize == 1);
    CHECK(mutation.hasSiblingSupertiles == true);
    CHECK(fixture.readBytes("gfx.SC4Map").size() == 8 + 4);

    MtfMap outOfRange = map;
    outOfRange.cells[0] = 2;
    CHECK(fixture.service->writeMap("gfx.SC4Map", outOfRange,
                                    mutation.revision, mutation, error) ==
          false);
    CHECK(error.code == "index_out_of_range");

    fixture.addBinary("other.SC4Map", fixture.encodeMap(map, 2, 1, 1, 1));
    MtfMapReadResult read;
    CHECK(fixture.service->readMap("other.SC4Map", 0, 0, 1, 1, read, error) ==
          false);
    CHECK(error.code == "sibling_missing");

    MtfSupertilesReference wide;
    wide.count = 4;
    wide.gridWidth = 32;
    wide.gridHeight = 32;
    wide.indexByteSize = 1;
    MtfMap oversized = makeMap(1024, 1);
    std::vector<unsigned char> bytes;
    CHECK(encodeMtfMap(oversized, wide, bytes, error) == false);
    CHECK(error.code == "compiler_compatibility");
  }
}

// NOLINTEND
