#include "ui/settings_chrome.hpp"

#include "render/vector_icon_path.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  return std::isnan(value) ? value : std::fmax(value, 0.0f);
}

float positive(float value) noexcept {
  return value > 0.0f ? value : 0.0f;
}

float greater(float left, float right) noexcept {
  return left > right ? left : right;
}

CheckboxConstraints inset(CheckboxConstraints constraints, float amount) noexcept {
  return {{nonnegative(constraints.minimum.width + -amount),
           nonnegative(constraints.minimum.height + -amount)},
          {nonnegative(constraints.maximum.width + -amount),
           nonnegative(constraints.maximum.height + -amount)}};
}

input::Affine translated(input::Affine matrix, input::Point point) noexcept {
  matrix[4] += matrix[0] * point.x + matrix[2] * point.y;
  matrix[5] += matrix[1] * point.x + matrix[3] * point.y;
  return matrix;
}

bool released(const ButtonControl& control,
              input::InputGeneration generation) noexcept {
  return control.target.pointer.generation == generation &&
         (control.target.pointer.primary_released ||
          control.released_touches != 0);
}

bool visible(input::Point origin, CheckboxExtent extent,
             const std::optional<CheckboxClip>& clip) noexcept {
  return !clip ||
         !(clip->left > origin.x + extent.width ||
           clip->left + clip->width < origin.x ||
           clip->top > origin.y + extent.height ||
           clip->top + clip->height < origin.y);
}

// Extracted immutable geometry from the original close-control path. Native
// Canvas executes these curves; the candidate does not implement a stroker.
constexpr std::array<render::VectorIconPathCommand, 12> close_geometry{{
    {render::VectorIconPathVerb::move,
     {-0.3939339816570282f, -0.6060659885406494f}},
    {render::VectorIconPathVerb::line,
     {0.6060659885406494f, 0.3939339816570282f}},
    {render::VectorIconPathVerb::quadratic,
     {0.6499999165534973f, 0.4378679394721985f,
      0.6499999165534973f, 0.4999999403953552f}},
    {render::VectorIconPathVerb::quadratic,
     {0.6499999165534973f, 0.562131941318512f,
      0.6060659885406494f, 0.6060659885406494f}},
    {render::VectorIconPathVerb::quadratic,
     {0.562131941318512f, 0.6499999165534973f,
      0.4999999403953552f, 0.6499999165534973f}},
    {render::VectorIconPathVerb::quadratic,
     {0.4378679394721985f, 0.6499999165534973f,
      0.3939339816570282f, 0.6060659885406494f}},
    {render::VectorIconPathVerb::line,
     {-0.6060659885406494f, -0.3939339816570282f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.6499999165534973f, -0.4378679394721985f,
      -0.6499999165534973f, -0.4999999403953552f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.6499999165534973f, -0.562131941318512f,
      -0.6060659885406494f, -0.6060659885406494f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.562131941318512f, -0.6499999165534973f,
      -0.4999999403953552f, -0.6499999165534973f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.4378679394721985f, -0.6499999165534973f,
      -0.3939339816570282f, -0.6060659885406494f}},
    {render::VectorIconPathVerb::close, {}},
}};

}  // namespace

SettingsChromeMetrics measure_settings_chrome(
    const SettingsChromeInput& input) noexcept {
  SettingsChromeMetrics result;
  const auto inner = inset(input.constraints, 20.0f);
  const auto title = measure_checkbox_text(input.title);
  const float title_width =
      title.width > inner.minimum.width ? title.width : inner.minimum.width;
  const float side = input.touch_layout ? 50.0f : 25.0f;
  const float row_height = greater(side + 0.0f, positive(title.height));
  const float row_minimum_width = greater(
      nonnegative(inner.minimum.width + -8.0f) + 8.0f,
      positive(inner.minimum.width));
  const float row_preferred_width =
      greater(side + 8.0f, positive(title_width));
  const float row_maximum_width = greater(
      nonnegative(inner.maximum.width + -8.0f) + 8.0f,
      positive(inner.maximum.width));
  result.title_row = {
      {row_minimum_width + 20.0f, row_height + 20.0f},
      {row_preferred_width + 20.0f, row_height + 20.0f},
      {row_maximum_width + 20.0f, row_height + 20.0f}};
  result.title_constraints = inner;
  result.title = title;
  result.close_side = side;

  auto remaining = input.constraints;
  remaining.minimum.height =
      nonnegative(remaining.minimum.height - result.title_row.minimum.height);
  remaining.maximum.height =
      nonnegative(remaining.maximum.height - result.title_row.maximum.height);
  result.tabs_constraints = inset(remaining, 20.0f);
  result.tabs_row = {
      {remaining.minimum.width, 50.0f},
      {440.0f + 20.0f > remaining.minimum.width
           ? 440.0f + 20.0f : remaining.minimum.width, 50.0f},
      {remaining.maximum.width, 50.0f}};
  const auto stacked = [](CheckboxExtent first, CheckboxExtent second) {
    return CheckboxExtent{greater(first.width, second.width),
                          first.height + second.height + 5.0f};
  };
  result.size = {
      stacked(result.title_row.minimum, result.tabs_row.minimum),
      stacked(result.title_row.preferred, result.tabs_row.preferred),
      stacked(result.title_row.maximum, result.tabs_row.maximum)};
  const float first_width = result.title_row.minimum.width;
  const float first_left =
      result.size.minimum.width * 0.5f - first_width * 0.5f;
  result.title_origin = {
      first_left + 10.0f +
          (row_minimum_width * 0.5f - title.width * 0.5f),
      10.0f + (row_height * 0.5f - title.height * 0.5f)};
  result.close_origin = {
      first_left + 10.0f + 4.0f +
          (nonnegative(inner.minimum.width + -8.0f) - side),
      10.0f + (row_height * 0.5f - side * 0.5f)};
  result.tabs_origin = {
      result.size.minimum.width * 0.5f -
          result.tabs_row.minimum.width * 0.5f,
      result.title_row.minimum.height};
  result.tabs_backdrop = {remaining.minimum.width, 50.0f};
  result.first_tab_origin = {
      result.tabs_origin.x +
          (remaining.minimum.width * 0.5f - 460.0f * 0.5f) + 10.0f + 5.0f,
      result.tabs_origin.y + 10.0f};
  return result;
}

SettingsChrome::SettingsChrome(render::TextMeasurer& measurer) noexcept
    : measurer_(measurer) {
  close_.target.id = close_target_id;
  for (std::size_t index = 0; index < tabs_.size(); ++index) {
    tabs_[index].target.id = tab_target_ids[index];
    labels_[index].set_font_size(16.0f);
  }
}

void SettingsChrome::set_labels(
    std::string_view title, const std::array<std::string_view, 4>& tabs) {
  title_.set_text(title);
  for (std::size_t index = 0; index < labels_.size(); ++index)
    labels_[index].set_text(tabs[index]);
}

CheckboxTextMetrics SettingsChrome::text_metrics(
    render::MeasuredText& text) noexcept {
  return {measurer_.width(text), text.font_size(), 0.12f};
}

CheckboxSizeRange SettingsChrome::measure(CheckboxConstraints constraints,
                                        bool touch_layout) noexcept {
  metrics_ = measure_settings_chrome(
      {constraints, text_metrics(title_), touch_layout});
  return metrics_.size;
}

void SettingsChrome::set_selected_tab(SettingsTab tab) noexcept {
  selected_ = requested_ = tab;
}

void SettingsChrome::draw_text(render::CanvasCommands& commands,
                               std::uint32_t surface, input::Affine transform,
                               render::MeasuredText& text) noexcept {
  const auto bounds = measurer_.font_bounds(text.font_size());
  commands.save(surface);
  commands.set_transform(surface, transform);
  render_checkbox_text(
      commands, {},
      {.context = surface, .text = text.text(), .metrics = text_metrics(text),
       .font_bounds = CheckboxFontBounds{bounds.top, bounds.bottom}});
  commands.restore(surface);
}

void SettingsChrome::draw_close_icon(
    render::CanvasCommands& commands, std::uint32_t surface,
    input::Affine transform, float side) noexcept {
  if (!close_path_) {
    close_path_ = commands.create_path();
    render::append_vector_icon_path(commands, *close_path_, close_geometry);
  }
  transform = translated(transform, {side * 0.5f, side * 0.5f});
  for (std::size_t index = 0; index < 4; ++index)
    transform[index] *= side * 0.5f;
  commands.set_fill_color(surface, 204, 204, 204);
  commands.set_transform(surface, transform);
  commands.fill_path(surface, *close_path_, render::FillRule::nonzero);
  transform[0] = 0.0f - transform[0];
  transform[1] = 0.0f - transform[1];
  commands.set_transform(surface, transform);
  commands.fill_path(surface, *close_path_, render::FillRule::nonzero);
}

void SettingsChrome::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    const SettingsChromeView& view) noexcept {
  const auto& metrics = metrics_;
  const auto generation = registry.generation();
  const CheckboxExtent first_cull{
      std::min(metrics.title_row.minimum.width,
               metrics.title_constraints.minimum.width + 20.0f),
      std::min(metrics.title_row.minimum.height,
               metrics.title_constraints.minimum.height + 20.0f)};
  const float first_left =
      metrics.size.minimum.width * 0.5f -
      metrics.title_row.minimum.width * 0.5f;
  if (visible({first_left, 0.0f}, first_cull, view.clip)) {
    draw_text(commands, view.surface,
              translated(view.transform, metrics.title_origin), title_);
    const auto close_transform =
        translated(view.transform, metrics.close_origin);
    render_button(commands, registry, &close_,
                  {view.surface, close_transform, 0.0f, 0.0f,
                   metrics.close_side, metrics.close_side, 4.0f, 4.0f,
                   {187, 85, 85}, {}, view.interactive, false});
    if (view.interactive && released(close_, generation)) close_requested_ = true;
    draw_close_icon(commands, view.surface, close_transform, metrics.close_side);
  }
  const CheckboxExtent tabs_cull{
      std::min(metrics.tabs_row.minimum.width,
               metrics.tabs_constraints.minimum.width + 20.0f),
      std::min(metrics.tabs_row.minimum.height,
               metrics.tabs_constraints.minimum.height + 20.0f)};
  if (!visible(metrics.tabs_origin, tabs_cull, view.clip)) return;
  commands.set_transform(view.surface,
                         translated(view.transform, metrics.tabs_origin));
  commands.set_fill_color(view.surface, view.backdrop_color[0],
                          view.backdrop_color[1], view.backdrop_color[2]);
  commands.fill_rect(view.surface,
                     {0.0f, 0.0f, metrics.tabs_backdrop.width,
                      metrics.tabs_backdrop.height});
  float remaining_width = metrics.tabs_constraints.minimum.width;
  for (std::size_t index = 0; index < tabs_.size(); ++index) {
    const input::Point origin{
        metrics.first_tab_origin.x + static_cast<float>(index) * 110.0f,
        metrics.first_tab_origin.y};
    const CheckboxExtent cell_cull{
        std::min(110.0f, remaining_width),
        std::min(30.0f, metrics.tabs_constraints.minimum.height)};
    remaining_width = nonnegative(remaining_width + -110.0f);
    if (!visible({origin.x - 5.0f, origin.y}, cell_cull, view.clip)) continue;
    auto& tab = tabs_[index];
    if (view.interactive && released(tab, generation))
      requested_ = static_cast<SettingsTab>(index);
    const auto matrix = translated(view.transform, origin);
    render_button(commands, registry, &tab,
                  {view.surface, matrix, 0.0f, 0.0f, 100.0f, 30.0f,
                   4.0f, 4.0f, view.tab_color, {}, view.interactive,
                   selected_ == static_cast<SettingsTab>(index)});
    const auto label_extent = measure_checkbox_text(text_metrics(labels_[index]));
    draw_text(commands, view.surface,
              translated(matrix, {50.0f - label_extent.width * 0.5f,
                                  15.0f - label_extent.height * 0.5f}),
              labels_[index]);
  }
}

std::optional<SettingsTab> SettingsChrome::commit_tab_selection() noexcept {
  if (selected_ == requested_) return {};
  selected_ = requested_;
  return selected_;
}

bool SettingsChrome::take_close_request() noexcept {
  const bool result = close_requested_;
  close_requested_ = false;
  return result;
}

void SettingsChrome::release(
    render::CanvasCommands& commands, input::InputRegistry& registry) noexcept {
  registry.forget_target(close_.target);
  for (auto& tab : tabs_) registry.forget_target(tab.target);
  if (close_path_) commands.release_path(*close_path_);
  close_path_.reset();
}

bool close_settings_page(std::uint32_t& current_page,
                         std::uint32_t wrapper_page,
                         bool close_requested) noexcept {
  if (!close_requested || current_page != wrapper_page) return false;
  current_page = 0;
  return true;
}

}  // namespace florr::client::ui
