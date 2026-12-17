/***
 * @file build_options_reader.h
 * @brief Build options reader facade class header
 * @author Amaury Carvalho (2026)
 */

#ifndef BUILD_OPTIONS_READER_H
#define BUILD_OPTIONS_READER_H

#include "build_options.h"
#include "cliparser.h"

class BuildOptionsSetup : public BuildOptions {
 private:
  CommandLineParser parser;
  bool compileOptionSpecified;
  void setupParser();
  void markCompileOption();

 public:
  BuildOptionsSetup();
  BuildOptionsSetup(string filename);

  //! @brief Parse CLI
  bool parse(int argc, char* argv[]);

  //! @brief Report options incompatible with --mcp
  bool hasMcpIncompatibleOptions() const;
};

#endif  // BUILD_OPTIONS_READER_H
