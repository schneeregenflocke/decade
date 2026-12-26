#include "grid_sections.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../../domain/band_part.hpp"
#include "../../domain/calendar_config.hpp"
#include "../../domain/calendar_metrics.hpp"
#include "../../domain/calendar_sizing.hpp"
#include "../../domain/calendar_view.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/locale_format.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/timeline_projection.hpp"
#include "calendar_scene_nodes.hpp"
#include "graphics/font.hpp"
#include "graphics/rect.hpp"
#include "section_context.hpp"
#include "timeline_geometry.hpp"

namespace calendar_sections {

namespace {

constexpr int kDaysPerWeek = 7;
constexpr float kLabelShareMax = 0.9F;

// The month names one column stands for: under a quarter per row the first one
// holds "Jan / Apr / Jul / Oct", under two years per row January comes twice.
std::vector<std::string> MonthColumnLabels(
    const std::vector<std::string>& month_names, std::size_t column_count) {
  std::vector<std::string> labels(column_count);
  for (std::size_t index = 0;
       index < std::max(column_count, month_names.size()); ++index) {
    std::string& label = labels.at(index % column_count);
    if (!label.empty()) {
      label += " / ";
    }
    label += month_names.at(index % month_names.size());
  }
  return labels;
}

// One per column; every row shares them.
std::vector<std::string> ColumnLabels(const SectionContext& ctx) {
  if (const auto months = ctx.projection.MonthsPerRow()) {
    return MonthColumnLabels(ctx.locale_formatter.MonthNames(),
                             static_cast<std::size_t>(*months));
  }
  std::vector<std::string> years;
  for (const DatePeriod& year :
       SplitAtYearBoundaries(ctx.projection.RowPeriod(0))) {
    years.push_back(ctx.locale_formatter.FormatYears(year));
  }
  return years;
}

std::string RowLabel(const SectionContext& ctx, std::size_t row) {
  const DatePeriod period = ctx.projection.RowPeriod(row);
  switch (ctx.calendar_config.View()) {
    case CalendarView::kQuarterPerRow:
      return ctx.locale_formatter.FormatQuarter(period.Begin());
    case CalendarView::kHalfYearPerRow:
      return ctx.locale_formatter.FormatMonths(period);
    case CalendarView::kYearPerRow:
    case CalendarView::kTwoYearsPerRow:
    case CalendarView::kAllYearsInOneRow:
      return ctx.locale_formatter.FormatYears(period);
  }
  return {};
}

std::vector<RectF> EqualColumns(const RectF& area, std::size_t count) {
  std::vector<RectF> columns(count, area);
  const float width = area.Width() / static_cast<float>(count);
  for (std::size_t index = 0; index < count; ++index) {
    const float left = area.Left() + (width * static_cast<float>(index));
    columns[index].SetLeft(left);
    columns[index].SetRight(left + width);
  }
  return columns;
}

// Labels carry the application-wide size while their frames follow the page:
// they label the page, not a cell. They shrink alone where the widest would run
// out of its frame, as the months of a half-year do. A fixed axis sizes the
// frames across it, so there the labels fit their frame instead. All of them
// share one size.
float LabelSize(const SectionContext& ctx, bool fitted_to_frame,
                const RectF& frame, const std::vector<std::string>& labels) {
  const float chosen_size = ctx.font_config.SizeMillimetres();
  if (labels.empty()) {
    return chosen_size;
  }
  const auto size_filling = [&](float share) {
    return detail::CommonTextSize(
        ctx, frame, labels,
        Font::TextScale{.height_ratio = share, .width_ratio = share});
  };
  return fitted_to_frame ? size_filling(detail::kFontScaleMax)
                         : std::min(chosen_size, size_filling(kLabelShareMax));
}

}  // namespace

CalendarMetrics::TextSizes BuildCalendarLabels(const SectionContext& ctx) {
  const CalendarSizing& sizing = ctx.calendar_config.Sizing();
  const auto config = ctx.shape_config.GetShapeConfiguration(
      ShapeConfigSet::kCalendarLabelsKey);

  const std::vector<std::string> column_labels = ColumnLabels(ctx);
  const std::vector<RectF> x_label_frames =
      EqualColumns(ctx.layout.XLabelsArea(), column_labels.size());
  const float column_label_size = LabelSize(
      ctx, sizing.FixesHeight(),
      x_label_frames.empty() ? RectF() : x_label_frames.front(), column_labels);
  auto column_label_texts = detail::TextPool(ctx, ctx.nodes.column_label_texts);
  for (std::size_t index = 0; index < column_labels.size(); ++index) {
    detail::SetCenteredText(ctx, column_label_texts, column_labels[index],
                            column_labels[index],
                            x_label_frames[index].Center(), column_label_size);
  }
  detail::FillRectangles(ctx.nodes.column_labels, x_label_frames, config);

  const std::size_t row_count = ctx.projection.RowCount();
  std::vector<std::string> row_labels(row_count);
  std::vector<RectF> y_label_frames(row_count);
  for (std::size_t row = 0; row < row_count; ++row) {
    row_labels.at(row) = RowLabel(ctx, row);
    RectF& frame = y_label_frames.at(row);
    frame = ctx.layout.GetRowArea(row);
    frame.SetLeft(ctx.layout.YLabelsArea().Left());
    frame.SetRight(ctx.layout.YLabelsArea().Right());
  }
  const float row_label_size = LabelSize(
      ctx, sizing.FixesWidth(),
      y_label_frames.empty() ? RectF() : y_label_frames.front(), row_labels);
  auto row_label_texts = detail::TextPool(ctx, ctx.nodes.row_label_texts);
  for (std::size_t row = 0; row < row_count; ++row) {
    detail::SetCenteredText(ctx, row_label_texts, row_labels.at(row),
                            row_labels.at(row), y_label_frames.at(row).Center(),
                            row_label_size);
  }
  detail::FillRectangles(ctx.nodes.row_labels, y_label_frames, config);

  return {.row_labels = row_label_size, .column_labels = column_label_size};
}

void BuildYears(const SectionContext& ctx) {
  std::vector<RectF> year_cells;
  for (const DatePeriod& year :
       SplitAtYearBoundaries(ctx.calendar_config.Period())) {
    for (const DatePeriod& piece : ctx.projection.SplitAtRowBoundaries(year)) {
      year_cells.push_back(timeline_geometry::PeriodArea(
          ctx.layout, ctx.projection, piece, BandPart::kDayStrip));
    }
  }

  detail::FillRectangles(
      ctx.nodes.year_cells, year_cells,
      ctx.shape_config.GetShapeConfiguration(ShapeConfigSet::kYearsShapesKey));
}

void BuildMonths(const SectionContext& ctx) {
  const DatePeriod& span = ctx.calendar_config.Period();
  std::vector<RectF> month_cells;
  for (Date month = span.Begin(); month < span.End();
       month = month.AddMonths(1)) {
    month_cells.push_back(timeline_geometry::PeriodArea(
        ctx.layout, ctx.projection, DatePeriod(month, month.AddMonths(1)),
        BandPart::kDayStrip));
  }

  detail::FillRectangles(
      ctx.nodes.month_cells, month_cells,
      ctx.shape_config.GetShapeConfiguration(ShapeConfigSet::kMonthsShapesKey));
}

// Row by row rather than through PeriodArea: a weekday that steps on its own
// spares every day of the span a trip through the calendar backend. Under
// year columns a day is too narrow to draw, so the months are the finest cell.
void BuildDays(const SectionContext& ctx) {
  std::vector<RectF> day_cells;
  std::vector<RectF> sunday_cells;

  const std::size_t drawn_rows = ctx.projection.Columns() == ColumnUnit::kMonth
                                     ? ctx.projection.RowCount()
                                     : 0;
  for (std::size_t row = 0; row < drawn_rows; ++row) {
    const DatePeriod row_period = ctx.projection.RowPeriod(row);
    const RectF row_area = ctx.layout.GetPartArea(row, BandPart::kDayStrip);
    const auto first_weekday =
        static_cast<std::int64_t>(row_period.Begin().DayOfWeek());

    for (std::int64_t day = 0; day < row_period.LengthDays(); ++day) {
      RectF day_cell = row_area;
      day_cell.SetLeft(row_area.Left() +
                       (static_cast<float>(day) * ctx.layout.DayWidth()));
      day_cell.SetRight(day_cell.Left() + ctx.layout.DayWidth());
      const bool is_sunday = (first_weekday + day) % kDaysPerWeek ==
                             static_cast<std::int64_t>(Weekday::kSunday);
      (is_sunday ? sunday_cells : day_cells).push_back(day_cell);
    }
  }

  detail::FillRectangles(
      ctx.nodes.day_cells, day_cells,
      ctx.shape_config.GetShapeConfiguration(ShapeConfigSet::kDayShapesKey));
  detail::FillRectangles(
      ctx.nodes.sunday_cells, sunday_cells,
      ctx.shape_config.GetShapeConfiguration(ShapeConfigSet::kSundayShapesKey));
}

}  // namespace calendar_sections
