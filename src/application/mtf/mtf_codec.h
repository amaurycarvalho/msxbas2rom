#ifndef MTF_CODEC_H_INCLUDED
#define MTF_CODEC_H_INCLUDED

#include <string>
#include <vector>

#include "mtf_document.h"
#include "workspace_error.h"

bool validateMtfColor(const MtfColor& color, WorkspaceError& error);
bool validateMtfPalette(const MtfPalette& palette, WorkspaceError& error);
bool validateMtfTileset(const MtfTileset& tileset, WorkspaceError& error);
bool validateMtfSupertiles(const MtfSupertiles& supertiles,
                           WorkspaceError& error);
bool validateMtfSupertileReference(const MtfSupertilesReference& sibling,
                                   WorkspaceError& error);
bool validateMtfMap(const MtfMap& map,
                    const MtfSupertilesReference& sibling,
                    WorkspaceError& error);
bool validateMtfMapCompilerLimits(int mapWidth, int mapHeight,
                                  const MtfSupertilesReference& sibling,
                                  WorkspaceError& error);

bool encodeMtfPalette(const MtfPalette& palette,
                      std::vector<unsigned char>& bytes,
                      WorkspaceError& error);
bool decodeMtfPalette(const std::vector<unsigned char>& bytes,
                      MtfPalette& palette, WorkspaceError& error);

bool encodeMtfTileset(const MtfTileset& tileset,
                      std::vector<unsigned char>& bytes,
                      WorkspaceError& error);
bool decodeMtfTileset(const std::vector<unsigned char>& bytes,
                      MtfTileset& tileset, WorkspaceError& error);

bool encodeMtfSupertiles(const MtfSupertiles& supertiles,
                         std::vector<unsigned char>& bytes,
                         WorkspaceError& error);
bool decodeMtfSupertiles(const std::vector<unsigned char>& bytes,
                         MtfSupertiles& supertiles, int& indexByteSize,
                         WorkspaceError& error);

MtfSupertilesReference mtfSupertilesReference(const MtfSupertiles& supertiles,
                                              int indexByteSize);
bool encodeMtfMap(const MtfMap& map,
                  const MtfSupertilesReference& sibling,
                  std::vector<unsigned char>& bytes,
                  WorkspaceError& error);
bool decodeMtfMap(const std::vector<unsigned char>& bytes,
                  const MtfSupertilesReference& sibling, MtfMap& map,
                  WorkspaceError& error);

#endif  // MTF_CODEC_H_INCLUDED
