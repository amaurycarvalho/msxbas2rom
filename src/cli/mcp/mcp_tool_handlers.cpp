#include "mcp_tool_handlers.h"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "compilation_options_mapper.h"
#include "compilation_request.h"
#include "compilation_result.h"
#include "compilation_snapshot.h"
#include "compilation_snapshot_store.h"
#include "compilation_use_case.h"
#include "cursor_codec.h"
#include "json.hpp"
#include "mcp_tool_registry.h"
#include "recording_resource_content_source.h"
#include "recording_source_resolver.h"
#include "snapshot_staleness_checker.h"
#include "source_search_service.h"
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

json stringSchema(int minLength) {
  json schema = json::object();
  schema["type"] = "string";
  if (minLength > 0) schema["minLength"] = minLength;
  return schema;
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
  outcome.isError = true;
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
    props["outputPath"] = stringSchema(1);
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
        "artifact metadata, statistics, and diagnostics. Deprecated CLI "
        "options are rejected.";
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
        "Read structured diagnostics and compilation statistics from a "
        "compilationId snapshot, with severity filtering and cursor "
        "pagination. Reports compilation_stale if a dependency changed.";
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
    props["expectedRevision"] = stringSchema(1);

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
    props["expectedRevision"] = stringSchema(1);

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
    props["expectedRevision"] = stringSchema(1);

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
}
