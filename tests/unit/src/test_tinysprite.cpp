// NOLINTBEGIN

#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "in_memory_resource_content_source.h"
#include "in_memory_workspace_file_system.h"
#include "pletter.h"
#include "resource_spr_reader.h"
#include "snapshot_staleness_checker.h"
#include "source_revision.h"
#include "tiny_sprite_codec.h"
#include "tiny_sprite_expansion.h"
#include "tiny_sprite_service.h"
#include "workspace_path_resolver.h"

namespace {

std::string makeSpriteText(const std::string& type,
                           std::vector<std::string> rows) {
  std::string content = "!type\n" + type + "\n#Slot 0\n";
  for (std::size_t i = 0; i < rows.size(); i++) {
    content += rows[i] + "\n";
  }
  return content;
}

std::vector<std::string> transparentRows() {
  return std::vector<std::string>(16, std::string(16, '.'));
}

TinySpriteDocument makeDocument(TinySpriteType type, int slotCount) {
  TinySpriteDocument document;
  document.type = type;
  for (int i = 0; i < slotCount; i++) {
    TinySpriteSlot slot;
    slot.rows = transparentRows();
    document.slots.push_back(slot);
  }
  return document;
}

struct TinySpriteFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<TinySpriteService> service;

  TinySpriteFixture() {
    fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    resolver->initialize("/ws", error);
    service = std::make_shared<TinySpriteService>(fs, resolver);
  }

  std::string readAll(const std::string& path) {
    std::string content;
    std::string error;
    REQUIRE(fs->readText(path, content, error) == true);
    return content;
  }
};

}  // namespace

TEST_SUITE("TinySprite codec") {
  TEST_CASE("Parses and serializes MSX1 and MSX2 round trips") {
    std::vector<std::string> rows = transparentRows();
    rows[0] = "1...............";
    rows[1] = ".2.............F";
    rows[15] = "0123456789ABCDEF";

    TinySpriteParseResult msx1 =
        parseTinySpriteText(makeSpriteText("msx1", rows));
    REQUIRE(msx1.ok == true);
    CHECK(msx1.document.type == TinySpriteType::Msx1);
    REQUIRE(msx1.document.slots.size() == 1);
    CHECK(msx1.document.slots[0].rows[0] == rows[0]);
    CHECK(msx1.document.slots[0].rows[15] == ".123456789ABCDEF");
    CHECK(msx1.document.newline == "\n");
    CHECK(msx1.document.finalNewline == true);

    std::string serialized = serializeTinySpriteText(msx1.document);
    TinySpriteParseResult reparsed = parseTinySpriteText(serialized);
    REQUIRE(reparsed.ok == true);
    CHECK(reparsed.document.type == TinySpriteType::Msx1);
    REQUIRE(reparsed.document.slots.size() == 1);
    CHECK(reparsed.document.slots[0].rows == msx1.document.slots[0].rows);
    CHECK(serialized.find("!type\nmsx1\n#Slot 0\n") == 0);

    TinySpriteParseResult msx2 =
        parseTinySpriteText(makeSpriteText("MSX2", rows));
    REQUIRE(msx2.ok == true);
    CHECK(msx2.document.type == TinySpriteType::Msx2);
    CHECK(msx2.warnings.size() == 2);
    CHECK(serializeTinySpriteText(msx2.document).find("msx2") !=
          std::string::npos);
  }

  TEST_CASE("Normalizes non-canonical input and reports colors") {
    std::vector<std::string> rows = transparentRows();
    rows[2] = "0000000000000001";
    rows[3] = "a00000000000000F";
    std::string content = "!type\r\nMSX1\r\n#slot custom\r\n";
    for (std::size_t i = 0; i < rows.size(); i++) {
      content += rows[i];
      if (i != rows.size() - 1) content += "\r\n";
    }

    TinySpriteParseResult parsed = parseTinySpriteText(content);
    REQUIRE(parsed.ok == true);
    CHECK(parsed.document.newline == "\r\n");
    CHECK(parsed.document.finalNewline == false);
    CHECK(parsed.document.slots[0].rows[2] == "...............1");
    CHECK(parsed.document.slots[0].rows[3] == "A..............F");
    CHECK(parsed.warnings.size() >= 2);

    std::vector<std::string> colors =
        tinySpriteSlotColors(parsed.document.slots[0]);
    REQUIRE(colors.size() == 3);
    CHECK(colors[0] == "1");
    CHECK(colors[1] == "A");
    CHECK(colors[2] == "F");

    std::string serialized = serializeTinySpriteText(parsed.document);
    CHECK(serialized.find("\r\n") != std::string::npos);
    CHECK(serialized.find("\n") != std::string::npos);
    CHECK(serialized.find("!type\r\nmsx1\r\n#Slot 0\r\n") == 0);
    CHECK(serialized[serialized.size() - 1] != '\n');
  }

  TEST_CASE("Reports malformed TinySprite diagnostics") {
    TinySpriteParseResult missingHeader =
        parseTinySpriteText("msx1\n#Slot 0\n");
    CHECK(missingHeader.ok == false);
    REQUIRE(missingHeader.diagnostics.size() == 1);
    CHECK(missingHeader.diagnostics[0].code == "missing_type");

    TinySpriteParseResult unknownType =
        parseTinySpriteText("!type\nmsx9\n#Slot 0\n");
    CHECK(unknownType.ok == false);
    REQUIRE(unknownType.diagnostics.size() == 1);
    CHECK(unknownType.diagnostics[0].code == "unknown_type");

    TinySpriteParseResult noSlots = parseTinySpriteText("!type\nmsx1\n");
    CHECK(noSlots.ok == false);
    REQUIRE(noSlots.diagnostics.size() == 1);
    CHECK(noSlots.diagnostics[0].code == "invalid_structure");

    std::vector<std::string> rows = transparentRows();
    rows[4] = "123";
    TinySpriteParseResult wrongWidth =
        parseTinySpriteText(makeSpriteText("msx1", rows));
    CHECK(wrongWidth.ok == false);
    REQUIRE(wrongWidth.diagnostics.size() == 1);
    CHECK(wrongWidth.diagnostics[0].slot == 0);
    CHECK(wrongWidth.diagnostics[0].row == 4);
    CHECK(wrongWidth.diagnostics[0].message.find("slot 0 row 4") !=
          std::string::npos);
    CHECK(wrongWidth.diagnostics[0].message.find("got 3") != std::string::npos);

    rows = transparentRows();
    rows[5] = "123456789012345G";
    TinySpriteParseResult badCharacter =
        parseTinySpriteText(makeSpriteText("msx2", rows));
    CHECK(badCharacter.ok == false);
    REQUIRE(badCharacter.diagnostics.size() == 1);
    CHECK(badCharacter.diagnostics[0].slot == 0);
    CHECK(badCharacter.diagnostics[0].row == 5);
    CHECK(badCharacter.diagnostics[0].message.find("unsupported character") !=
          std::string::npos);

    rows = transparentRows();
    rows.pop_back();
    TinySpriteParseResult missingRows =
        parseTinySpriteText(makeSpriteText("msx1", rows));
    CHECK(missingRows.ok == false);
    REQUIRE(missingRows.diagnostics.size() == 1);
    CHECK(missingRows.diagnostics[0].slot == 0);
    CHECK(missingRows.diagnostics[0].message.find("expected 16") !=
          std::string::npos);

    rows = transparentRows();
    rows.push_back(std::string(16, '.'));
    TinySpriteParseResult extraRows =
        parseTinySpriteText(makeSpriteText("msx1", rows));
    CHECK(extraRows.ok == false);
    REQUIRE(extraRows.diagnostics.size() == 1);
    CHECK(extraRows.diagnostics[0].code == "invalid_structure");
  }

  TEST_CASE("Expansion matches ResourceSprReader for MSX1 and MSX2 layouts") {
    std::vector<std::string> rows = transparentRows();
    rows[0] = "1.......2.......";
    rows[8] = "F...............";

    TinySpriteParseResult parsed =
        parseTinySpriteText(makeSpriteText("msx1", rows));
    REQUIRE(parsed.ok == true);
    TinySpriteExpansionResult msx1 = expandTinySprite(parsed.document);
    CHECK(msx1.requestedPatterns == 3);
    CHECK(msx1.emittedPatterns == 3);
    CHECK(msx1.overflow == false);
    CHECK(msx1.slotPatterns.size() == 1);
    CHECK(msx1.slotPatterns[0] == 3);
    CHECK(msx1.bytes.size() == 2 + 3 * 32 + 3);

    auto source = std::make_shared<InMemoryResourceContentSource>();
    source->addText("test.spr", makeSpriteText("msx1", rows));
    ResourceSprReader reader("test.spr", source);
    REQUIRE(reader.load() == true);
    CHECK(reader.unpackedSize == static_cast<int>(msx1.bytes.size()));
    Pletter pletter;
    std::vector<unsigned char> packed;
    REQUIRE(pletter.pack(msx1.bytes.data(),
                         static_cast<int>(msx1.bytes.size()),
                         packed) > 0);
    CHECK(reader.packedSize == static_cast<int>(packed.size()));
    REQUIRE(reader.data.size() == 1);
    CHECK(reader.data[0] == packed);

    rows = transparentRows();
    rows[0] = "123.............";
    rows[1] = "F...............";
    rows[15] = "...............A";
    TinySpriteParseResult msx2Parsed =
        parseTinySpriteText(makeSpriteText("msx2", rows));
    REQUIRE(msx2Parsed.ok == true);
    TinySpriteExpansionResult msx2 = expandTinySprite(msx2Parsed.document);
    CHECK(msx2.requestedPatterns == 3);
    CHECK(msx2.emittedPatterns == 3);
    CHECK(msx2.overflow == false);
    CHECK(msx2.slotPatterns[0] == 3);
    CHECK(msx2.bytes.size() == 2 + 3 * 32 + 3 * 16);
    CHECK(msx2.bytes[2 + 3 * 32] == 1);
    CHECK(msx2.bytes[2 + 3 * 32 + 1] == 15);
    CHECK(msx2.bytes[2 + 3 * 32 + 16] == 2);
    CHECK(msx2.bytes[2 + 3 * 32 + 17] == 0);
    CHECK(msx2.bytes[2 + 3 * 32 + 32] == 3);
    CHECK(msx2.bytes[2 + 3 * 32 + 15] == 10);

    auto source2 = std::make_shared<InMemoryResourceContentSource>();
    source2->addText("test2.spr", makeSpriteText("msx2", rows));
    ResourceSprReader reader2("test2.spr", source2);
    REQUIRE(reader2.load() == true);
    CHECK(reader2.unpackedSize == static_cast<int>(msx2.bytes.size()));
    std::vector<unsigned char> packed2;
    REQUIRE(pletter.pack(msx2.bytes.data(),
                         static_cast<int>(msx2.bytes.size()),
                         packed2) > 0);
    CHECK(reader2.packedSize == static_cast<int>(packed2.size()));
    REQUIRE(reader2.data.size() == 1);
    CHECK(reader2.data[0] == packed2);
  }

  TEST_CASE("Expansion parity covers all four quadrants") {
    std::vector<std::string> rows = transparentRows();
    rows[0] = "1.......2.......";
    rows[8] = "3.......4.......";
    TinySpriteParseResult parsed =
        parseTinySpriteText(makeSpriteText("msx1", rows));
    REQUIRE(parsed.ok == true);
    TinySpriteExpansionResult expansion = expandTinySprite(parsed.document);
    CHECK(expansion.requestedPatterns == 4);
    CHECK(expansion.bytes.size() == 2 + 4 * 32 + 4);
    CHECK(expansion.bytes[2 + 0 * 32 + 0] == 0x80);
    CHECK(expansion.bytes[2 + 1 * 32 + 16] == 0x80);
    CHECK(expansion.bytes[2 + 2 * 32 + 8] == 0x80);
    CHECK(expansion.bytes[2 + 3 * 32 + 24] == 0x80);

    auto source = std::make_shared<InMemoryResourceContentSource>();
    source->addText("quadrant.spr", makeSpriteText("msx1", rows));
    ResourceSprReader reader("quadrant.spr", source);
    REQUIRE(reader.load() == true);
    Pletter pletter;
    std::vector<unsigned char> packed;
    REQUIRE(pletter.pack(expansion.bytes.data(),
                         static_cast<int>(expansion.bytes.size()),
                         packed) > 0);
    CHECK(reader.data.size() == 1);
    CHECK(reader.data[0] == packed);
  }

  TEST_CASE("Expansion parity preserves legacy 64-pattern truncation") {
    std::string content = "!type\nmsx1\n";
    for (int slot = 0; slot < 70; slot++) {
      content += "#Slot " + std::to_string(slot) + "\n";
      content += "1000000000000000\n";
      for (int row = 1; row < 16; row++) {
        content += "................\n";
      }
    }
    TinySpriteParseResult parsed = parseTinySpriteText(content);
    REQUIRE(parsed.ok == true);
    TinySpriteExpansionResult expansion = expandTinySprite(parsed.document);
    CHECK(expansion.requestedPatterns == 70);
    CHECK(expansion.emittedPatterns == 64);
    CHECK(expansion.overflow == true);
    CHECK(expansion.patternLimit == 64);
    CHECK(expansion.slotPatterns.size() == 70);
    CHECK(expansion.bytes.size() == 2 + 64 * 32 + 64);

    auto source = std::make_shared<InMemoryResourceContentSource>();
    source->addText("overflow.spr", content);
    ResourceSprReader reader("overflow.spr", source);
    REQUIRE(reader.load() == true);
    CHECK(reader.unpackedSize == static_cast<int>(expansion.bytes.size()));
    Pletter pletter;
    std::vector<unsigned char> packed;
    REQUIRE(pletter.pack(expansion.bytes.data(),
                         static_cast<int>(expansion.bytes.size()),
                         packed) > 0);
    CHECK(reader.data.size() == 1);
    CHECK(reader.data[0] == packed);

    std::string msx2Content = "!type\nmsx2\n";
    for (int slot = 0; slot < 5; slot++) {
      msx2Content += "#Slot " + std::to_string(slot) + "\n";
      msx2Content += "123456789ABCDEF.\n";
      for (int row = 1; row < 16; row++) {
        msx2Content += "................\n";
      }
    }
    TinySpriteParseResult msx2Parsed = parseTinySpriteText(msx2Content);
    REQUIRE(msx2Parsed.ok == true);
    TinySpriteExpansionResult msx2Expansion =
        expandTinySprite(msx2Parsed.document);
    CHECK(msx2Expansion.requestedPatterns == 75);
    CHECK(msx2Expansion.emittedPatterns == 64);
    CHECK(msx2Expansion.overflow == true);
    CHECK(msx2Expansion.bytes.size() == 2 + 64 * 32 + 64 * 16);

    auto source2 = std::make_shared<InMemoryResourceContentSource>();
    source2->addText("overflow2.spr", msx2Content);
    ResourceSprReader reader2("overflow2.spr", source2);
    REQUIRE(reader2.load() == true);
    CHECK(reader2.unpackedSize ==
          static_cast<int>(msx2Expansion.bytes.size()));
    std::vector<unsigned char> packed2;
    REQUIRE(pletter.pack(msx2Expansion.bytes.data(),
                         static_cast<int>(msx2Expansion.bytes.size()),
                         packed2) > 0);
    CHECK(reader2.data.size() == 1);
    CHECK(reader2.data[0] == packed2);
  }

  TEST_CASE("Normalizes document-shaped input with diagnostics") {
    TinySpriteDocument document;
    document.type = TinySpriteType::Msx2;
    document.slots.push_back(TinySpriteSlot());
    document.slots[0].rows = transparentRows();
    document.slots[0].rows[0] = "abcdef0123456789";
    document.newline = "\r\n";
    document.finalNewline = false;

    TinySpriteDocument normalized;
    std::vector<TinySpriteDiagnostic> diagnostics;
    std::vector<std::string> warnings;
    REQUIRE(normalizeTinySpriteDocument(document, normalized, diagnostics,
                                        warnings) == true);
    CHECK(diagnostics.empty());
    CHECK(warnings.size() == 1);
    CHECK(normalized.slots[0].rows[0] == "ABCDEF.123456789");
    CHECK(normalized.newline == "\r\n");
    CHECK(normalized.finalNewline == false);
    CHECK(serializeTinySpriteText(normalized).find("!type\r\nmsx2\r\n") == 0);
    CHECK(serializeTinySpriteText(normalized)[
              serializeTinySpriteText(normalized).size() - 1] != '\n');

    document.slots[0].rows[1] = "short";
    CHECK(normalizeTinySpriteDocument(document, normalized, diagnostics,
                                      warnings) == false);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].slot == 0);
    CHECK(diagnostics[0].row == 1);

    document.slots.clear();
    CHECK(normalizeTinySpriteDocument(document, normalized, diagnostics,
                                      warnings) == false);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].code == "invalid_structure");
  }
}

TEST_SUITE("TinySprite service") {
  TEST_CASE("Creates, reads, replaces, and selects TinySprite slots") {
    TinySpriteFixture fixture;
    TinySpriteDocument document = makeDocument(TinySpriteType::Msx1, 2);
    document.slots[0].rows[0] = "1.......2.......";
    document.slots[1].rows[15] = "...............F";

    TinySpriteMutationResult written;
    WorkspaceError error;
    REQUIRE(fixture.service->write("hero.spr", document, "", written, error) ==
            true);
    CHECK(written.path == "hero.spr");
    CHECK(written.type == TinySpriteType::Msx1);
    CHECK(written.slotCount == 2);
    CHECK(written.hardwarePatterns == 3);
    CHECK(written.patternLimit == 64);
    CHECK(written.revision.size() > 0);
    std::string content = fixture.readAll("/ws/hero.spr");
    CHECK(content.find("!type\nmsx1\n#Slot 0\n") == 0);
    CHECK(content.find("#Slot 1\n") != std::string::npos);
    CHECK(content[content.size() - 1] == '\n');

    TinySpriteReadResult read;
    REQUIRE(fixture.service->read("hero.spr", false, 0, read, error) == true);
    CHECK(read.path == "hero.spr");
    CHECK(read.revision == written.revision);
    CHECK(read.type == TinySpriteType::Msx1);
    CHECK(read.slotCount == 2);
    CHECK(read.hardwarePatterns == 3);
    CHECK(read.emittedHardwarePatterns == 3);
    CHECK(read.patternLimit == 64);
    REQUIRE(read.slots.size() == 2);
    CHECK(read.slots[0].index == 0);
    CHECK(read.slots[0].hardwarePatterns == 2);
    CHECK(read.slots[0].rows[0] == "1.......2.......");
    REQUIRE(read.slots[0].colors.size() == 2);
    CHECK(read.slots[0].colors[0] == "1");
    CHECK(read.slots[0].colors[1] == "2");
    CHECK(read.slots[1].index == 1);
    CHECK(read.slots[1].hardwarePatterns == 1);

    TinySpriteReadResult selected;
    REQUIRE(fixture.service->read("hero.spr", true, 1, selected, error) ==
            true);
    CHECK(selected.slotCount == 2);
    REQUIRE(selected.slots.size() == 1);
    CHECK(selected.slots[0].index == 1);
    CHECK(selected.slots[0].rows[15] == "...............F");
    CHECK(fixture.service->read("hero.spr", true, 2, selected, error) ==
          false);
    CHECK(error.code == "slot_out_of_range");

    TinySpriteMutationResult missingRevision;
    document.slots[0].rows[0] = "3...............";
    CHECK(fixture.service->write("hero.spr", document, "", missingRevision,
                                 error) == false);
    CHECK(error.code == "file_exists");
    CHECK(fixture.readAll("/ws/hero.spr") == content);

    CHECK(fixture.service->write("hero.spr", document, "wrong", missingRevision,
                                 error) == false);
    CHECK(error.code == "revision_mismatch");
    CHECK(fixture.readAll("/ws/hero.spr") == content);

    REQUIRE(fixture.service->write("hero.spr", document, written.revision,
                                   missingRevision, error) == true);
    CHECK(missingRevision.revision != written.revision);
    CHECK(fixture.readAll("/ws/hero.spr").find("3...............") !=
          std::string::npos);
  }

  TEST_CASE("Confines paths and validates TinySprite mutation inputs") {
    TinySpriteFixture fixture;
    TinySpriteDocument document = makeDocument(TinySpriteType::Msx1, 1);
    TinySpriteMutationResult written;
    WorkspaceError error;

    CHECK(fixture.service->write("../outside.spr", document, "", written,
                                 error) == false);
    CHECK(error.code == "path_outside_workspace");
    CHECK(fixture.service->write("hero.txt", document, "", written, error) ==
          false);
    CHECK(error.code == "invalid_extension");

    document.slots[0].rows[0] = "short";
    CHECK(fixture.service->write("bad.spr", document, "", written, error) ==
          false);
    CHECK(error.code == "invalid_tiny_sprite");
    CHECK(fixture.fs->exists("/ws/bad.spr") == false);

    document = makeDocument(TinySpriteType::Msx1, 1);
    document.slots[0].rows[0] = "123456789ABCDEFG";
    CHECK(fixture.service->write("bad.spr", document, "", written, error) ==
          false);
    CHECK(error.code == "invalid_tiny_sprite");

    document = makeDocument(TinySpriteType::Msx2, 0);
    CHECK(fixture.service->write("bad.spr", document, "", written, error) ==
          false);
    CHECK(error.code == "invalid_tiny_sprite");

    document = makeDocument(TinySpriteType::Msx1, 4);
    for (int slot = 0; slot < 4; slot++) {
      document.slots[slot].rows[0] = "123456789ABCDEF.";
    }
    TinySpriteMutationResult belowLimit;
    REQUIRE(fixture.service->write("limit.spr", document, "", belowLimit,
                                   error) == true);
    CHECK(belowLimit.hardwarePatterns == 60);
    document.slots.push_back(TinySpriteSlot());
    document.slots.back().rows = transparentRows();
    document.slots.back().rows[0] = "123456789ABCDEF.";
    CHECK(fixture.service->write("overflow.spr", document, "", written,
                                 error) == false);
    CHECK(error.code == "pattern_overflow");
    CHECK(error.message.find("64") != std::string::npos);
    CHECK(fixture.fs->exists("/ws/overflow.spr") == false);

    fixture.fs->addBinaryFile(
        "/ws/binary.spr",
        std::vector<unsigned char>{'!', 't', 'y', 'p', 'e', 0, 1, 2});
    TinySpriteReadResult read;
    CHECK(fixture.service->read("binary.spr", false, 0, read, error) == false);
    CHECK(error.code == "binary_file");
  }

  TEST_CASE("Edits slots semantically and preserves line endings") {
    TinySpriteFixture fixture;
    TinySpriteDocument document = makeDocument(TinySpriteType::Msx1, 2);
    document.slots[0].rows[0] = "1...............";
    document.slots[1].rows[0] = "2...............";

    TinySpriteMutationResult written;
    WorkspaceError error;
    REQUIRE(fixture.service->write("sprites.spr", document, "", written,
                                   error) == true);

    TinySpriteEditOperation setSlot;
    setSlot.kind = TinySpriteEditKind::SetSlot;
    setSlot.hasIndex = true;
    setSlot.index = 0;
    setSlot.hasSlot = true;
    setSlot.slot.rows = transparentRows();
    setSlot.slot.rows[0] = "3...............";
    TinySpriteMutationResult edited;
    REQUIRE(fixture.service->edit("sprites.spr", setSlot, written.revision,
                                  edited, error) == true);
    CHECK(edited.revision != written.revision);
    CHECK(edited.slotCount == 2);
    CHECK(fixture.readAll("/ws/sprites.spr").find("3...............") !=
          std::string::npos);
    CHECK(fixture.readAll("/ws/sprites.spr").find("2...............") !=
          std::string::npos);

    TinySpriteEditOperation insertSlot;
    insertSlot.kind = TinySpriteEditKind::InsertSlot;
    insertSlot.hasIndex = true;
    insertSlot.index = 1;
    insertSlot.hasSlot = true;
    insertSlot.slot.rows = transparentRows();
    insertSlot.slot.rows[1] = "A...............";
    TinySpriteMutationResult inserted;
    REQUIRE(fixture.service->edit("sprites.spr", insertSlot, edited.revision,
                                  inserted, error) == true);
    CHECK(inserted.slotCount == 3);
    std::string content = fixture.readAll("/ws/sprites.spr");
    CHECK(content.find("#Slot 2\n") != std::string::npos);

    TinySpriteEditOperation deleteSlot;
    deleteSlot.kind = TinySpriteEditKind::DeleteSlot;
    deleteSlot.hasIndex = true;
    deleteSlot.index = 1;
    TinySpriteMutationResult deleted;
    REQUIRE(fixture.service->edit("sprites.spr", deleteSlot,
                                  inserted.revision, deleted, error) == true);
    CHECK(deleted.slotCount == 2);
    CHECK(fixture.readAll("/ws/sprites.spr").find("A...............") ==
          std::string::npos);

    TinySpriteEditOperation setType;
    setType.kind = TinySpriteEditKind::SetType;
    setType.hasType = true;
    setType.type = TinySpriteType::Msx2;
    TinySpriteMutationResult retyped;
    REQUIRE(fixture.service->edit("sprites.spr", setType, deleted.revision,
                                  retyped, error) == true);
    CHECK(retyped.type == TinySpriteType::Msx2);
    CHECK(fixture.readAll("/ws/sprites.spr").find("!type\nmsx2\n") == 0);

    CHECK(fixture.service->edit("sprites.spr", deleteSlot, deleted.revision,
                                deleted, error) == false);
    CHECK(error.code == "revision_mismatch");

    deleteSlot.index = 0;
    TinySpriteMutationResult oneSlotDeleted;
    REQUIRE(fixture.service->edit("sprites.spr", deleteSlot, retyped.revision,
                                  oneSlotDeleted, error) == true);
    CHECK(oneSlotDeleted.slotCount == 1);
    CHECK(fixture.service->edit("sprites.spr", deleteSlot,
                                oneSlotDeleted.revision, deleted, error) ==
          false);
    CHECK(error.code == "last_slot_cannot_be_deleted");
    CHECK(fixture.readAll("/ws/sprites.spr").find("#Slot 0\n") !=
          std::string::npos);

    std::string crlfContent =
        "!type\r\nmsx1\r\n#Slot 0\r\n3...............";
    for (int row = 1; row < 16; row++) {
      crlfContent += "\r\n................";
    }
    fixture.fs->addTextFile("/ws/crlf.spr", crlfContent);
    TinySpriteEditOperation crlfEdit;
    crlfEdit.kind = TinySpriteEditKind::SetSlot;
    crlfEdit.hasIndex = true;
    crlfEdit.index = 0;
    crlfEdit.hasSlot = true;
    crlfEdit.slot.rows = transparentRows();
    crlfEdit.slot.rows[0] = "4...............";
    TinySpriteMutationResult crlfResult;
    REQUIRE(fixture.service->edit("crlf.spr", crlfEdit,
                                  contentRevision(crlfContent), crlfResult,
                                  error) == true);
    std::string updatedCrlf = fixture.readAll("/ws/crlf.spr");
    CHECK(updatedCrlf.find("!type\r\nmsx1\r\n#Slot 0\r\n") == 0);
    CHECK(updatedCrlf.find("4...............") != std::string::npos);
    CHECK(updatedCrlf[updatedCrlf.size() - 1] != '\n');

    TinySpriteEditOperation overflowInsert = insertSlot;
    overflowInsert.index = 0;
    overflowInsert.slot.rows = transparentRows();
    overflowInsert.slot.rows[0] = "123456789ABCDEF.";
    TinySpriteDocument limitDocument = makeDocument(TinySpriteType::Msx1, 4);
    for (int slot = 0; slot < 4; slot++) {
      limitDocument.slots[slot].rows[0] = "123456789ABCDEF.";
    }
    TinySpriteMutationResult limitWritten;
    REQUIRE(fixture.service->write("limit2.spr", limitDocument, "",
                                   limitWritten, error) == true);
    std::string limitContent = fixture.readAll("/ws/limit2.spr");
    CHECK(fixture.service->edit("limit2.spr", overflowInsert,
                                limitWritten.revision, deleted, error) ==
          false);
    CHECK(error.code == "pattern_overflow");
    CHECK(fixture.readAll("/ws/limit2.spr") == limitContent);
  }

  TEST_CASE("TinySprite edits invalidate compilation dependency snapshots") {
    TinySpriteFixture fixture;
    TinySpriteDocument document = makeDocument(TinySpriteType::Msx1, 1);
    TinySpriteMutationResult written;
    WorkspaceError error;
    REQUIRE(fixture.service->write("hero.spr", document, "", written, error) ==
            true);

    CompilationSnapshot snapshot;
    snapshot.primaryInput = "/ws/program.bas";
    snapshot.result.success = true;
    snapshot.result.dependencyRevisions["/ws/hero.spr"] = written.revision;
    SnapshotStalenessChecker checker(fixture.fs, fixture.resolver);
    std::string changed;
    CHECK(checker.isStale(snapshot, changed) == false);

    TinySpriteEditOperation edit;
    edit.kind = TinySpriteEditKind::SetSlot;
    edit.hasIndex = true;
    edit.index = 0;
    edit.hasSlot = true;
    edit.slot.rows = transparentRows();
    edit.slot.rows[0] = "1...............";
    TinySpriteMutationResult edited;
    REQUIRE(fixture.service->edit("hero.spr", edit, written.revision, edited,
                                  error) == true);

    CHECK(checker.isStale(snapshot, changed) == true);
    CHECK(changed == "hero.spr");
  }
}

// NOLINTEND
