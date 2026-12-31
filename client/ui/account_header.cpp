#include "ui/account_header.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

input::Affine translated(input::Affine matrix, input::Point point) noexcept {
  matrix[4] += matrix[0] * point.x + matrix[2] * point.y;
  matrix[5] += matrix[1] * point.x + matrix[3] * point.y;
  return matrix;
}

float nonnegative(float value) noexcept {
  return std::isnan(value) ? value : value > 0.0f ? value : 0.0f;
}

}  // namespace

AccountHeader::AccountHeader(render::TextMeasurer& measurer, ButtonControl& close,
                             std::string_view title)
    : measurer_(measurer), close_(close), title_(title, 24.0f) {}

CheckboxTextMetrics AccountHeader::text_metrics() noexcept {
  return {measurer_.width(title_), title_.font_size(), 0.12f};
}

const AccountHeaderMetrics& AccountHeader::measure(
    CheckboxConstraints constraints, bool touch_layout) noexcept {
  if (!metrics_)
    metrics_ = measure_account_header(constraints, text_metrics(), touch_layout);
  return *metrics_;
}

void AccountHeader::render(render::CanvasCommands& commands,
                           input::InputRegistry& registry,
                           const AccountHeaderView& view,
                           std::uint32_t& current_page) {
  const auto& metrics = measure(view.constraints, view.touch_layout);
  const auto inner = translated(view.transform, {10.0f, 10.0f});
  const auto row = metrics.row.minimum;
  const auto text = text_metrics();
  const auto extent = measure_checkbox_text(text);
  const float available_width =
      nonnegative(view.constraints.minimum.width + -20.0f);
  auto title_transform = translated(
      inner, {row.width * 0.5f - metrics.title.minimum.width * 0.5f,
              row.height * 0.5f - metrics.title.minimum.height * 0.5f});
  title_transform = translated(
      title_transform, {available_width * 0.5f - extent.width * 0.5f, 0.0f});
  const auto bounds = measurer_.font_bounds(title_.font_size());
  commands.save(view.surface);
  commands.set_transform(view.surface, title_transform);
  render_checkbox_text(
      commands, {},
      {.context = view.surface, .text = title_.text(), .metrics = text,
       .font_bounds = CheckboxFontBounds{bounds.top, bounds.bottom}});
  commands.restore(view.surface);

  const float side = view.touch_layout ? 50.0f : 25.0f;
  auto close_transform = translated(
      inner, {row.width * 0.5f - metrics.close.minimum.width * 0.5f,
              row.height * 0.5f - metrics.close.minimum.height * 0.5f});
  close_transform = translated(close_transform, {4.0f, 0.0f});
  close_transform = translated(
      close_transform, {nonnegative(available_width + -8.0f) - side, 0.0f});
  render_button(commands, registry, &close_,
                {view.surface, close_transform, 0.0f, 0.0f, side, side,
                 4.0f, 4.0f, {187, 85, 85}, {}, view.interactive, false});
  close_icon_.draw(commands, view.surface, close_transform, side);
  if (close_.target.pointer.generation == registry.generation() &&
      (close_.target.pointer.primary_released ||
       close_.released_touch_count() != 0) &&
      current_page == 2)
    current_page = 0;
}

void AccountHeader::release(render::CanvasCommands& commands,
                            input::InputRegistry& registry) noexcept {
  registry.forget_target(close_.target);
  close_icon_.release(commands);
}

}  // namespace florr::client::ui
