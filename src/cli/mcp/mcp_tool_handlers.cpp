#include "mcp_tool_handlers.h"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "base64.h"
#include "compilation_options_mapper.h"
#include "compilation_request.h"
#include "compilation_result.h"
#include "compilation_snapshot.h"
#include "compilation_snapshot_store.h"
#include "compilation_use_case.h"
#include "compiler_reference_catalog.h"
#include "cursor_codec.h"
#include "debug_capture_store.h"
#include "debug_capture_types.h"
#include "json.hpp"
#include "mcp_tool_registry.h"
#include "msx_debug_capture_service.h"
#include "msx_memory_reader.h"
#include "mtf_service.h"
#include "recording_resource_content_source.h"
#include "recording_source_resolver.h"
#include "snapshot_staleness_checker.h"
#include "source_search_service.h"
#include "tiny_sprite_service.h"
#include "workspace_service.h"

namespace {

using nlohmann::json;

bool parseNonNegativeInteger(const std::string& value, std::size_t& number) {
  if (value.empty()) return false;
  char* end = nullptr;
  long parsed = std::strtol(value.c_str(), &end, 10);
  if (!end || *end != '\0' || parsed < 0) return false;
  number = static_cast<std::size_t>(parsed);
  return true;
}

json stringSchema(int minLength, const std::string& description = "") {
  json schema = json::object();
  schema["type"] = "string";
  if (minLength > 0) schema["minLength"] = minLength;
  if (!description.empty()) schema["description"] = description;
  return schema;
}

json revisionSchema() {
  return stringSchema(
      1,
      "Content revision from the matching read tool. Replacing an existing "
      "file requires the current revision; a mismatch returns "
      "revision_mismatch.");
}

json booleanSchema() {
  json schema = json::object();
  schema["type"] = "boolean";
  return schema;
}

json integerSchema(int minimum, int maximum, bool hasMinimum, bool hasMaximum) {
  json schema = json::object();
  schema["type"] = "integer";
  if (hasMinimum) schema["minimum"] = minimum;
  if (hasMaximum) schema["maximum"] = maximum;
  return schema;
}

json enumSchema(const std::vector<std::string>& values) {
  json schema = json::object();
  schema["type"] = "string";
  json list = json::array();
  for (std::size_t i = 0; i < values.size(); i++) list.push_back(values[i]);
  schema["enum"] = list;
  return schema;
}

json arraySchema(const json& itemSchema) {
  json schema = json::object();
  schema["type"] = "array";
  schema["items"] = itemSchema;
  return schema;
}

json tinySpriteRowsSchema() {
  json item = stringSchema(1);
  item["maxLength"] = 16;
  json schema = arraySchema(item);
  schema["minItems"] = 16;
  schema["maxItems"] = 16;
  return schema;
}

json tinySpriteSlotToJson(const TinySpriteSlotReadResult& slot) {
  json item = json::object();
  item["index"] = slot.index;
  json rows = json::array();
  for (std::size_t i = 0; i < slot.rows.size(); i++) {
    rows.push_back(slot.rows[i]);
  }
  item["rows"] = rows;
  json colors = json::array();
  for (std::size_t i = 0; i < slot.colors.size(); i++) {
    colors.push_back(slot.colors[i]);
  }
  item["colors"] = colors;
  item["hardwarePatterns"] = slot.hardwarePatterns;
  return item;
}

json warningsToJson(const std::vector<std::string>& warnings) {
  json list = json::array();
  for (std::size_t i = 0; i < warnings.size(); i++) {
    list.push_back(warnings[i]);
  }
  return list;
}

json toolInputSchema(const json& properties,
                     const std::vector<std::string>& required) {
  json schema = json::object();
  schema["$schema"] = "https://json-schema.org/draft/2020-12/schema";
  schema["type"] = "object";
  schema["properties"] = properties;
  json requiredList = json::array();
  for (std::size_t i = 0; i < required.size(); i++) {
    requiredList.push_back(required[i]);
  }
  schema["required"] = requiredList;
  schema["additionalProperties"] = false;
  return schema;
}

json objectSchema(const json& properties,
                  const std::vector<std::string>& required) {
  json schema = json::object();
  schema["type"] = "object";
  schema["properties"] = properties;
  json requiredList = json::array();
  for (std::size_t i = 0; i < required.size(); i++) {
    requiredList.push_back(required[i]);
  }
  schema["required"] = requiredList;
  schema["additionalProperties"] = false;
  return schema;
}

json tinySpriteSlotSchema() {
  json props = json::object();
  props["rows"] = tinySpriteRowsSchema();
  return objectSchema(props, {"rows"});
}

json numberSchema(double minimum, bool hasMinimum) {
  json schema = json::object();
  schema["type"] = "number";
  if (hasMinimum) schema["minimum"] = minimum;
  return schema;
}

bool isValidationErrorCode(const std::string& code) {
  return code == "invalid_arguments" || code == "unsupported_input_key" ||
         code.compare(0, 8, "invalid_") == 0;
}

json registersToJson(const std::vector<DebugRegisterValue>& registers) {
  json result = json::object();
  for (std::size_t i = 0; i < registers.size(); i++) {
    result[registers[i].name] = registers[i].value;
  }
  return result;
}

json artifactsToJson(
    const std::map<std::string, DebugCaptureArtifact>& artifacts) {
  json result = json::object();
  for (std::map<std::string, DebugCaptureArtifact>::const_iterator it =
           artifacts.begin();
       it != artifacts.end(); ++it) {
    json item = json::object();
    item["kind"] = it->second.kind;
    item["path"] = it->second.relativePath;
    item["size"] = it->second.size;
    item["revision"] = it->second.revision;
    result[it->first] = item;
  }
  return result;
}

json referenceStringsToJson(const std::vector<std::string>& values) {
  json list = json::array();
  for (std::size_t i = 0; i < values.size(); i++) {
    list.push_back(values[i]);
  }
  return list;
}

json referenceEntryToJson(const CompilerReferenceEntry& entry) {
  json item = json::object();
  item["name"] = entry.name;
  item["kind"] = entry.kind;
  item["category"] = entry.category;
  item["purpose"] = entry.purpose;
  item["syntax"] = entry.syntax;
  item["parameters"] = referenceStringsToJson(entry.parameters);
  item["aliases"] = referenceStringsToJson(entry.aliases);
  item["notes"] = referenceStringsToJson(entry.notes);
  item["support"] = entry.support;
  return item;
}

json recoverableContent(const std::string& code, const std::string& detail,
                        const std::string& hint) {
  json structured = json::object();
  structured["ok"] = false;
  structured["motivo"] = code;
  structured["detalhe"] = detail;
  structured["dica"] = hint;
  return structured;
}

McpToolOutcome recoverableOutcome(const std::string& code,
                                  const std::string& detail,
                                  const std::string& hint) {
  McpToolOutcome outcome;
  outcome.isError = false;
  outcome.message = code;
  outcome.structuredContent = recoverableContent(code, detail, hint);
  return outcome;
}

McpToolOutcome validationOutcome(const std::string& code,
                                 const std::string& detail,
                                 const std::string& hint) {
  McpToolOutcome outcome;
  outcome.isError = false;
  outcome.message = "Validation error";
  outcome.structuredContent = recoverableContent(code, detail, hint);
  return outcome;
}

McpToolOutcome internalOutcome(const std::string& detail) {
  McpToolOutcome outcome;
  outcome.isError = true;
  outcome.message = "Internal tool error";
  outcome.structuredContent = recoverableContent(
      "internal_error", detail,
      "Retry the request; if it persists, check server diagnostics on stderr.");
  return outcome;
}

json diagnosticsToJson(
    const std::vector<CompilationDiagnosticEntry>& entries) {
  json list = json::array();
  for (std::size_t i = 0; i < entries.size(); i++) {
    json item = json::object();
    item["severity"] = entries[i].severity;
    item["message"] = entries[i].message;
    item["file"] = entries[i].file;
    item["line"] = entries[i].line;
    item["column"] = entries[i].column;
    item["code"] = entries[i].code;
    list.push_back(item);
  }
  return list;
}

json symbolsToJson(const std::vector<CompilationSymbol>& symbols,
                   std::size_t begin, std::size_t end) {
  json list = json::array();
  for (std::size_t i = begin; i < end && i < symbols.size(); i++) {
    const CompilationSymbol& symbol = symbols[i];
    json item = json::object();
    item["name"] = symbol.name;
    item["kind"] = symbol.kind;
    item["address"] = symbol.address;
    item["segment"] = symbol.segment;
    item["size"] = symbol.size;
    item["isCode"] = symbol.isCode;
    item["sourceLine"] = symbol.sourceLine;
    if (!symbol.type.empty()) item["type"] = symbol.type;
    list.push_back(item);
  }
  return list;
}

json statisticsToJson(const CompilationStatistics& stats) {
  json item = json::object();
  item["codeSize"] = stats.codeSize;
  item["ramSize"] = stats.ramSize;
  item["ramUsagePercent"] = stats.ramUsagePercent;
  item["romSize"] = stats.romSize;
  item["romCodeSize"] = stats.romCodeSize;
  item["romResourcesSize"] = stats.romResourcesSize;
  item["codeShare"] = stats.codeShare;
  item["resourcesShare"] = stats.resourcesShare;
  item["kernelShare"] = stats.kernelShare;
  item["resourceCount"] = stats.resourceCount;
  item["resourcesPackedSize"] = stats.resourcesPackedSize;
  item["resourcesUnpackedSize"] = stats.resourcesUnpackedSize;
  item["packedRate"] = stats.packedRate;
  item["hasFont"] = stats.hasFont;
  item["hasAkm"] = stats.hasAkm;
  item["hasTinySprite"] = stats.hasTinySprite;
  item["megaROM"] = stats.megaROM;
  item["pt3"] = stats.pt3;
  item["fileSupport"] = stats.fileSupport;
  item["resourceMapSegment"] = stats.resourceMapSegment;
  item["resourceMapAddress"] = stats.resourceMapAddress;
  return item;
}

json resourcesToJson(const std::vector<CompilationResourceEntry>& resources) {
  json list = json::array();
  for (std::size_t i = 0; i < resources.size(); i++) {
    json item = json::object();
    item["index"] = resources[i].index;
    item["path"] = resources[i].path;
    item["packed"] = resources[i].packed;
    item["packedSize"] = resources[i].packedSize;
    item["unpackedSize"] = resources[i].unpackedSize;
    list.push_back(item);
  }
  return list;
}

json searchMatchesToJson(const std::vector<SourceSearchMatch>& matches) {
  json list = json::array();
  for (std::size_t i = 0; i < matches.size(); i++) {
    json item = json::object();
    item["path"] = matches[i].path;
    item["line"] = matches[i].line;
    item["column"] = matches[i].column;
    item["length"] = matches[i].length;
    item["text"] = matches[i].text;
    item["match"] = matches[i].match;
    list.push_back(item);
  }
  return list;
}

json mtfColorSchema() {
  json props = json::object();
  props["r"] = integerSchema(0, 7, true, true);
  props["g"] = integerSchema(0, 7, true, true);
  props["b"] = integerSchema(0, 7, true, true);
  return objectSchema(props, {"r", "g", "b"});
}

json mtfTileRowSchema() {
  json props = json::object();
  json bits = stringSchema(1);
  bits["minLength"] = 8;
  bits["maxLength"] = 8;
  props["bits"] = bits;
  props["fg"] = integerSchema(0, 15, true, true);
  props["bg"] = integerSchema(0, 15, true, true);
  return objectSchema(props, {"bits", "fg", "bg"});
}

json mtfTileSchema() {
  json props = json::object();
  json rows = arraySchema(mtfTileRowSchema());
  rows["minItems"] = 8;
  rows["maxItems"] = 8;
  props["rows"] = rows;
  return objectSchema(props, {"rows"});
}

json mtfGridSchema() {
  return arraySchema(arraySchema(integerSchema(0, 255, true, true)));
}

json mtfColorToJson(const MtfColor& color) {
  json item = json::object();
  item["r"] = color.r;
  item["g"] = color.g;
  item["b"] = color.b;
  return item;
}

json mtfTileRowsToJson(const MtfTile& tile) {
  json rows = json::array();
  for (std::size_t i = 0; i < tile.rows.size(); i++) {
    json row = json::object();
    row["bits"] = tile.rows[i].bits;
    row["fg"] = tile.rows[i].fg;
    row["bg"] = tile.rows[i].bg;
    rows.push_back(row);
  }
  return rows;
}

json mtfTileToJson(const MtfTilesetTileResult& tile) {
  json item = json::object();
  item["index"] = tile.index;
  item["rows"] = mtfTileRowsToJson(tile.tile);
  return item;
}

json mtfGridRowsToJson(const std::vector<std::vector<int> >& rows) {
  json list = json::array();
  for (std::size_t i = 0; i < rows.size(); i++) {
    json row = json::array();
    for (std::size_t j = 0; j < rows[i].size(); j++) {
      row.push_back(rows[i][j]);
    }
    list.push_back(row);
  }
  return list;
}

json mtfRelatedFilesToJson(const std::vector<MtfRelatedFile>& files) {
  json list = json::array();
  for (std::size_t i = 0; i < files.size(); i++) {
    json item = json::object();
    item["path"] = files[i].path;
    item["role"] = files[i].role;
    item["revision"] = files[i].revision;
    list.push_back(item);
  }
  return list;
}

bool parseMtfColor(const json& value, MtfColor& color) {
  if (!value.is_object() || !value.contains("r") || !value.contains("g") ||
      !value.contains("b")) {
    return false;
  }
  color = MtfColor(value.value("r", 0), value.value("g", 0),
                   value.value("b", 0));
  return true;
}

bool parseMtfTile(const json& value, MtfTile& tile, std::string& detail) {
  if (!value.is_object() || !value.contains("rows") ||
      !value["rows"].is_array() || value["rows"].size() != 8) {
    detail = "tile must contain exactly 8 rows";
    return false;
  }
  tile = MtfTile();
  for (std::size_t i = 0; i < value["rows"].size(); i++) {
    const json& item = value["rows"][i];
    if (!item.is_object() || !item.contains("bits") ||
        !item["bits"].is_string() || !item.contains("fg") ||
        !item.contains("bg")) {
      detail = "each tile row requires bits, fg, and bg";
      return false;
    }
    MtfTileRow row;
    row.bits = item["bits"].get<std::string>();
    row.fg = item.value("fg", 0);
    row.bg = item.value("bg", 0);
    tile.rows.push_back(row);
  }
  return true;
}

bool parseMtfSuperGrid(const json& value, MtfSupertile& supertile,
                       std::string& detail) {
  if (!value.is_array() || value.empty()) {
    detail = "supertile grid must be a non-empty array of rows";
    return false;
  }
  supertile = MtfSupertile();
  std::size_t rowWidth = 0;
  for (std::size_t i = 0; i < value.size(); i++) {
    if (!value[i].is_array() || value[i].empty()) {
      detail = "supertile grid rows must be non-empty arrays";
      return false;
    }
    if (i == 0) {
      rowWidth = value[i].size();
    } else if (value[i].size() != rowWidth) {
      detail = "supertile grid rows must have equal length";
      return false;
    }
    for (std::size_t j = 0; j < value[i].size(); j++) {
      supertile.tiles.push_back(value[i][j].get<int>());
    }
  }
  supertile.rowCount = static_cast<int>(value.size());
  supertile.columnCount = static_cast<int>(rowWidth);
  return true;
}

bool parseMtfPaletteColors(const json& value, MtfPalette& palette,
                           std::string& detail) {
  if (!value.is_array()) {
    detail = "colors must be an array of 16 RGB entries";
    return false;
  }
  palette = MtfPalette();
  for (std::size_t i = 0; i < value.size(); i++) {
    MtfColor color;
    if (!parseMtfColor(value[i], color)) {
      detail = "each palette color requires r, g, and b";
      return false;
    }
    palette.colors.push_back(color);
  }
  return true;
}

bool parseMtfTilesetTiles(const json& value, std::vector<MtfTile>& tiles,
                          std::string& detail) {
  if (!value.is_array()) {
    detail = "tiles must be an array";
    return false;
  }
  tiles.clear();
  for (std::size_t i = 0; i < value.size(); i++) {
    MtfTile tile;
    if (!parseMtfTile(value[i], tile, detail)) return false;
    tiles.push_back(tile);
  }
  return true;
}

bool parseMtfMapRows(const json& value, int width, int height,
                     std::vector<int>& cells, std::string& detail) {
  if (!value.is_array() || static_cast<int>(value.size()) != height) {
    detail = "rows must contain exactly height row arrays";
    return false;
  }
  cells.clear();
  for (std::size_t i = 0; i < value.size(); i++) {
    if (!value[i].is_array() || static_cast<int>(value[i].size()) != width) {
      detail = "each map row must contain exactly width integers";
      return false;
    }
    for (std::size_t j = 0; j < value[i].size(); j++) {
      cells.push_back(value[i][j].get<int>());
    }
  }
  return true;
}

}  // namespace

McpToolHandlers::McpToolHandlers(const McpToolDependencies& dependencies)
    : deps(dependencies) {}

void McpToolHandlers::registerTools(McpToolRegistry& registry) {
  const int defaultPageSize = 100;
  (void)defaultPageSize;

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["compileMode"] =
        enumSchema({"plain", "ascii8", "ascii16", "ascii16x", "konami4",
                    "konamiSCC"});
    props["auto"] = booleanSchema();
    props["inputPath"] = stringSchema(1);
    props["outputPath"] = stringSchema(
        1,
        "Existing workspace directory where the ROM and symbol "
        "artifacts are written. Defaults to the source file directory.");
    props["pinGameGraphics"] = booleanSchema();
    props["forceOverflowModules"] =
        arraySchema(stringSchema(1));
    props["symbols"] =
        enumSchema({"none", "noi", "omds", "symbol", "cdb", "elf"});
    props["lineNumbers"] = booleanSchema();
    props["debug"] = booleanSchema();
    props["quiet"] = booleanSchema();

    McpToolDefinition tool;
    tool.name = "compile_program";
    tool.title = "Compile MSX-BASIC program";
    tool.description =
        "Compile a workspace MSX-BASIC source file. Returns a compilationId, "
        "artifact metadata, statistics, and diagnostics. outputPath must be an "
        "existing workspace directory; deprecated CLI options are rejected.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>& cancellation)
        -> McpToolOutcome {
      if (!deps.optionsMapper || !deps.sourceResolver || !deps.kernelImage ||
          !deps.resourceContentSource || !deps.symbolOutputSink ||
          !deps.romWriter || !deps.snapshotStore) {
        return internalOutcome("Compilation dependencies are not configured");
      }

      CompilationOptionsInput input;
      input.path = args.value("path", std::string());
      if (args.contains("compileMode")) {
        input.hasCompileMode = true;
        input.compileMode = args.value("compileMode", std::string());
      }
      input.autoMode = args.value("auto", false);
      if (args.contains("inputPath")) {
        input.hasInputPath = true;
        input.inputPath = args.value("inputPath", std::string());
      }
      if (args.contains("outputPath")) {
        input.hasOutputPath = true;
        input.outputPath = args.value("outputPath", std::string());
      }
      input.pinGameGraphics = args.value("pinGameGraphics", false);
      if (args.contains("forceOverflowModules") &&
          args["forceOverflowModules"].is_array()) {
        for (std::size_t i = 0; i < args["forceOverflowModules"].size(); i++) {
          input.forceOverflowModules.push_back(
              args["forceOverflowModules"][i].get<std::string>());
        }
      }
      if (args.contains("symbols")) {
        input.hasSymbols = true;
        input.symbols = args.value("symbols", std::string());
      }
      input.lineNumbers = args.value("lineNumbers", false);
      input.debug = args.value("debug", false);
      input.quiet = args.value("quiet", false);

      CompilationOptionsMappingResult mapped;
      if (!deps.optionsMapper->map(input, mapped)) {
        if (mapped.error.code == "invalid_arguments") {
          return validationOutcome(mapped.error.code, mapped.error.message,
                                   mapped.error.hint);
        }
        return recoverableOutcome(mapped.error.code, mapped.error.message,
                                  mapped.error.hint);
      }

      std::shared_ptr<CompilationDependencyRecorder> recorder =
          std::make_shared<CompilationDependencyRecorder>();
      std::shared_ptr<SourceResolver> recordingSource =
          std::make_shared<RecordingSourceResolver>(deps.sourceResolver,
                                                    recorder);

      std::function<std::string(const std::string&, const std::string&)>
          keyResolver = [this](const std::string& referencingFile,
                               const std::string& filename) -> std::string {
        if (!deps.workspaceResolver) return filename;
        std::string resolved;
        WorkspaceError error;
        if (deps.workspaceResolver->resolvePath(filename, referencingFile,
                                                resolved, error)) {
          return resolved;
        }
        return filename;
      };
      std::shared_ptr<ResourceContentSource> recordingResource =
          std::make_shared<RecordingResourceContentSource>(
              deps.resourceContentSource, recorder, keyResolver);

      CompilationRequest request(mapped.options, recordingSource,
                                 deps.kernelImage, recordingResource,
                                 deps.symbolOutputSink, deps.romWriter,
                                 deps.moduleLibrary);
      request.cancellationToken = cancellation;
      request.dependencyRecorder = recorder;

      CompilationUseCase useCase;
      CompilationResult result = useCase.execute(request);

      CompilationSnapshot snapshot;
      snapshot.result = result;
      snapshot.primaryInput = mapped.inputCanonical;
      std::string compilationId = deps.snapshotStore->put(snapshot);

      json diagnostics = diagnosticsToJson(result.diagnosticEntries);
      json structured = json::object();
      structured["compilationId"] = compilationId;
      structured["exitCode"] = result.exitCode;
      structured["retriedWithAscii8"] = result.retriedWithAscii8;
      structured["diagnostics"] = diagnostics;
      if (result.hasStatistics) {
        structured["statistics"] = statisticsToJson(result.statistics);
      }

      if (result.cancelled) {
        structured = recoverableContent(
            "compilation_cancelled",
            result.failureMessage.empty() ? "Compilation was cancelled"
                                          : result.failureMessage,
            "Retry compile_program when ready.");
        structured["compilationId"] = compilationId;
        McpToolOutcome outcome;
        outcome.isError = false;
        outcome.message = "Compilation cancelled";
        outcome.structuredContent = structured;
        return outcome;
      }

      if (!result.success) {
        std::string detail = result.failureMessage;
        if (detail.empty() && !result.diagnosticEntries.empty()) {
          detail = result.diagnosticEntries.back().message;
        }
        if (detail.empty()) detail = "Compilation failed";
        structured = recoverableContent(
            "compilation_failed", detail,
            "Fix the compilation diagnostics and run compile_program again.");
        structured["compilationId"] = compilationId;
        structured["success"] = false;
        structured["exitCode"] = result.exitCode;
        structured["retriedWithAscii8"] = result.retriedWithAscii8;
        structured["diagnostics"] = diagnostics;
        if (result.hasStatistics) {
          structured["statistics"] = statisticsToJson(result.statistics);
        }
        McpToolOutcome outcome;
        outcome.isError = false;
        outcome.message = "Compilation failed";
        outcome.structuredContent = structured;
        return outcome;
      }

      structured["ok"] = true;
      structured["success"] = true;
      if (result.hasArtifactMetadata) {
        json artifact = json::object();
        std::string outputPath = result.artifactMetadata.filename;
        std::string relativeOutput = deps.workspaceResolver
                                         ? deps.workspaceResolver->relativePath(
                                               outputPath)
                                         : "";
        artifact["outputFilename"] =
            relativeOutput.empty() ? outputPath : relativeOutput;
        artifact["size"] = result.artifactMetadata.size;
        artifact["pages"] = result.artifactMetadata.pageCount;
        artifact["megaROM"] = result.artifactMetadata.megaROM;
        artifact["checksum"] = result.artifactMetadata.checksum;
        if (result.artifactMetadata.entryAddress >= 0) {
          artifact["entryAddress"] = result.artifactMetadata.entryAddress;
        }
        std::string relativeSymbols = deps.workspaceResolver
                                          ? deps.workspaceResolver->relativePath(
                                                result.symbolsFilename)
                                          : "";
        artifact["symbolsFilename"] =
            result.symbolsFilename.empty()
                ? ""
                : (relativeSymbols.empty() ? result.symbolsFilename
                                           : relativeSymbols);
        structured["artifact"] = artifact;
      }

      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Compilation finished with success";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["compilationId"] = stringSchema(1);
    props["kind"] =
        enumSchema({"kernel", "code", "literal", "data", "variable"});
    props["nameContains"] = stringSchema(0);
    props["cursor"] = stringSchema(1);
    props["pageSize"] =
        integerSchema(1, 500, true, true);

    McpToolDefinition tool;
    tool.name = "get_symbols";
    tool.title = "Get compilation symbols";
    tool.description =
        "Read symbols from a compilationId snapshot, with optional kind/name "
        "filters and cursor pagination. Reports compilation_stale if a "
        "dependency changed.";
    tool.inputSchema = toolInputSchema(props, {"compilationId"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.snapshotStore || !deps.stalenessChecker) {
        return internalOutcome("Snapshot services are not configured");
      }
      std::string compilationId = args.value("compilationId", std::string());
      std::shared_ptr<CompilationSnapshot> snapshot;
      std::string code, message, hint;
      if (!deps.snapshotStore->get(compilationId, snapshot, code, message,
                                   hint)) {
        return recoverableOutcome(code, message, hint);
      }
      std::string changedPath;
      if (deps.stalenessChecker->isStale(*snapshot, changedPath)) {
        return recoverableOutcome(
            "compilation_stale",
            "Compilation snapshot is stale because a dependency changed: " +
                changedPath,
            "Recompile the program before inspecting it.");
      }
      if (!snapshot->result.success) {
        return recoverableOutcome(
            "compilation_failed",
            "Compilation did not succeed; symbols are unavailable",
            "Fix the compilation diagnostics and compile again.");
      }

      std::string kind = args.value("kind", std::string());
      std::string nameContains = args.value("nameContains", std::string());
      std::size_t offset = 0;
      if (args.contains("cursor")) {
        std::string cursor = args.value("cursor", std::string());
        std::vector<std::string> fields;
        if (!decodeCursor(cursor, fields) || fields.size() != 5 ||
            fields[0] != "symbols" || fields[1] != compilationId ||
            fields[2] != kind || fields[3] != nameContains ||
            !parseNonNegativeInteger(fields[4], offset)) {
          return recoverableOutcome(
              "invalid_cursor",
              "Symbols cursor is invalid, expired, or belongs to another query",
              "Restart pagination without a cursor.");
        }
      }
      int pageSize = args.value("pageSize", 100);
      if (pageSize <= 0) pageSize = 100;
      if (pageSize > 500) pageSize = 500;

      std::vector<CompilationSymbol> filtered;
      const std::vector<CompilationSymbol>& symbols = snapshot->result.symbols;
      for (std::size_t i = 0; i < symbols.size(); i++) {
        if (!kind.empty() && symbols[i].kind != kind) continue;
        if (!nameContains.empty() &&
            symbols[i].name.find(nameContains) == std::string::npos) {
          continue;
        }
        filtered.push_back(symbols[i]);
      }
      std::size_t total = filtered.size();
      if (offset > total) {
        return recoverableOutcome(
            "invalid_cursor", "Symbols cursor offset is outside the result set",
            "Restart pagination without a cursor.");
      }
      std::size_t end = offset + static_cast<std::size_t>(pageSize);
      if (end > total) end = total;

      json structured = json::object();
      structured["ok"] = true;
      structured["compilationId"] = compilationId;
      structured["symbols"] = symbolsToJson(filtered, offset, end);
      structured["total"] = total;
      if (end < total) {
        std::vector<std::string> fields;
        fields.push_back("symbols");
        fields.push_back(compilationId);
        fields.push_back(kind);
        fields.push_back(nameContains);
        fields.push_back(std::to_string(end));
        structured["nextCursor"] = encodeCursor(fields);
      }
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Symbols retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["compilationId"] = stringSchema(1);
    props["severity"] = enumSchema({"info", "warning", "debug", "error"});
    props["cursor"] = stringSchema(1);
    props["pageSize"] = integerSchema(1, 500, true, true);

    McpToolDefinition tool;
    tool.name = "get_compilation_debug";
    tool.title = "Get compilation debug information";
    tool.description =
        "Read structured diagnostics, compilation statistics, and the ordered "
        "compiled resources map (index, path, packed, packedSize, "
        "unpackedSize) from a compilationId snapshot, with diagnostic "
        "severity filtering and cursor pagination. Reports compilation_stale "
        "if a dependency changed.";
    tool.inputSchema = toolInputSchema(props, {"compilationId"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.snapshotStore || !deps.stalenessChecker) {
        return internalOutcome("Snapshot services are not configured");
      }
      std::string compilationId = args.value("compilationId", std::string());
      std::shared_ptr<CompilationSnapshot> snapshot;
      std::string code, message, hint;
      if (!deps.snapshotStore->get(compilationId, snapshot, code, message,
                                   hint)) {
        return recoverableOutcome(code, message, hint);
      }
      std::string changedPath;
      if (deps.stalenessChecker->isStale(*snapshot, changedPath)) {
        return recoverableOutcome(
            "compilation_stale",
            "Compilation snapshot is stale because a dependency changed: " +
                changedPath,
            "Recompile the program before inspecting it.");
      }

      std::string severity = args.value("severity", std::string());
      std::size_t offset = 0;
      if (args.contains("cursor")) {
        std::string cursor = args.value("cursor", std::string());
        std::vector<std::string> fields;
        if (!decodeCursor(cursor, fields) || fields.size() != 4 ||
            fields[0] != "debug" || fields[1] != compilationId ||
            fields[2] != severity ||
            !parseNonNegativeInteger(fields[3], offset)) {
          return recoverableOutcome(
              "invalid_cursor",
              "Debug cursor is invalid, expired, or belongs to another query",
              "Restart pagination without a cursor.");
        }
      }
      int pageSize = args.value("pageSize", 100);
      if (pageSize <= 0) pageSize = 100;
      if (pageSize > 500) pageSize = 500;

      std::vector<CompilationDiagnosticEntry> filtered;
      const std::vector<CompilationDiagnosticEntry>& entries =
          snapshot->result.diagnosticEntries;
      for (std::size_t i = 0; i < entries.size(); i++) {
        if (!severity.empty() && entries[i].severity != severity) continue;
        filtered.push_back(entries[i]);
      }
      std::size_t total = filtered.size();
      if (offset > total) {
        return recoverableOutcome(
            "invalid_cursor", "Debug cursor offset is outside the result set",
            "Restart pagination without a cursor.");
      }
      std::size_t end = offset + static_cast<std::size_t>(pageSize);
      if (end > total) end = total;

      std::vector<CompilationDiagnosticEntry> page;
      for (std::size_t i = offset; i < end; i++) page.push_back(filtered[i]);

      json structured = json::object();
      structured["ok"] = true;
      structured["compilationId"] = compilationId;
      structured["success"] = snapshot->result.success;
      structured["exitCode"] = snapshot->result.exitCode;
      structured["retriedWithAscii8"] = snapshot->result.retriedWithAscii8;
      structured["diagnostics"] = diagnosticsToJson(page);
      structured["diagnosticsTotal"] = total;
      structured["statistics"] = snapshot->result.hasStatistics
                                     ? statisticsToJson(
                                           snapshot->result.statistics)
                                     : json::object();
      structured["resources"] =
          resourcesToJson(snapshot->result.resources);
      if (end < total) {
        std::vector<std::string> fields;
        fields.push_back("debug");
        fields.push_back(compilationId);
        fields.push_back(severity);
        fields.push_back(std::to_string(end));
        structured["nextCursor"] = encodeCursor(fields);
      }
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Compilation debug information retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["line"] = integerSchema(1, 0, true, false);

    McpToolDefinition tool;
    tool.name = "get_line";
    tool.title = "Read a source line";
    tool.description =
        "Read one 1-based physical line from a workspace text file. Returns "
        "line text without terminators, line count, and revision.";
    tool.inputSchema = toolInputSchema(props, {"path", "line"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.workspaceService) {
        return internalOutcome("Workspace service is not configured");
      }
      WorkspaceLineReadResult result;
      WorkspaceError error;
      if (!deps.workspaceService->getLine(
              args.value("path", std::string()),
              args.value("line", 0), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["line"] = result.line;
      structured["text"] = result.text;
      structured["lineCount"] = result.lineCount;
      structured["revision"] = result.revision;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Line retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["cursor"] = stringSchema(1);
    props["pageSize"] = integerSchema(1, 500, true, true);

    McpToolDefinition tool;
    tool.name = "get_lines";
    tool.title = "Read source lines";
    tool.description =
        "Read 1-based physical lines from a workspace text file with cursor "
        "pagination. Returns text without terminators, line count, and "
        "revision.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.workspaceService) {
        return internalOutcome("Workspace service is not configured");
      }
      WorkspaceLineReadResult result;
      WorkspaceError error;
      if (!deps.workspaceService->getLines(
              args.value("path", std::string()),
              args.value("cursor", std::string()),
              args.value("pageSize", 100), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json lines = json::array();
      for (std::size_t i = 0; i < result.lines.size(); i++) {
        json item = json::object();
        item["line"] = result.lines[i].line;
        item["text"] = result.lines[i].text;
        lines.push_back(item);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["lineCount"] = result.lineCount;
      structured["startLine"] = result.startLine;
      structured["lines"] = lines;
      if (!result.nextCursor.empty()) {
        structured["nextCursor"] = result.nextCursor;
      }
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Lines retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["line"] = integerSchema(1, 0, true, false);
    props["text"] = stringSchema(0);
    props["expectedRevision"] = revisionSchema();

    McpToolDefinition tool;
    tool.name = "set_line";
    tool.title = "Replace a source line";
    tool.description =
        "Replace one 1-based physical line in a workspace text file atomically, "
        "preserving line endings and checking optional expectedRevision.";
    tool.inputSchema = toolInputSchema(props, {"path", "line", "text"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.workspaceService) {
        return internalOutcome("Workspace service is not configured");
      }
      WorkspaceLineWriteResult result;
      WorkspaceError error;
      if (!deps.workspaceService->setLine(
              args.value("path", std::string()),
              args.value("line", 0), args.value("text", std::string()),
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["line"] = result.line;
      structured["text"] = result.text;
      structured["lineCount"] = result.lineCount;
      structured["revision"] = result.revision;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Line updated";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["line"] = integerSchema(1, 0, true, false);
    props["text"] = stringSchema(0);
    props["expectedRevision"] = revisionSchema();

    McpToolDefinition tool;
    tool.name = "insert_line";
    tool.title = "Insert a source line";
    tool.description =
        "Insert a physical line before a 1-based line (or at lineCount + 1 to "
        "append) atomically, preserving line endings and checking optional "
        "expectedRevision.";
    tool.inputSchema = toolInputSchema(props, {"path", "line", "text"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.workspaceService) {
        return internalOutcome("Workspace service is not configured");
      }
      WorkspaceLineWriteResult result;
      WorkspaceError error;
      if (!deps.workspaceService->insertLine(
              args.value("path", std::string()),
              args.value("line", 0), args.value("text", std::string()),
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["line"] = result.line;
      structured["text"] = result.text;
      structured["lineCount"] = result.lineCount;
      structured["revision"] = result.revision;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Line inserted";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["line"] = integerSchema(1, 0, true, false);
    props["expectedRevision"] = revisionSchema();

    McpToolDefinition tool;
    tool.name = "delete_line";
    tool.title = "Delete a source line";
    tool.description =
        "Delete one 1-based physical line from a workspace text file atomically, "
        "preserving line endings and checking optional expectedRevision.";
    tool.inputSchema = toolInputSchema(props, {"path", "line"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.workspaceService) {
        return internalOutcome("Workspace service is not configured");
      }
      WorkspaceLineWriteResult result;
      WorkspaceError error;
      if (!deps.workspaceService->deleteLine(
              args.value("path", std::string()),
              args.value("line", 0),
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["line"] = result.line;
      structured["text"] = result.text;
      structured["lineCount"] = result.lineCount;
      structured["revision"] = result.revision;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Line deleted";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["pattern"] = stringSchema(1);
    props["ignoreCase"] = booleanSchema();
    props["cursor"] = stringSchema(1);
    props["pageSize"] = integerSchema(1, 500, true, true);

    McpToolDefinition tool;
    tool.name = "search_source";
    tool.title = "Search workspace source";
    tool.description =
        "Search workspace text files with a restricted safe ECMAScript regex "
        "(no backreferences, lookarounds, named groups, or nested quantifiers; "
        "256-byte pattern limit). Results are deterministic and paginated "
        "(default 100, maximum 500 matches per page).";
    tool.inputSchema = toolInputSchema(props, {"path", "pattern"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>& cancellation)
        -> McpToolOutcome {
      if (!deps.searchService) {
        return internalOutcome("Search service is not configured");
      }
      SourceSearchResult result;
      WorkspaceError error;
      if (!deps.searchService->search(
              args.value("path", std::string()),
              args.value("pattern", std::string()),
              args.value("ignoreCase", false),
              args.value("cursor", std::string()),
              args.value("pageSize", 100), cancellation, result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["matches"] = searchMatchesToJson(result.matches);
      structured["scannedFiles"] = result.scannedFiles;
      structured["scannedLines"] = result.scannedLines;
      if (!result.nextCursor.empty()) {
        structured["nextCursor"] = result.nextCursor;
      }
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Search completed";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json vramProps = json::object();
    vramProps["start"] = integerSchema(0, 1048576, true, true);
    vramProps["length"] = integerSchema(1, 1048576, true, true);
    json vramSchema = objectSchema(vramProps, {"start", "length"});
    vramSchema["type"] = json::array({"boolean", "object"});

    json conditionProps = json::object();
    conditionProps["kind"] = enumSchema({"pcInSlot"});
    conditionProps["block"] = integerSchema(0, 255, true, true);
    json conditionSchema = objectSchema(conditionProps, {"kind", "block"});

    json breakpointProps = json::object();
    breakpointProps["label"] = stringSchema(0);
    breakpointProps["address"] = integerSchema(0, 65535, true, true);
    breakpointProps["condition"] = conditionSchema;
    json breakpointSchema = objectSchema(breakpointProps, {"address"});

    json inputProps = json::object();
    inputProps["time"] = numberSchema(0.0, true);
    inputProps["kind"] = enumSchema({"type", "key", "joy", "button"});
    inputProps["text"] = stringSchema(1);
    inputProps["key"] = stringSchema(1);
    inputProps["duration"] = numberSchema(0.0, true);
    inputProps["direction"] = enumSchema({"left", "right", "up", "down"});
    inputProps["state"] = enumSchema({"down", "up"});
    inputProps["button"] = enumSchema({"a", "b"});
    json inputSchema = objectSchema(inputProps, {"time", "kind"});

    json props = json::object();
    props["path"] = stringSchema(1);
    props["machine"] = stringSchema(1);
    props["delaySeconds"] = numberSchema(0.0, true);
    props["screenshot"] = booleanSchema();
    props["screenshotMode"] = enumSchema({"scaled", "raw"});
    props["vram"] = vramSchema;
    props["breakpoints"] = arraySchema(breakpointSchema);
    props["input"] = arraySchema(inputSchema);
    props["accelerate"] = booleanSchema();
    props["throttle"] = enumSchema({"on", "off"});
    props["includeCpuRegisters"] = booleanSchema();
    props["timeoutSeconds"] = integerSchema(1, 3600, true, true);
    props["waitForProgramStart"] = booleanSchema();
    props["programStartAddress"] = integerSchema(0, 65535, true, true);
    props["programStartTimeoutSeconds"] = numberSchema(0.0, true);

    McpToolDefinition tool;
    tool.name = "capture_msx_memory";
    tool.title = "Capture MSX memory and screen in openMSX";
    tool.description =
        "Run a workspace ROM in openMSX and capture RAM 0xC000-0xFFFF, "
        "optional VRAM/VDP registers, optional CPU registers, and an optional "
        "screenshot beside the ROM. Supports emulated-time fallback, program "
        "start synchronization from the ROM header or programStartAddress, "
        "declarative pre-boot pcInSlot breakpoints, timed keyboard/joystick "
        "input, and acceleration/throttle precedence. Returns a captureId.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>& cancellation)
        -> McpToolOutcome {
      if (!deps.debugCaptureService) {
        return internalOutcome("Debug capture service is not configured");
      }

      DebugCaptureOptions options;
      if (args.contains("machine")) {
        options.machine = args.value("machine", std::string());
      }
      if (args.contains("delaySeconds")) {
        options.delaySeconds = args.value("delaySeconds", 0.0);
      }
      if (args.contains("screenshot")) {
        options.screenshot = args.value("screenshot", true);
      }
      if (args.contains("screenshotMode")) {
        options.screenshotMode = args.value("screenshotMode", std::string());
      }
      if (args.contains("vram")) {
        if (args["vram"].is_boolean()) {
          options.vram.enabled = args["vram"].get<bool>();
          options.vram.full = true;
        } else if (args["vram"].is_object()) {
          options.vram.enabled = true;
          options.vram.full = false;
          options.vram.start = args["vram"].value("start", 0);
          options.vram.length = args["vram"].value("length", 0);
        }
      }
      if (args.contains("breakpoints") && args["breakpoints"].is_array()) {
        for (std::size_t i = 0; i < args["breakpoints"].size(); i++) {
          const json& item = args["breakpoints"][i];
          DebugCaptureBreakpoint breakpoint;
          breakpoint.label = item.value("label", std::string());
          breakpoint.address = item.value("address", 0);
          if (item.contains("condition") &&
              item["condition"].is_object()) {
            breakpoint.hasCondition = true;
            breakpoint.conditionKind =
                item["condition"].value("kind", std::string());
            breakpoint.conditionBlock =
                item["condition"].value("block", 0);
          }
          options.breakpoints.push_back(breakpoint);
        }
      }
      if (args.contains("input") && args["input"].is_array()) {
        for (std::size_t i = 0; i < args["input"].size(); i++) {
          const json& item = args["input"][i];
          DebugInputEvent event;
          event.time = item.value("time", 0.0);
          event.kind = item.value("kind", std::string());
          event.text = item.value("text", std::string());
          event.key = item.value("key", std::string());
          event.duration = item.value("duration", 0.1);
          event.direction = item.value("direction", std::string());
          event.state = item.value("state", std::string());
          event.button = item.value("button", std::string());
          options.input.push_back(event);
        }
      }
      if (args.contains("accelerate")) {
        options.accelerate = args.value("accelerate", false);
      }
      if (args.contains("throttle")) {
        options.throttle = args.value("throttle", std::string());
      }
      if (args.contains("includeCpuRegisters")) {
        options.includeCpuRegisters =
            args.value("includeCpuRegisters", false);
      }
      if (args.contains("timeoutSeconds")) {
        options.timeoutSeconds = args.value("timeoutSeconds", 120);
      }
      if (args.contains("waitForProgramStart")) {
        options.waitForProgramStart =
            args.value("waitForProgramStart", true);
      }
      if (args.contains("programStartAddress")) {
        options.hasProgramStartAddress = true;
        options.programStartAddress = args.value("programStartAddress", 0);
      }
      if (args.contains("programStartTimeoutSeconds")) {
        options.programStartTimeoutSeconds =
            args.value("programStartTimeoutSeconds", 30.0);
      }

      DebugCaptureSnapshot snapshot;
      DebugCaptureError error;
      if (!deps.debugCaptureService->capture(
              args.value("path", std::string()), options, cancellation,
              snapshot, error)) {
        if (isValidationErrorCode(error.code)) {
          return validationOutcome(error.code, error.message, error.hint);
        }
        if (error.code == "internal_error") {
          return internalOutcome(error.message);
        }
        return recoverableOutcome(error.code, error.message, error.hint);
      }

      json structured = json::object();
      structured["ok"] = true;
      structured["captureId"] = snapshot.id;
      structured["trigger"] = snapshot.metadata.trigger;
      structured["emulatedTime"] = snapshot.metadata.emulatedTime;
      structured["machine"] = snapshot.metadata.machine;
      structured["ramSize"] = snapshot.metadata.ramSize;
      structured["screenshot"] = snapshot.metadata.screenshot;
      structured["screenshotMode"] = snapshot.metadata.screenshotMode;
      std::string programStartStatus =
          snapshot.metadata.programStartStatus.empty()
              ? std::string("unavailable")
              : snapshot.metadata.programStartStatus;
      json programStart = json::object();
      programStart["status"] = programStartStatus;
      if (snapshot.metadata.programStartAddress >= 0) {
        programStart["entryAddress"] = snapshot.metadata.programStartAddress;
      }
      if (snapshot.metadata.programStartTime >= 0.0) {
        programStart["emulatedTime"] = snapshot.metadata.programStartTime;
      }
      if (programStartStatus == "unavailable") {
        programStart["code"] = "program_start_unavailable";
        programStart["hint"] =
            "Set programStartAddress (for example from compile_program "
            "artifact.entryAddress), use delaySeconds >= 7, or set "
            "waitForProgramStart=false.";
        json warnings = json::array();
        warnings.push_back(
            "program_start_unavailable: program start address could not be "
            "determined; capture used power-on timing.");
        structured["warnings"] = warnings;
      }
      structured["programStart"] = programStart;
      json vram = json::object();
      vram["start"] = snapshot.metadata.vramStart;
      vram["length"] = snapshot.metadata.vramLength;
      vram["physicalSize"] = snapshot.metadata.vramPhysicalSize;
      structured["vram"] = vram;
      structured["artifacts"] = artifactsToJson(snapshot.artifacts);
      if (snapshot.metadata.hasCpuRegisters) {
        structured["registers"] =
            registersToJson(snapshot.metadata.registers);
      }
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MSX memory capture completed";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["captureId"] = stringSchema(1);
    props["region"] = enumSchema({"ram", "vram", "vdpRegs", "cpuRegs"});
    props["address"] = integerSchema(0, 262143, true, true);
    props["length"] = integerSchema(1, 4096, true, true);

    McpToolDefinition tool;
    tool.name = "read_msx_memory";
    tool.title = "Read captured MSX memory or registers";
    tool.description =
        "Read a bounded slice of RAM (CPU addresses 0xC000-0xFFFF), VRAM "
        "(physical VRAM offsets), VDP registers, or CPU registers from a "
        "captureId. Returns hex bytes, printable ASCII preview, region size, "
        "and named Z80 register fields for cpuRegs. Default slice length is "
        "256 bytes; maximum is 4096 bytes.";
    tool.inputSchema =
        toolInputSchema(props, {"captureId", "region"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.debugCaptureService) {
        return internalOutcome("Debug capture service is not configured");
      }
      bool hasAddress = args.contains("address");
      bool hasLength = args.contains("length");
      MsxMemoryReadResult result;
      DebugCaptureError error;
      if (!deps.debugCaptureService->readMemory(
              args.value("captureId", std::string()),
              args.value("region", std::string()), hasAddress,
              args.value("address", 0), hasLength,
              args.value("length", 0), result, error)) {
        if (error.code == "internal_error") {
          return internalOutcome(error.message);
        }
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["captureId"] = args.value("captureId", std::string());
      structured["region"] = result.region;
      structured["regionStartAddress"] = result.regionStartAddress;
      structured["address"] = result.address;
      structured["length"] = result.length;
      structured["regionSize"] = result.regionSize;
      structured["hex"] = result.hex;
      structured["ascii"] = result.ascii;
      if (result.region == "cpuRegs") {
        structured["registers"] = registersToJson(result.registers);
      }
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Memory region retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["captureId"] = stringSchema(1);

    McpToolDefinition tool;
    tool.name = "get_msx_screenshot";
    tool.title = "Get captured MSX screenshot";
    tool.description =
        "Return the PNG screenshot from a captureId as an MCP image content "
        "block (image/png, base64), together with artifact metadata.";
    tool.inputSchema = toolInputSchema(props, {"captureId"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.debugCaptureService) {
        return internalOutcome("Debug capture service is not configured");
      }
      std::vector<unsigned char> bytes;
      DebugCaptureSnapshot snapshot;
      DebugCaptureError error;
      if (!deps.debugCaptureService->readScreenshot(
              args.value("captureId", std::string()), bytes, snapshot,
              error)) {
        if (error.code == "internal_error") {
          return internalOutcome(error.message);
        }
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["captureId"] = snapshot.id;
      structured["mimeType"] = "image/png";
      structured["size"] = bytes.size();
      std::map<std::string, DebugCaptureArtifact>::const_iterator artifact =
          snapshot.artifacts.find("screenshot");
      if (artifact != snapshot.artifacts.end()) {
        structured["path"] = artifact->second.relativePath;
        structured["revision"] = artifact->second.revision;
      }
      json image = json::object();
      image["type"] = "image";
      image["mimeType"] = "image/png";
      image["data"] = base64Encode(bytes);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Screenshot retrieved";
      outcome.structuredContent = structured;
      outcome.extraContent.push_back(image);
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["slot"] = integerSchema(0, 0, true, false);

    McpToolDefinition tool;
    tool.name = "get_tiny_sprite";
    tool.title = "Read a TinySprite document";
    tool.description =
        "Read a workspace .spr TinySprite text file and return its msx1/msx2 "
        "type, 0-based 16x16 color grids, colors used per slot, content "
        "revision, hardware pattern count, and compiler 64-pattern limit. Use "
        "slot to read one slot; overflow is reported in warnings without "
        "modifying the file.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.tinySpriteService) {
        return internalOutcome("TinySprite service is not configured");
      }
      bool hasSlot = args.contains("slot");
      int slot = args.value("slot", 0);
      TinySpriteReadResult result;
      WorkspaceError error;
      if (!deps.tinySpriteService->read(args.value("path", std::string()),
                                        hasSlot, slot, result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["type"] = tinySpriteTypeName(result.type);
      structured["slotCount"] = result.slotCount;
      structured["hardwarePatterns"] = result.hardwarePatterns;
      structured["emittedHardwarePatterns"] =
          result.emittedHardwarePatterns;
      structured["patternLimit"] = result.patternLimit;
      json slots = json::array();
      for (std::size_t i = 0; i < result.slots.size(); i++) {
        slots.push_back(tinySpriteSlotToJson(result.slots[i]));
      }
      structured["slots"] = slots;
      structured["warnings"] = warningsToJson(result.warnings);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "TinySprite retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["type"] = enumSchema({"msx1", "msx2"});
    props["expectedRevision"] = revisionSchema();
    json slotsSchema = arraySchema(tinySpriteSlotSchema());
    slotsSchema["minItems"] = 1;
    slotsSchema["maxItems"] = 64;
    props["slots"] = slotsSchema;

    McpToolDefinition tool;
    tool.name = "write_tiny_sprite";
    tool.title = "Create or replace a TinySprite document";
    tool.description =
        "Create or replace a workspace .spr TinySprite text file from a type "
        "and 1-64 slots, each with 16 rows of 16 hex or '.' cells. Output is "
        "canonical TinySprite text written atomically. Existing files require "
        "a matching expectedRevision; missing revisions return file_exists. "
        "Writes are refused if expansion exceeds the compiler 64-pattern "
        "limit.";
    tool.inputSchema = toolInputSchema(props, {"path", "type", "slots"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.tinySpriteService) {
        return internalOutcome("TinySprite service is not configured");
      }
      TinySpriteDocument document;
      if (!parseTinySpriteTypeName(args.value("type", std::string()),
                                   document.type)) {
        return validationOutcome("invalid_arguments",
                                 "type must be msx1 or msx2",
                                 "Use msx1 or msx2.");
      }
      if (args.contains("slots") && args["slots"].is_array()) {
        for (std::size_t i = 0; i < args["slots"].size(); i++) {
          const json& item = args["slots"][i];
          TinySpriteSlot slot;
          if (item.contains("rows") && item["rows"].is_array()) {
            for (std::size_t row = 0; row < item["rows"].size(); row++) {
              slot.rows.push_back(item["rows"][row].get<std::string>());
            }
          }
          document.slots.push_back(slot);
        }
      }
      TinySpriteMutationResult result;
      WorkspaceError error;
      if (!deps.tinySpriteService->write(
              args.value("path", std::string()), document,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["type"] = tinySpriteTypeName(result.type);
      structured["slotCount"] = result.slotCount;
      structured["hardwarePatterns"] = result.hardwarePatterns;
      structured["emittedHardwarePatterns"] =
          result.emittedHardwarePatterns;
      structured["patternLimit"] = result.patternLimit;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "TinySprite written";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json operationProps = json::object();
    operationProps["kind"] = enumSchema(
        {"setType", "setSlot", "insertSlot", "deleteSlot"});
    operationProps["type"] = enumSchema({"msx1", "msx2"});
    operationProps["index"] = integerSchema(0, 0, true, false);
    operationProps["rows"] = tinySpriteRowsSchema();
    json operationSchema = objectSchema(operationProps, {"kind"});

    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["operation"] = operationSchema;

    McpToolDefinition tool;
    tool.name = "edit_tiny_sprite";
    tool.title = "Edit a TinySprite document";
    tool.description =
        "Semantically edit an existing workspace .spr TinySprite file with "
        "setType, setSlot, insertSlot, or deleteSlot operations. Unchanged "
        "slots and line endings are preserved, writes are atomic, deleting "
        "the last slot is refused, and edits expanding beyond 64 hardware "
        "patterns are refused. Pass expectedRevision to guard against "
        "concurrent changes.";
    tool.inputSchema = toolInputSchema(props, {"path", "operation"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.tinySpriteService) {
        return internalOutcome("TinySprite service is not configured");
      }
      if (!args.contains("operation") || !args["operation"].is_object()) {
        return validationOutcome("invalid_arguments",
                                 "operation must be an object",
                                 "Provide an operation with kind.");
      }
      const json& operation = args["operation"];
      std::string kind = operation.value("kind", std::string());
      TinySpriteEditOperation edit;
      if (kind == "setType") {
        if (!operation.contains("type") || operation.contains("index") ||
            operation.contains("rows")) {
          return validationOutcome(
              "invalid_arguments",
              "setType requires type and does not accept index or rows",
              "Provide operation.type as msx1 or msx2.");
        }
        edit.kind = TinySpriteEditKind::SetType;
        edit.hasType = true;
        if (!parseTinySpriteTypeName(operation.value("type", std::string()),
                                     edit.type)) {
          return validationOutcome("invalid_arguments",
                                   "operation.type must be msx1 or msx2",
                                   "Use msx1 or msx2.");
        }
      } else if (kind == "setSlot" || kind == "insertSlot") {
        if (!operation.contains("index") || !operation.contains("rows") ||
            operation.contains("type")) {
          return validationOutcome(
              "invalid_arguments",
              kind + " requires index and rows and does not accept type",
              "Provide operation.index and operation.rows.");
        }
        edit.kind = kind == "setSlot" ? TinySpriteEditKind::SetSlot
                                      : TinySpriteEditKind::InsertSlot;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
        edit.hasSlot = true;
        const json& rows = operation["rows"];
        if (rows.is_array()) {
          for (std::size_t i = 0; i < rows.size(); i++) {
            edit.slot.rows.push_back(rows[i].get<std::string>());
          }
        }
      } else if (kind == "deleteSlot") {
        if (!operation.contains("index") || operation.contains("type") ||
            operation.contains("rows")) {
          return validationOutcome(
              "invalid_arguments",
              "deleteSlot requires index and does not accept type or rows",
              "Provide operation.index.");
        }
        edit.kind = TinySpriteEditKind::DeleteSlot;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
      } else {
        return validationOutcome("invalid_arguments",
                                 "Unknown TinySprite edit operation",
                                 "Use setType, setSlot, insertSlot, or deleteSlot.");
      }
      TinySpriteMutationResult result;
      WorkspaceError error;
      if (!deps.tinySpriteService->edit(
              args.value("path", std::string()), edit,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["type"] = tinySpriteTypeName(result.type);
      structured["slotCount"] = result.slotCount;
      structured["hardwarePatterns"] = result.hardwarePatterns;
      structured["emittedHardwarePatterns"] =
          result.emittedHardwarePatterns;
      structured["patternLimit"] = result.patternLimit;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "TinySprite updated";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }
  {
    json props = json::object();
    props["path"] = stringSchema(1);

    McpToolDefinition tool;
    tool.name = "get_mtf_palette";
    tool.title = "Read an MSX Tile Forge palette";
    tool.description =
        "Read a workspace .SC4Pal binary palette and return its 16 RGB colors "
        "(channels 0..7), content revision, and warnings without modifying "
        "the file.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      MtfPaletteReadResult result;
      WorkspaceError error;
      if (!deps.mtfService->readPalette(
              args.value("path", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["colorCount"] = 16;
      json colors = json::array();
      for (std::size_t i = 0; i < result.palette.colors.size(); i++) {
        colors.push_back(mtfColorToJson(result.palette.colors[i]));
      }
      structured["colors"] = colors;
      structured["warnings"] = warningsToJson(result.warnings);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF palette retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    json colors = arraySchema(mtfColorSchema());
    colors["minItems"] = 16;
    colors["maxItems"] = 16;
    props["colors"] = colors;

    McpToolDefinition tool;
    tool.name = "write_mtf_palette";
    tool.title = "Create or replace an MSX Tile Forge palette";
    tool.description =
        "Create or replace a workspace .SC4Pal binary palette from 16 RGB "
        "entries with channels 0..7. Output is canonical .SC4Pal bytes with "
        "zeroed reserved bytes written atomically. Existing files require a "
        "matching expectedRevision; missing revisions return file_exists.";
    tool.inputSchema = toolInputSchema(props, {"path", "colors"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      MtfPalette palette;
      std::string detail;
      if (!parseMtfPaletteColors(args.value("colors", json::array()),
                                 palette, detail)) {
        return validationOutcome("invalid_arguments", detail,
                                 "Provide exactly 16 RGB entries.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->writePalette(
              args.value("path", std::string()), palette,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["colorCount"] = 16;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF palette written";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json updateProps = json::object();
    updateProps["index"] = integerSchema(0, 15, true, true);
    updateProps["r"] = integerSchema(0, 7, true, true);
    updateProps["g"] = integerSchema(0, 7, true, true);
    updateProps["b"] = integerSchema(0, 7, true, true);
    updateProps["color"] = mtfColorSchema();
    json updateSchema = objectSchema(updateProps, {"index"});

    json operationProps = json::object();
    operationProps["kind"] = enumSchema({"setColor", "setColors"});
    operationProps["index"] = integerSchema(0, 15, true, true);
    operationProps["color"] = mtfColorSchema();
    json entries = arraySchema(updateSchema);
    entries["minItems"] = 1;
    entries["maxItems"] = 16;
    operationProps["entries"] = entries;
    json operationSchema = objectSchema(operationProps, {"kind"});

    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["operation"] = operationSchema;

    McpToolDefinition tool;
    tool.name = "edit_mtf_palette";
    tool.title = "Edit an MSX Tile Forge palette";
    tool.description =
        "Semantically edit an existing workspace .SC4Pal file with setColor "
        "or setColors operations while preserving untouched palette entries. "
        "Writes are atomic and support expectedRevision checks.";
    tool.inputSchema = toolInputSchema(props, {"path", "operation"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      if (!args.contains("operation") || !args["operation"].is_object()) {
        return validationOutcome("invalid_arguments",
                                 "operation must be an object",
                                 "Provide an operation with kind.");
      }
      const json& operation = args["operation"];
      std::string kind = operation.value("kind", std::string());
      MtfPaletteEditOperation edit;
      if (kind == "setColor") {
        if (!operation.contains("index") || !operation.contains("color") ||
            operation.contains("entries")) {
          return validationOutcome(
              "invalid_arguments",
              "setColor requires index and color and does not accept entries",
              "Provide operation.index and operation.color.");
        }
        edit.kind = MtfPaletteEditKind::SetColor;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
        edit.hasColor = true;
        if (!parseMtfColor(operation["color"], edit.color)) {
          return validationOutcome("invalid_arguments",
                                   "color requires r, g, and b channels",
                                   "Provide an RGB color object.");
        }
      } else if (kind == "setColors") {
        if (!operation.contains("entries") ||
            !operation["entries"].is_array() || operation.contains("index") ||
            operation.contains("color")) {
          return validationOutcome(
              "invalid_arguments",
              "setColors requires entries and does not accept index or color",
              "Provide operation.entries with index and RGB values.");
        }
        edit.kind = MtfPaletteEditKind::SetColors;
        for (std::size_t i = 0; i < operation["entries"].size(); i++) {
          const json& entry = operation["entries"][i];
          MtfPaletteColorEntry colorEntry;
          if (!entry.is_object() || !entry.contains("index")) {
            return validationOutcome("invalid_arguments",
                                     "each entry requires an index",
                                     "Provide entry.index and RGB values.");
          }
          colorEntry.index = entry.value("index", 0);
          if (entry.contains("color")) {
            if (!parseMtfColor(entry["color"], colorEntry.color)) {
              return validationOutcome("invalid_arguments",
                                       "entry color requires r, g, and b",
                                       "Provide an RGB color object.");
            }
          } else if (entry.contains("r") && entry.contains("g") &&
                     entry.contains("b")) {
            colorEntry.color = MtfColor(entry.value("r", 0),
                                        entry.value("g", 0),
                                        entry.value("b", 0));
          } else {
            return validationOutcome(
                "invalid_arguments",
                "entry requires color or r, g, and b channels",
                "Provide RGB values for each entry.");
          }
          edit.entries.push_back(colorEntry);
        }
      } else {
        return validationOutcome("invalid_arguments",
                                 "Unknown MTF palette edit operation",
                                 "Use setColor or setColors.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->editPalette(
              args.value("path", std::string()), edit,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["colorCount"] = 16;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF palette updated";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["tile"] = integerSchema(0, 255, true, true);

    McpToolDefinition tool;
    tool.name = "get_mtf_tileset";
    tool.title = "Read an MSX Tile Forge tileset";
    tool.description =
        "Read a workspace .SC4Tiles binary tileset and return tile count, "
        "project limit, content revision, and all tiles or one selected tile "
        "with eight rows of pattern bits and foreground/background colors. "
        "The file is never modified.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      bool hasTile = args.contains("tile");
      int tile = args.value("tile", 0);
      MtfTilesetReadResult result;
      WorkspaceError error;
      if (!deps.mtfService->readTileset(
              args.value("path", std::string()), hasTile, tile, result,
              error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["tileCount"] = result.tileCount;
      structured["tileLimit"] = result.tileLimit;
      json tiles = json::array();
      for (std::size_t i = 0; i < result.tiles.size(); i++) {
        tiles.push_back(mtfTileToJson(result.tiles[i]));
      }
      structured["tiles"] = tiles;
      structured["warnings"] = warningsToJson(result.warnings);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF tileset retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["tileCount"] = integerSchema(1, 256, true, true);
    props["tileLimit"] = integerSchema(1, 256, true, true);
    json tiles = arraySchema(mtfTileSchema());
    tiles["minItems"] = 1;
    tiles["maxItems"] = 256;
    props["tiles"] = tiles;

    McpToolDefinition tool;
    tool.name = "write_mtf_tileset";
    tool.title = "Create or replace an MSX Tile Forge tileset";
    tool.description =
        "Create or replace a workspace .SC4Tiles binary tileset from tile "
        "count, project limit, and 1..256 tiles with eight rows of 8-bit "
        "pattern strings and foreground/background colors. Output is "
        "canonical .SC4Tiles bytes written atomically; existing files require "
        "a matching expectedRevision.";
    tool.inputSchema =
        toolInputSchema(props, {"path", "tileCount", "tileLimit", "tiles"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      MtfTileset tileset;
      tileset.tileCount = args.value("tileCount", 0);
      tileset.tileLimit = args.value("tileLimit", 0);
      std::string detail;
      if (!parseMtfTilesetTiles(args.value("tiles", json::array()),
                                tileset.tiles, detail)) {
        return validationOutcome("invalid_arguments", detail,
                                 "Provide 8-row tile definitions.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->writeTileset(
              args.value("path", std::string()), tileset,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["tileCount"] = result.tileCount;
      structured["tileLimit"] = result.tileLimit;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF tileset written";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json operationProps = json::object();
    operationProps["kind"] = enumSchema(
        {"setTile", "insertTile", "deleteTile", "setTileLimit"});
    operationProps["index"] = integerSchema(0, 256, true, true);
    operationProps["tile"] = mtfTileSchema();
    operationProps["tileLimit"] = integerSchema(1, 256, true, true);
    operationProps["replacement"] = integerSchema(0, 256, true, true);
    json operationSchema = objectSchema(operationProps, {"kind"});

    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["operation"] = operationSchema;

    McpToolDefinition tool;
    tool.name = "edit_mtf_tileset";
    tool.title = "Edit an MSX Tile Forge tileset";
    tool.description =
        "Semantically edit an existing workspace .SC4Tiles file with "
        "setTile, insertTile, deleteTile, or setTileLimit operations. "
        "Unchanged tiles are preserved, sibling .SC4Super references are "
        "shifted when tile indices change, referenced deletions require a "
        "replacement index, and writes are atomic.";
    tool.inputSchema = toolInputSchema(props, {"path", "operation"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      if (!args.contains("operation") || !args["operation"].is_object()) {
        return validationOutcome("invalid_arguments",
                                 "operation must be an object",
                                 "Provide an operation with kind.");
      }
      const json& operation = args["operation"];
      std::string kind = operation.value("kind", std::string());
      MtfTilesetEditOperation edit;
      std::string detail;
      if (kind == "setTile" || kind == "insertTile") {
        if (!operation.contains("index") || !operation.contains("tile") ||
            operation.contains("tileLimit") ||
            operation.contains("replacement")) {
          return validationOutcome(
              "invalid_arguments",
              kind + " requires index and tile and does not accept "
                     "tileLimit or replacement",
              "Provide operation.index and operation.tile.");
        }
        edit.kind = kind == "setTile" ? MtfTilesetEditKind::SetTile
                                      : MtfTilesetEditKind::InsertTile;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
        edit.hasTile = true;
        if (!parseMtfTile(operation["tile"], edit.tile, detail)) {
          return validationOutcome("invalid_arguments", detail,
                                   "Provide an 8-row tile definition.");
        }
      } else if (kind == "deleteTile") {
        if (!operation.contains("index") || operation.contains("tile") ||
            operation.contains("tileLimit")) {
          return validationOutcome(
              "invalid_arguments",
              "deleteTile requires index and does not accept tile or "
              "tileLimit",
              "Provide operation.index and optional replacement.");
        }
        edit.kind = MtfTilesetEditKind::DeleteTile;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
        if (operation.contains("replacement")) {
          edit.hasReplacement = true;
          edit.replacement = operation.value("replacement", 0);
        }
      } else if (kind == "setTileLimit") {
        if (!operation.contains("tileLimit") || operation.contains("index") ||
            operation.contains("tile") || operation.contains("replacement")) {
          return validationOutcome(
              "invalid_arguments",
              "setTileLimit requires tileLimit and does not accept index, "
              "tile, or replacement",
              "Provide operation.tileLimit between 1 and 256.");
        }
        edit.kind = MtfTilesetEditKind::SetTileLimit;
        edit.hasTileLimit = true;
        edit.tileLimit = operation.value("tileLimit", 0);
      } else {
        return validationOutcome("invalid_arguments",
                                 "Unknown MTF tileset edit operation",
                                 "Use setTile, insertTile, deleteTile, or "
                                 "setTileLimit.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->editTileset(
              args.value("path", std::string()), edit,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["tileCount"] = result.tileCount;
      structured["tileLimit"] = result.tileLimit;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF tileset updated";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["index"] = integerSchema(0, 0, true, false);
    props["offset"] = integerSchema(0, 0, true, false);
    props["pageSize"] = integerSchema(1, 64, true, true);

    McpToolDefinition tool;
    tool.name = "get_mtf_supertiles";
    tool.title = "Read MSX Tile Forge supertiles";
    tool.description =
        "Read a workspace .SC4Super binary document and return count, limit, "
        "grid dimensions, revision, warnings, and either one selected "
        "supertile or a bounded page of grids with nextOffset continuation. "
        "A missing sibling .SC4Tiles is reported as a warning.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      bool hasIndex = args.contains("index");
      if (hasIndex && (args.contains("offset") || args.contains("pageSize"))) {
        return validationOutcome(
            "invalid_arguments",
            "index cannot be combined with offset or pageSize",
            "Provide either index or offset/pageSize.");
      }
      int offset = args.value("offset", 0);
      int pageSize = args.value("pageSize", 16);
      MtfSupertilesReadResult result;
      WorkspaceError error;
      if (!deps.mtfService->readSupertiles(
              args.value("path", std::string()), hasIndex,
              args.value("index", 0), offset, pageSize, result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["count"] = result.count;
      structured["limit"] = result.limit;
      structured["gridWidth"] = result.gridWidth;
      structured["gridHeight"] = result.gridHeight;
      structured["offset"] = result.offset;
      structured["pageSize"] = result.pageSize;
      structured["total"] = result.total;
      structured["hasNext"] = result.hasNext;
      structured["nextOffset"] = result.nextOffset;
      json supertiles = json::array();
      for (std::size_t i = 0; i < result.supertiles.size(); i++) {
        json item = json::object();
        item["index"] = result.supertiles[i].index;
        item["grid"] = mtfGridRowsToJson(result.supertiles[i].rows);
        supertiles.push_back(item);
      }
      structured["supertiles"] = supertiles;
      structured["warnings"] = warningsToJson(result.warnings);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF supertiles retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["count"] = integerSchema(1, 65535, true, true);
    props["gridWidth"] = integerSchema(1, 32, true, true);
    props["gridHeight"] = integerSchema(1, 32, true, true);
    props["limit"] = integerSchema(1, 65535, true, true);
    json itemProps = json::object();
    itemProps["grid"] = mtfGridSchema();
    json supertiles = arraySchema(objectSchema(itemProps, {"grid"}));
    supertiles["minItems"] = 1;
    supertiles["maxItems"] = 65535;
    props["supertiles"] = supertiles;

    McpToolDefinition tool;
    tool.name = "write_mtf_supertiles";
    tool.title = "Create or replace MSX Tile Forge supertiles";
    tool.description =
        "Create or replace a workspace .SC4Super binary document from count, "
        "grid width/height, project limit, and count tile-index grids. Output "
        "uses the canonical one-byte or three-byte count header and is "
        "written atomically. Existing files require a matching "
        "expectedRevision; missing revisions return file_exists. If a sibling "
        ".SC4Map exists it is validated and rewritten when the map index "
        "width must change; sibling revisions are reported in relatedFiles.";
    tool.inputSchema = toolInputSchema(
        props, {"path", "count", "gridWidth", "gridHeight", "limit",
                "supertiles"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      MtfSupertiles document;
      document.count = args.value("count", 0);
      document.gridWidth = args.value("gridWidth", 0);
      document.gridHeight = args.value("gridHeight", 0);
      document.limit = args.value("limit", 0);
      if (!args.contains("supertiles") || !args["supertiles"].is_array()) {
        return validationOutcome("invalid_arguments",
                                 "supertiles must be an array",
                                 "Provide count supertile grids.");
      }
      for (std::size_t i = 0; i < args["supertiles"].size(); i++) {
        const json& item = args["supertiles"][i];
        if (!item.is_object() || !item.contains("grid")) {
          return validationOutcome("invalid_arguments",
                                   "each supertile requires a grid",
                                   "Provide a grid of tile indices.");
        }
        MtfSupertile supertile;
        std::string detail;
        if (!parseMtfSuperGrid(item["grid"], supertile, detail)) {
          return validationOutcome("invalid_arguments", detail,
                                   "Provide a rectangular grid of tile "
                                   "indices.");
        }
        document.supertiles.push_back(supertile);
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->writeSupertiles(
              args.value("path", std::string()), document,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["count"] = result.supertileCount;
      structured["gridWidth"] = result.gridWidth;
      structured["gridHeight"] = result.gridHeight;
      structured["limit"] = result.supertileLimit;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF supertiles written";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json operationProps = json::object();
    operationProps["kind"] = enumSchema(
        {"setSupertile", "insertSupertile", "deleteSupertile", "setLimit"});
    operationProps["index"] = integerSchema(0, 0, true, false);
    operationProps["grid"] = mtfGridSchema();
    operationProps["limit"] = integerSchema(1, 65535, true, true);
    operationProps["replacement"] = integerSchema(0, 0, true, false);
    json operationSchema = objectSchema(operationProps, {"kind"});

    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["operation"] = operationSchema;

    McpToolDefinition tool;
    tool.name = "edit_mtf_supertiles";
    tool.title = "Edit MSX Tile Forge supertiles";
    tool.description =
        "Semantically edit an existing workspace .SC4Super file with "
        "setSupertile, insertSupertile, deleteSupertile, or setLimit "
        "operations. Sibling .SC4Map references are shifted for inserts and "
        "deletes, crossing the 255/256 count boundary rewrites the map index "
        "width, referenced deletions require a replacement index, and writes "
        "are atomic with relatedFiles reporting.";
    tool.inputSchema = toolInputSchema(props, {"path", "operation"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      if (!args.contains("operation") || !args["operation"].is_object()) {
        return validationOutcome("invalid_arguments",
                                 "operation must be an object",
                                 "Provide an operation with kind.");
      }
      const json& operation = args["operation"];
      std::string kind = operation.value("kind", std::string());
      MtfSupertilesEditOperation edit;
      std::string detail;
      if (kind == "setSupertile" || kind == "insertSupertile") {
        if (!operation.contains("index") || !operation.contains("grid") ||
            operation.contains("limit") ||
            operation.contains("replacement")) {
          return validationOutcome(
              "invalid_arguments",
              kind + " requires index and grid and does not accept limit or "
                     "replacement",
              "Provide operation.index and operation.grid.");
        }
        edit.kind = kind == "setSupertile"
                        ? MtfSupertilesEditKind::SetSupertile
                        : MtfSupertilesEditKind::InsertSupertile;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
        edit.hasSupertile = true;
        if (!parseMtfSuperGrid(operation["grid"], edit.supertile, detail)) {
          return validationOutcome("invalid_arguments", detail,
                                   "Provide a rectangular grid of tile "
                                   "indices.");
        }
      } else if (kind == "deleteSupertile") {
        if (!operation.contains("index") || operation.contains("grid") ||
            operation.contains("limit")) {
          return validationOutcome(
              "invalid_arguments",
              "deleteSupertile requires index and does not accept grid or "
              "limit",
              "Provide operation.index and optional replacement.");
        }
        edit.kind = MtfSupertilesEditKind::DeleteSupertile;
        edit.hasIndex = true;
        edit.index = operation.value("index", 0);
        if (operation.contains("replacement")) {
          edit.hasReplacement = true;
          edit.replacement = operation.value("replacement", 0);
        }
      } else if (kind == "setLimit") {
        if (!operation.contains("limit") || operation.contains("index") ||
            operation.contains("grid") ||
            operation.contains("replacement")) {
          return validationOutcome(
              "invalid_arguments",
              "setLimit requires limit and does not accept index, grid, or "
              "replacement",
              "Provide operation.limit between 1 and 65535.");
        }
        edit.kind = MtfSupertilesEditKind::SetLimit;
        edit.hasLimit = true;
        edit.limit = operation.value("limit", 0);
      } else {
        return validationOutcome("invalid_arguments",
                                 "Unknown MTF supertiles edit operation",
                                 "Use setSupertile, insertSupertile, "
                                 "deleteSupertile, or setLimit.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->editSupertiles(
              args.value("path", std::string()), edit,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["count"] = result.supertileCount;
      structured["gridWidth"] = result.gridWidth;
      structured["gridHeight"] = result.gridHeight;
      structured["limit"] = result.supertileLimit;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF supertiles updated";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["x"] = integerSchema(0, 0, true, false);
    props["y"] = integerSchema(0, 0, true, false);
    props["width"] = integerSchema(1, 64, true, true);
    props["height"] = integerSchema(1, 64, true, true);

    McpToolDefinition tool;
    tool.name = "get_mtf_map";
    tool.title = "Read an MSX Tile Forge map";
    tool.description =
        "Read a workspace .SC4Map binary document with a bounded supertile "
        "coordinate window (x, y, width, height; default 16x16) and return "
        "map dimensions, map index width, expanded tile dimensions, revision, "
        "sibling .SC4Super metadata, the requested supertile-index rows, and "
        "nextY row pagination metadata. Requires a readable same-basename "
        ".SC4Super.";
    tool.inputSchema = toolInputSchema(props, {"path"});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      MtfMapReadResult result;
      WorkspaceError error;
      if (!deps.mtfService->readMap(
              args.value("path", std::string()), args.value("x", 0),
              args.value("y", 0), args.value("width", 0),
              args.value("height", 0), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["mapWidth"] = result.mapWidth;
      structured["mapHeight"] = result.mapHeight;
      structured["indexByteSize"] = result.indexByteSize;
      structured["tileWidth"] = result.tileWidth;
      structured["tileHeight"] = result.tileHeight;
      json sibling = json::object();
      sibling["count"] = result.siblingSupertiles.count;
      sibling["gridWidth"] = result.siblingSupertiles.gridWidth;
      sibling["gridHeight"] = result.siblingSupertiles.gridHeight;
      sibling["indexByteSize"] = result.siblingSupertiles.indexByteSize;
      structured["siblingSupertiles"] = sibling;
      json window = json::object();
      window["x"] = result.windowX;
      window["y"] = result.windowY;
      window["width"] = result.windowWidth;
      window["height"] = result.windowHeight;
      structured["window"] = window;
      structured["rows"] = mtfGridRowsToJson(result.rows);
      structured["hasMore"] = result.hasMore;
      structured["nextY"] = result.nextY;
      structured["warnings"] = warningsToJson(result.warnings);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF map retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["width"] = integerSchema(1, 1024, true, true);
    props["height"] = integerSchema(1, 1024, true, true);
    props["rows"] = arraySchema(
        arraySchema(integerSchema(0, 0, true, false)));

    McpToolDefinition tool;
    tool.name = "write_mtf_map";
    tool.title = "Create or replace an MSX Tile Forge map";
    tool.description =
        "Create or replace a workspace .SC4Map binary document from width, "
        "height, and height rows of width supertile indices. Requires a "
        "readable same-basename .SC4Super; indices are validated against its "
        "count, the map index width follows its count encoding, and compiler "
        "block limits are checked before writing atomically. Existing files "
        "require a matching expectedRevision; missing revisions return "
        "file_exists.";
    tool.inputSchema =
        toolInputSchema(props, {"path", "width", "height", "rows"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      MtfMap map;
      map.width = args.value("width", 0);
      map.height = args.value("height", 0);
      std::string detail;
      if (!parseMtfMapRows(args.value("rows", json::array()), map.width,
                           map.height, map.cells, detail)) {
        return validationOutcome("invalid_arguments", detail,
                                 "Provide height rows of width supertile "
                                 "indices.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->writeMap(
              args.value("path", std::string()), map,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["mapWidth"] = result.mapWidth;
      structured["mapHeight"] = result.mapHeight;
      structured["indexByteSize"] = result.indexByteSize;
      structured["tileWidth"] = result.tileWidth;
      structured["tileHeight"] = result.tileHeight;
      json sibling = json::object();
      sibling["count"] = result.siblingSupertiles.count;
      sibling["gridWidth"] = result.siblingSupertiles.gridWidth;
      sibling["gridHeight"] = result.siblingSupertiles.gridHeight;
      sibling["indexByteSize"] = result.siblingSupertiles.indexByteSize;
      structured["siblingSupertiles"] = sibling;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF map written";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json cellProps = json::object();
    cellProps["x"] = integerSchema(0, 0, true, false);
    cellProps["y"] = integerSchema(0, 0, true, false);
    cellProps["value"] = integerSchema(0, 0, true, false);
    json cellSchema = objectSchema(cellProps, {"x", "y", "value"});

    json operationProps = json::object();
    operationProps["kind"] =
        enumSchema({"setCell", "fillRect", "setCells", "resize"});
    operationProps["x"] = integerSchema(0, 0, true, false);
    operationProps["y"] = integerSchema(0, 0, true, false);
    operationProps["value"] = integerSchema(0, 0, true, false);
    operationProps["width"] = integerSchema(1, 1024, true, true);
    operationProps["height"] = integerSchema(1, 1024, true, true);
    json cells = arraySchema(cellSchema);
    cells["minItems"] = 1;
    cells["maxItems"] = 4096;
    operationProps["cells"] = cells;
    json operationSchema = objectSchema(operationProps, {"kind"});

    json props = json::object();
    props["path"] = stringSchema(1);
    props["expectedRevision"] = revisionSchema();
    props["operation"] = operationSchema;

    McpToolDefinition tool;
    tool.name = "edit_mtf_map";
    tool.title = "Edit an MSX Tile Forge map";
    tool.description =
        "Semantically edit an existing workspace .SC4Map file with setCell, "
        "fillRect, setCells, or resize operations. Only the specified map "
        "cells or dimensions change, supertile indices are validated against "
        "the required same-basename .SC4Super, compiler block limits are "
        "checked, and writes are atomic with relatedFiles reporting.";
    tool.inputSchema = toolInputSchema(props, {"path", "operation"});
    tool.readOnlyHint = false;
    tool.destructiveHint = true;
    tool.idempotentHint = false;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.mtfService) {
        return internalOutcome("MTF service is not configured");
      }
      if (!args.contains("operation") || !args["operation"].is_object()) {
        return validationOutcome("invalid_arguments",
                                 "operation must be an object",
                                 "Provide an operation with kind.");
      }
      const json& operation = args["operation"];
      std::string kind = operation.value("kind", std::string());
      MtfMapEditOperation edit;
      if (kind == "setCell") {
        if (!operation.contains("x") || !operation.contains("y") ||
            !operation.contains("value") || operation.contains("width") ||
            operation.contains("height") || operation.contains("cells")) {
          return validationOutcome(
              "invalid_arguments",
              "setCell requires x, y, and value and does not accept width, "
              "height, or cells",
              "Provide operation.x, operation.y, and operation.value.");
        }
        edit.kind = MtfMapEditKind::SetCell;
        edit.hasX = edit.hasY = edit.hasValue = true;
        edit.x = operation.value("x", 0);
        edit.y = operation.value("y", 0);
        edit.value = operation.value("value", 0);
      } else if (kind == "fillRect") {
        if (!operation.contains("x") || !operation.contains("y") ||
            !operation.contains("width") || !operation.contains("height") ||
            !operation.contains("value") || operation.contains("cells")) {
          return validationOutcome(
              "invalid_arguments",
              "fillRect requires x, y, width, height, and value and does not "
              "accept cells",
              "Provide the rectangle origin, size, and supertile index.");
        }
        edit.kind = MtfMapEditKind::FillRect;
        edit.hasX = edit.hasY = edit.hasWidth = edit.hasHeight =
            edit.hasValue = true;
        edit.x = operation.value("x", 0);
        edit.y = operation.value("y", 0);
        edit.width = operation.value("width", 0);
        edit.height = operation.value("height", 0);
        edit.value = operation.value("value", 0);
      } else if (kind == "setCells") {
        if (!operation.contains("cells") ||
            !operation["cells"].is_array() || operation.contains("x") ||
            operation.contains("y") || operation.contains("value") ||
            operation.contains("width") || operation.contains("height")) {
          return validationOutcome(
              "invalid_arguments",
              "setCells requires cells and does not accept x, y, value, "
              "width, or height",
              "Provide operation.cells with x, y, and value entries.");
        }
        edit.kind = MtfMapEditKind::SetCells;
        for (std::size_t i = 0; i < operation["cells"].size(); i++) {
          const json& cell = operation["cells"][i];
          if (!cell.is_object() || !cell.contains("x") ||
              !cell.contains("y") || !cell.contains("value")) {
            return validationOutcome(
                "invalid_arguments",
                "each cell requires x, y, and value",
                "Provide x, y, and value for each cell entry.");
          }
          edit.cells.push_back(MtfMapCellEdit(
              cell.value("x", 0), cell.value("y", 0),
              cell.value("value", 0)));
        }
      } else if (kind == "resize") {
        if (!operation.contains("width") || !operation.contains("height") ||
            operation.contains("x") || operation.contains("y") ||
            operation.contains("value") || operation.contains("cells")) {
          return validationOutcome(
              "invalid_arguments",
              "resize requires width and height and does not accept x, y, "
              "value, or cells",
              "Provide operation.width and operation.height.");
        }
        edit.kind = MtfMapEditKind::Resize;
        edit.hasWidth = edit.hasHeight = true;
        edit.width = operation.value("width", 0);
        edit.height = operation.value("height", 0);
      } else {
        return validationOutcome("invalid_arguments",
                                 "Unknown MTF map edit operation",
                                 "Use setCell, fillRect, setCells, or resize.");
      }
      MtfMutationResult result;
      WorkspaceError error;
      if (!deps.mtfService->editMap(
              args.value("path", std::string()), edit,
              args.value("expectedRevision", std::string()), result, error)) {
        return recoverableOutcome(error.code, error.message, error.hint);
      }
      json structured = json::object();
      structured["ok"] = true;
      structured["path"] = result.path;
      structured["revision"] = result.revision;
      structured["mapWidth"] = result.mapWidth;
      structured["mapHeight"] = result.mapHeight;
      structured["indexByteSize"] = result.indexByteSize;
      structured["tileWidth"] = result.tileWidth;
      structured["tileHeight"] = result.tileHeight;
      json sibling = json::object();
      sibling["count"] = result.siblingSupertiles.count;
      sibling["gridWidth"] = result.siblingSupertiles.gridWidth;
      sibling["gridHeight"] = result.siblingSupertiles.gridHeight;
      sibling["indexByteSize"] = result.siblingSupertiles.indexByteSize;
      structured["siblingSupertiles"] = sibling;
      structured["relatedFiles"] = mtfRelatedFilesToJson(result.relatedFiles);
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "MTF map updated";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }

  {
    json props = json::object();
    props["section"] =
        enumSchema({"overview", "msxBasic", "statements", "functions",
                    "specialCommands", "dataTypes", "limitations", "formats",
                    "openmsxSetup"});
    props["name"] = stringSchema(1);

    McpToolDefinition tool;
    tool.name = "get_compiler_reference";
    tool.title = "Read the embedded compiler reference";
    tool.description =
        "Read a compact offline reference for MSX-BASIC and msxbas2rom "
        "compiler syntax, or use section openmsxSetup for agent guidance on "
        "configuring openMSX with a JSON file and --mcp-config. Use section "
        "to browse supported statements, functions, special CMD commands, "
        "data types, limitations, ROM or symbol formats, and openMSX setup, "
        "or name to look up a command/function/alias. The catalog is embedded "
        "in the server and needs no workspace, files, or network access.";
    tool.inputSchema = toolInputSchema(props, {});
    tool.readOnlyHint = true;
    tool.destructiveHint = false;
    tool.idempotentHint = true;
    tool.openWorldHint = false;
    tool.handler = [this](const json& args,
                          const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome {
      if (!deps.referenceCatalog) {
        return internalOutcome("Compiler reference catalog is not configured");
      }

      const bool hasSection = args.contains("section");
      std::string sectionId = hasSection
                                  ? args.value("section", std::string())
                                  : std::string("overview");
      const std::string name = args.value("name", std::string());

      std::vector<CompilerReferenceEntry> matchedEntries;
      std::string title;
      std::string summary;
      std::string content;
      std::string resultSection = sectionId;

      if (!name.empty()) {
        matchedEntries = deps.referenceCatalog->findByName(
            name, hasSection ? sectionId : std::string());
        if (matchedEntries.empty()) {
          return recoverableOutcome(
              "reference_not_found",
              "No compiler reference entry matches '" + name + "'" +
                  (hasSection ? " in section '" + sectionId + "'" : "") + ".",
              "Call get_compiler_reference without arguments to list sections "
              "or use a canonical statement/function/CMD name or alias.");
        }
        if (!hasSection) {
          resultSection = "lookup";
          title = "Compiler reference lookup: " +
                  normalizeCompilerReferenceName(name);
        } else {
          const CompilerReferenceSection* section =
              deps.referenceCatalog->findSection(sectionId);
          title = section ? section->title
                          : "Compiler reference lookup: " +
                                normalizeCompilerReferenceName(name);
        }
        summary = "Matching compiler reference entries for '" + name + "'.";
      } else {
        const CompilerReferenceSection* section =
            deps.referenceCatalog->findSection(sectionId);
        if (!section) {
          return recoverableOutcome(
              "reference_not_found",
              "Compiler reference section '" + sectionId + "' was not found.",
              "Use overview, msxBasic, statements, functions, "
              "specialCommands, dataTypes, limitations, formats, or "
              "openmsxSetup.");
        }
        matchedEntries = section->entries;
        title = section->title;
        summary = section->summary;
        content = section->content;
      }

      json entries = json::array();
      for (std::size_t i = 0; i < matchedEntries.size(); i++) {
        entries.push_back(referenceEntryToJson(matchedEntries[i]));
      }

      json availableSections = json::array();
      const std::vector<CompilerReferenceSection>& sections =
          deps.referenceCatalog->sections();
      for (std::size_t i = 0; i < sections.size(); i++) {
        json item = json::object();
        item["id"] = sections[i].id;
        item["title"] = sections[i].title;
        item["entryCount"] = sections[i].entries.size();
        availableSections.push_back(item);
      }

      json counts = json::object();
      counts["statements"] =
          deps.referenceCatalog->countByKind("statement");
      counts["functions"] = deps.referenceCatalog->countByKind("function");
      counts["specialCommands"] =
          deps.referenceCatalog->countByKind("specialCommand");
      counts["entries"] = deps.referenceCatalog->entries().size();

      json structured = json::object();
      structured["ok"] = true;
      structured["section"] = resultSection;
      structured["title"] = title;
      structured["summary"] = summary;
      if (!content.empty()) structured["content"] = content;
      structured["entries"] = entries;
      structured["availableSections"] = availableSections;
      structured["counts"] = counts;
      McpToolOutcome outcome;
      outcome.isError = false;
      outcome.message = "Compiler reference retrieved";
      outcome.structuredContent = structured;
      return outcome;
    };
    registry.add(tool);
  }
}
