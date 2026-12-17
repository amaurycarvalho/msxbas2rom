#ifndef COMPILATION_STATISTICS_H_INCLUDED
#define COMPILATION_STATISTICS_H_INCLUDED

struct CompilationStatistics {
  int codeSize;
  int ramSize;
  double ramUsagePercent;
  int romSize;
  int romCodeSize;
  int romResourcesSize;
  double codeShare;
  double resourcesShare;
  double kernelShare;
  int resourceCount;
  int resourcesPackedSize;
  int resourcesUnpackedSize;
  double packedRate;
  bool hasFont;
  bool hasAkm;
  bool hasTinySprite;
  bool megaROM;
  bool pt3;
  bool fileSupport;
  int resourceMapSegment;
  int resourceMapAddress;

  CompilationStatistics()
      : codeSize(0),
        ramSize(0),
        ramUsagePercent(0),
        romSize(0),
        romCodeSize(0),
        romResourcesSize(0),
        codeShare(0),
        resourcesShare(0),
        kernelShare(0),
        resourceCount(0),
        resourcesPackedSize(0),
        resourcesUnpackedSize(0),
        packedRate(0),
        hasFont(false),
        hasAkm(false),
        hasTinySprite(false),
        megaROM(false),
        pt3(false),
        fileSupport(false),
        resourceMapSegment(0),
        resourceMapAddress(0) {}
};

#endif  // COMPILATION_STATISTICS_H_INCLUDED
