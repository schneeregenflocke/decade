#include "csv_options.hpp"

bool CsvOptions::TitleFromFileName() const { return title_from_file_name_; }

void CsvOptions::SetTitleFromFileName(bool title_from_file_name) {
  title_from_file_name_ = title_from_file_name;
}
