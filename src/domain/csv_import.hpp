#ifndef CSV_IMPORT_HPP
#define CSV_IMPORT_HPP

#include <string>
#include <vector>

#include "date_entry.hpp"

struct CsvWarning {
  // Counted from 1, blank rows included.
  int row;
  // Display-ready: what is wrong, and what became of the row.
  std::string text;
};

struct CsvDateEntries {
  std::vector<DateEntry> entries;
  std::vector<CsvWarning> warnings;
};

// A file that got read and waits for its transfer into the project.
struct PendingCsvImport {
  std::string file_path;
  CsvDateEntries content;
};

#endif  // CSV_IMPORT_HPP
