#ifndef CSV_OPTIONS_HPP
#define CSV_OPTIONS_HPP

#include <string>

// How the CSV files get read and written. The options belong to the session,
// not to the project file.
class CsvOptions {
 public:
  // The locale the files write their dates in; empty for the project's.
  [[nodiscard]] const std::string& LocaleName() const;
  void SetLocaleName(std::string locale_name);

  // Whether an import names the calendar after its file.
  [[nodiscard]] bool TitleFromFileName() const;
  void SetTitleFromFileName(bool title_from_file_name);

 private:
  std::string locale_name_;
  bool title_from_file_name_{true};
};
#endif  // CSV_OPTIONS_HPP
