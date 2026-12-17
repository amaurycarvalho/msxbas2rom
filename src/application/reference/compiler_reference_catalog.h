#ifndef COMPILER_REFERENCE_CATALOG_H_INCLUDED
#define COMPILER_REFERENCE_CATALOG_H_INCLUDED

#include <string>
#include <vector>

struct CompilerReferenceEntry {
  std::string name;
  std::string kind;
  std::string category;
  std::string purpose;
  std::string syntax;
  std::vector<std::string> parameters;
  std::vector<std::string> aliases;
  std::vector<std::string> notes;
  std::string support;
};

struct CompilerReferenceSection {
  std::string id;
  std::string title;
  std::string summary;
  std::string content;
  std::vector<CompilerReferenceEntry> entries;
};

struct CompilerReferenceQueryResult {
  std::string sectionId;
  std::string title;
  std::string summary;
  std::string content;
  std::vector<CompilerReferenceEntry> entries;
};

class CompilerReferenceCatalog {
 public:
  CompilerReferenceCatalog();

  const std::vector<CompilerReferenceSection>& sections() const;
  const std::vector<CompilerReferenceEntry>& entries() const;
  const CompilerReferenceSection* findSection(const std::string& id) const;
  std::vector<CompilerReferenceEntry> entriesForSection(
      const std::string& sectionId) const;
  std::vector<CompilerReferenceEntry> findByName(
      const std::string& name, const std::string& sectionId) const;
  size_t countByKind(const std::string& kind) const;

 private:
  std::vector<CompilerReferenceEntry> catalogEntries;
  std::vector<CompilerReferenceSection> catalogSections;
};

std::string normalizeCompilerReferenceName(const std::string& name);

#endif  // COMPILER_REFERENCE_CATALOG_H_INCLUDED
