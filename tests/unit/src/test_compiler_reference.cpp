/***
 * @file test_compiler_reference.cpp
 * @brief Unit tests for the embedded compiler reference catalog
 */

// NOLINTBEGIN

#include <set>
#include <string>
#include <vector>

#include "compiler_cmd_handler_factory.h"
#include "compiler_function_strategy_factory.h"
#include "compiler_reference_catalog.h"
#include "compiler_statement_strategy_factory.h"
#include "doctest/doctest.h"
#include "parser_statement_strategy_factory.h"
#include "test_support.h"

TEST_SUITE("Compiler reference catalog") {
  TEST_CASE("Catalog entries are deterministic and complete") {
    CompilerReferenceCatalog catalog;
    REQUIRE(catalog.entries().size() > 150);
    CHECK(catalog.sections().size() == 9);
    CHECK(catalog.findSection("openmsxSetup") != nullptr);

    std::string previous;
    for (std::size_t i = 0; i < catalog.entries().size(); i++) {
      const CompilerReferenceEntry& entry = catalog.entries()[i];
      CHECK(!entry.name.empty());
      CHECK(!entry.kind.empty());
      CHECK(!entry.category.empty());
      CHECK(!entry.purpose.empty());
      CHECK(!entry.syntax.empty());
      CHECK(!entry.parameters.empty());
      CHECK(!entry.support.empty());
      if (i > 0) CHECK(previous <= entry.name);
      previous = entry.name;
    }

    CompilerReferenceCatalog second;
    REQUIRE(second.entries().size() == catalog.entries().size());
    for (std::size_t i = 0; i < catalog.entries().size(); i++) {
      CHECK(second.entries()[i].name == catalog.entries()[i].name);
      CHECK(second.entries()[i].syntax == catalog.entries()[i].syntax);
    }

    const CompilerReferenceSection* overview = catalog.findSection("overview");
    REQUIRE(overview != nullptr);
    CHECK(overview->title.find("Compiler Reference") != std::string::npos);
    CHECK(catalog.findSection("missing-section") == nullptr);

    const CompilerReferenceSection* statements =
        catalog.findSection("statements");
    REQUIRE(statements != nullptr);
    CHECK(!statements->entries.empty());
    CHECK(catalog.entriesForSection("statements").size() ==
          statements->entries.size());
    CHECK(catalog.countByKind("statement") == statements->entries.size());
    CHECK(catalog.countByKind("function") >
          catalog.entriesForSection("functions").size() - 1);
    CHECK(catalog.countByKind("specialCommand") ==
          catalog.entriesForSection("specialCommands").size());
  }

  TEST_CASE("Catalog coverage matches parser and compiler factories") {
    CompilerReferenceCatalog catalog;
    ParserStatementStrategyFactory parserStatements;
    CompilerStatementStrategyFactory compilerStatements;
    CompilerFunctionStrategyFactory functions;
    CompilerCmdHandlerFactory commands;

    CHECK(parserStatements.keywords().size() == parserStatements.size());
    CHECK(compilerStatements.keywords().size() ==
          compilerStatements.size());
    CHECK(functions.keywords().size() == functions.size());
    CHECK(commands.keywords().size() == commands.size());

    const std::vector<std::string> parserKeywords =
        parserStatements.keywords();
    for (std::size_t i = 0; i < parserKeywords.size(); i++) {
      const std::string& keyword = parserKeywords[i];
      std::vector<CompilerReferenceEntry> matches =
          catalog.findByName(keyword, "statements");
      INFO("missing statement reference: " << keyword);
      CHECK(!matches.empty());
    }

    const std::vector<std::string> compilerKeywords =
        compilerStatements.keywords();
    for (std::size_t i = 0; i < compilerKeywords.size(); i++) {
      const std::string& keyword = compilerKeywords[i];
      std::vector<CompilerReferenceEntry> matches =
          catalog.findByName(keyword, "statements");
      INFO("missing compiler statement reference: " << keyword);
      CHECK(!matches.empty());
    }

    const std::vector<std::string> functionKeywords = functions.keywords();
    for (std::size_t i = 0; i < functionKeywords.size(); i++) {
      const std::string& keyword = functionKeywords[i];
      if (keyword == "NOOPERATION") continue;
      std::vector<CompilerReferenceEntry> matches =
          catalog.findByName(keyword, "functions");
      INFO("missing function reference: " << keyword);
      CHECK(!matches.empty());
    }

    const std::vector<std::string> commandKeywords = commands.keywords();
    for (std::size_t i = 0; i < commandKeywords.size(); i++) {
      const std::string& keyword = commandKeywords[i];
      std::vector<CompilerReferenceEntry> matches =
          catalog.findByName(keyword, "specialCommands");
      INFO("missing special command reference: " << keyword);
      CHECK(!matches.empty());
    }
  }

  TEST_CASE("Catalog lookup is case-insensitive and alias-aware") {
    CompilerReferenceCatalog catalog;

    std::vector<CompilerReferenceEntry> printMatches =
        catalog.findByName("print", "");
    REQUIRE(printMatches.size() == 1);
    CHECK(printMatches[0].name == "PRINT");
    CHECK(printMatches[0].syntax.find("PRINT") != std::string::npos);

    std::vector<CompilerReferenceEntry> aliasMatches =
        catalog.findByName("?", "statements");
    REQUIRE(aliasMatches.size() == 1);
    CHECK(aliasMatches[0].name == "PRINT");

    std::vector<CompilerReferenceEntry> callAlias =
        catalog.findByName("_", "statements");
    REQUIRE(callAlias.size() == 1);
    CHECK(callAlias[0].name == "CALL");

    std::vector<CompilerReferenceEntry> cmt = catalog.findByName("cmd mtf", "");
    REQUIRE(cmt.size() == 1);
    CHECK(cmt[0].name == "MTF");
    CHECK(cmt[0].kind == "specialCommand");

    CHECK(catalog.findByName("SPC", "functions").size() >= 1);
    CHECK(catalog.findByName("does-not-exist", "").empty());
    CHECK(catalog.findByName("PRINT", "functions").empty());
    CHECK(catalog.findByName("", "statements").empty());
  }

  TEST_CASE("Catalog documents representative supported and rejected syntax") {
    CompilationHarness harness;
    CHECK(harness.compileSource(
              "reference_ok.bas",
              "10 SCREEN 2\n20 COLOR 15,4,4\n30 PSET (10,10),15\n"
              "40 PRINT LEFT$(\"MSX\",2)\n50 END\n").get() != nullptr);

    CompilationHarness eraseHarness;
    CHECK(eraseHarness.compileSource(
              "reference_erase.bas", "10 ERASE A\n20 END\n").get() == nullptr);

    CompilationHarness resumeHarness;
    CHECK(resumeHarness.compileSource(
              "reference_resume.bas", "10 RESUME\n20 END\n").get() == nullptr);

    CompilationHarness passwordHarness;
    CHECK(passwordHarness.compileSource(
              "reference_password.bas",
              "10 SET PASSWORD \"ABC\"\n20 END\n").get() == nullptr);
  }
}

// NOLINTEND
