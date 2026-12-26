#ifndef PROJECT_CONTENT_HPP
#define PROJECT_CONTENT_HPP

#include <vector>

#include "calendar_config.hpp"
#include "date_category.hpp"
#include "date_entry.hpp"
#include "font_config.hpp"
#include "locale_config.hpp"
#include "page_setup_config.hpp"
#include "png_export_config.hpp"
#include "shape_configuration.hpp"
#include "title_config.hpp"

// Everything a project file holds, as one value.
struct ProjectContent {
  LocaleConfig locale;
  std::vector<DateCategory> date_categories;
  std::vector<DateEntry> date_entries;
  PageSetupConfig page_setup;
  FontConfig font;
  TitleConfig title;
  ShapeConfigSet shapes;
  CalendarConfig calendar;
  PngExportConfig png_export;

  friend bool operator==(const ProjectContent&,
                         const ProjectContent&) = default;
};

#endif  // PROJECT_CONTENT_HPP
