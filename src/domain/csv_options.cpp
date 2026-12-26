#include "csv_options.hpp"

#include <string>
#include <utility>

const std::string& CsvOptions::LocaleName() const { return locale_name_; }

void CsvOptions::SetLocaleName(std::string locale_name) {
  locale_name_ = std::move(locale_name);
}

bool CsvOptions::TitleFromFileName() const { return title_from_file_name_; }

void CsvOptions::SetTitleFromFileName(bool title_from_file_name) {
  title_from_file_name_ = title_from_file_name;
}
