# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html)
with a MAJOR.MINOR.PATCH scheme.

## [1.8.1](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.8.0...v1.8.1) (2026-12-18)


### Fixed

* **mcp:** legacy version negotiation and program-start capture sync ([#42](https://github.com/amaurycarvalho/msxbas2rom/issues/42)) ([b7259e0](https://github.com/amaurycarvalho/msxbas2rom/commit/b7259e01273359d8cffa407c986041587bf8a31c))

## [1.8.0](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.7.3...v1.8.0) (2026-12-17)


### Added

* **mcp:** support legacy initialize handshake ([#40](https://github.com/amaurycarvalho/msxbas2rom/issues/40)) ([13568b6](https://github.com/amaurycarvalho/msxbas2rom/commit/13568b65562eb0c6dccab8364f1f5dfb5254fe74))

## [1.7.3](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.7.2...v1.7.3) (2026-12-17)


### Fixed

* **mcp:** resolve reported MCP server issues and add openMSX setup guidance ([#38](https://github.com/amaurycarvalho/msxbas2rom/issues/38)) ([563affe](https://github.com/amaurycarvalho/msxbas2rom/commit/563affe6fc4d0ba447c0b1df98f470db8116c9d1))

## [1.7.2](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.7.1...v1.7.2) (2026-12-17)


### Fixed

* harden release CI and Linux static builds ([#36](https://github.com/amaurycarvalho/msxbas2rom/issues/36)) ([9822599](https://github.com/amaurycarvalho/msxbas2rom/commit/98225998bd6dd54e7063590714ba4d3deaf47732))

## [1.7.1](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.7.0...v1.7.1) (2026-12-17)


### Fixed

* **fs:** include sys/stat.h on Windows for MinGW ([#34](https://github.com/amaurycarvalho/msxbas2rom/issues/34)) ([458541b](https://github.com/amaurycarvalho/msxbas2rom/commit/458541b36754671de13dc6241bbb64307c133751))

## [1.7.0](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.6.1...v1.7.0) (2026-12-17)


### Added

* **mcp:** add embedded MCP server and authoring tools ([#32](https://github.com/amaurycarvalho/msxbas2rom/issues/32)) ([0c36afa](https://github.com/amaurycarvalho/msxbas2rom/commit/0c36afa02841ff45c8e3eebb3837e05fee73394e))

## [1.6.1](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.6.0...v1.6.1) (2026-12-15)


### Fixed

* **ci:** deduplicate checks and fix release upload ([#26](https://github.com/amaurycarvalho/msxbas2rom/issues/26)) ([7d7e474](https://github.com/amaurycarvalho/msxbas2rom/commit/7d7e474f8df0b1718974c89c9bf3bb2ad154acad))

## [1.6.0](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.5.0...v1.6.0) (2026-12-15)


### Added

* **ci:** adopt release-please CI/CD automation ([#22](https://github.com/amaurycarvalho/msxbas2rom/issues/22)) ([6c96855](https://github.com/amaurycarvalho/msxbas2rom/commit/6c968555d5fb2fa07d5633ce142617c853314fbc))


### Fixed

* **ci:** accept release-please changelog headings ([#24](https://github.com/amaurycarvalho/msxbas2rom/issues/24)) ([4d8a90b](https://github.com/amaurycarvalho/msxbas2rom/commit/4d8a90b968b30a49206a6652d221464d30a34d3e))

## [1.5.0](https://github.com/amaurycarvalho/msxbas2rom/compare/v1.4.3...v1.5.0) (2026-12-15)


### Added

* **ci:** adopt release-please CI/CD automation ([#22](https://github.com/amaurycarvalho/msxbas2rom/issues/22)) ([6c96855](https://github.com/amaurycarvalho/msxbas2rom/commit/6c968555d5fb2fa07d5633ce142617c853314fbc))

## [1.4.3.0] - 2026-10-29

### [2026-10-29-fix-konami-megarom-boot-mapping](openspec/changes/archive/2026-10-29-fix-konami-megarom-boot-mapping) Fix Konami4/KonamiSCC MegaROM boot mapping on MSX turbo R

#### Added
- Add a mapper-neutral `DISP_MEGAROM_PATCH_BUGFIX_AB_CHECK` alias for the shared guard patch point.
- Add `MISC/megaboot.bas`, a machine-independent boot probe run on MSX1, MSX2, MSX2+, and turbo R.
- Add `MISC/turbo_konami.bas`, a turbo R-focused Konami/KonamiSCC probe that switches turbo off and on.
- Add builder unit tests for both Konami modes and non-regression checks for ASCII8/ASCII16.

#### Changed
- Make the Konami4/KonamiSCC boot bank mapping unconditional by NOPing the 14-byte `AB` guard at `megarom_ascii8_bug_fix`.
- Keep ASCII8 and ASCII16 behavior unchanged; only Konami4/KonamiSCC get the unconditional mapping.
- Extend the regression runner with per-program `compile_modes` and `machines` matrices.

#### Fixed
- Correct the regression runner's true MSX2 default to `Panasonic_FS-A1` while keeping `Panasonic_FS-A1WX` for MSX2+.

### [2026-10-29-harden-turbo-r-r800-priority](openspec/changes/archive/2026-10-29-harden-turbo-r-r800-priority) Clamp CMD TURBO on turbo R to supported Z80 and R800 ROM modes

#### Added
- Promote the `CMD TURBO 2` diagnostic into the permanent `MISC/turbo_mode_clamp` regression program with `requires: turboR`, `volatile: true`, and stable text expectations.

#### Changed
- Clamp `CMD TURBO` on turbo R to Z80 mode (0) and R800 ROM mode (1) before calling `CHGCPU`, so values outside 0/1 never enter R800 DRAM mode.
- Keep the RAM canary and mapper state intact and document R800 DRAM mode as unsupported.

### [2026-10-29-spike-turbo-r-r800-fragility](openspec/changes/archive/2026-10-29-spike-turbo-r-r800-fragility) Spike the R800/turbo R failure candidates and record the reproducible breakage matrix

#### Added
- Add a temporary diagnostic harness under `tests/integration/MISC/` covering VDP resource copy, VDP graphics/scroll, ARKOS/direct PSG, mouse PSG read, integer math, and `CMD TURBO 2`.
- Produce a breakage matrix/report under the change directory with per-path evidence and suspected mechanisms.

#### Changed
- Run the diagnostics on openMSX `Panasonic_FS-A1GT` and on real hardware when available, capturing RAM/VRAM artifacts, screenshots, logs, and audio observations.
- Rewrite the compatibility work into `harden-turbo-r-r800-priority` and `harden-turbo-r-r800-optional`.

[1.4.3.0]: https://github.com/amaurycarvalho/msxbas2rom/releases/tag/v1.4.3.0

See [CHANGELOG Archive](CHANGELOG-ARCHIVE.md) for older releases.
