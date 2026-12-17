#ifndef TINY_SPRITE_SERVICE_H_INCLUDED
#define TINY_SPRITE_SERVICE_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "tiny_sprite_document.h"
#include "tiny_sprite_expansion.h"
#include "workspace_error.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

enum class TinySpriteEditKind { SetType, SetSlot, InsertSlot, DeleteSlot };

struct TinySpriteEditOperation {
  TinySpriteEditKind kind;
  TinySpriteType type;
  bool hasType;
  int index;
  bool hasIndex;
  TinySpriteSlot slot;
  bool hasSlot;

  TinySpriteEditOperation()
      : kind(TinySpriteEditKind::SetType),
        type(TinySpriteType::Msx1),
        hasType(false),
        index(0),
        hasIndex(false),
        hasSlot(false) {}
};

struct TinySpriteSlotReadResult {
  int index;
  std::vector<std::string> rows;
  std::vector<std::string> colors;
  int hardwarePatterns;

  TinySpriteSlotReadResult() : index(0), hardwarePatterns(0) {}
};

struct TinySpriteReadResult {
  std::string path;
  std::string revision;
  TinySpriteType type;
  int slotCount;
  int hardwarePatterns;
  int emittedHardwarePatterns;
  int patternLimit;
  std::vector<TinySpriteSlotReadResult> slots;
  std::vector<std::string> warnings;

  TinySpriteReadResult()
      : type(TinySpriteType::Msx1),
        slotCount(0),
        hardwarePatterns(0),
        emittedHardwarePatterns(0),
        patternLimit(64) {}
};

struct TinySpriteMutationResult {
  std::string path;
  std::string revision;
  TinySpriteType type;
  int slotCount;
  int hardwarePatterns;
  int emittedHardwarePatterns;
  int patternLimit;

  TinySpriteMutationResult()
      : type(TinySpriteType::Msx1),
        slotCount(0),
        hardwarePatterns(0),
        emittedHardwarePatterns(0),
        patternLimit(64) {}
};

class TinySpriteService {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;

  bool resolveSprPath(const std::string& path, std::string& canonical,
                      std::string& relative, WorkspaceError& error) const;
  bool loadExisting(const std::string& path, std::string& canonical,
                    std::string& relative, std::string& content,
                    std::string& revision, TinySpriteDocument& document,
                    std::vector<std::string>& warnings,
                    WorkspaceError& error) const;
  bool checkRevision(const std::string& expectedRevision,
                     const std::string& currentRevision,
                     WorkspaceError& error) const;
  bool validateForMutation(const TinySpriteDocument& input,
                           TinySpriteDocument& normalized,
                           TinySpriteExpansionResult& expansion,
                           WorkspaceError& error) const;
  bool writeMutation(const std::string& canonical,
                     const std::string& relative,
                     const TinySpriteDocument& document,
                     const TinySpriteExpansionResult& expansion,
                     TinySpriteMutationResult& result,
                     WorkspaceError& error) const;

 public:
  TinySpriteService(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                    std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool read(const std::string& path, bool hasSlot, int slot,
            TinySpriteReadResult& result, WorkspaceError& error) const;
  bool write(const std::string& path, const TinySpriteDocument& document,
             const std::string& expectedRevision,
             TinySpriteMutationResult& result, WorkspaceError& error);
  bool edit(const std::string& path, const TinySpriteEditOperation& operation,
            const std::string& expectedRevision,
            TinySpriteMutationResult& result, WorkspaceError& error);
};

#endif  // TINY_SPRITE_SERVICE_H_INCLUDED
