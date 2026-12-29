#include "browser/home_nickname_prompt.hpp"

#include "render/vector_icon_path.hpp"
#include "ui/ready_icon_paths.hpp"

#include <algorithm>

namespace florr::client::browser {
namespace {

constexpr float outline_ratio = 0.12f;
constexpr float input_width = 355.0f;
constexpr float input_height = 50.0f;
constexpr float row_width = 565.0f;

input::Affine translated(input::Affine matrix, input::Point point) noexcept {
  matrix[4] += matrix[0] * point.x + matrix[2] * point.y;
  matrix[5] += matrix[1] * point.x + matrix[3] * point.y;
  return matrix;
}

float centered(float parent, float child) noexcept {
  return parent * 0.5f - child * 0.5f;
}

}  // namespace

HomeNicknamePrompt::HomeNicknamePrompt(
    render::TextMeasurer& measurer,
    core::LocalizationCatalog& catalog) noexcept
    : measurer_(measurer), catalog_(catalog) {
  button_.target.id = {0x4e414d45u};
  assign_label(title_, {});
  assign_label(button_label_, {});
  for (auto& label : rules_) assign_label(label, {});
  assign_label(error_, {});
}

void HomeNicknamePrompt::assign_label(Label& label, std::string_view value) {
  if (!label.document.lines().empty() &&
      label.document.line(0).runs().front().text() == value) return;
  const std::array atoms{ui::TextAtom{
      value, {label.font_size, label.fill, outline_ratio, {0, 0, 0}}}};
  label.document = ui::make_single_line_text_document(atoms);
}

void HomeNicknamePrompt::refresh_labels() noexcept {
  const auto title = catalog_.translate("UI/Title/Name/Title");
  if (title.ok()) assign_label(title_, title.text);
  const auto button = catalog_.translate("UI/Title/Name/Button");
  if (button.ok()) assign_label(button_label_, button.text);
  const std::array<net::TranslationArgument, 3> first_arguments{
      std::int32_t{3}, std::int32_t{13}, std::string{"_-"}};
  const auto first =
      catalog_.translate("UI/Title/Name/Rules1", first_arguments);
  if (first.ok()) assign_label(rules_[0], first.text);
  const std::array<net::TranslationArgument, 1> second_arguments{
      std::int32_t{3}};
  const auto second =
      catalog_.translate("UI/Title/Name/Rules2", second_arguments);
  if (second.ok()) assign_label(rules_[1], second.text);
  const std::array<net::TranslationArgument, 1> third_arguments{
      std::string{"_-"}};
  const auto third =
      catalog_.translate("UI/Title/Name/Rules3", third_arguments);
  if (third.ok()) assign_label(rules_[2], third.text);
  const auto fourth = catalog_.translate("UI/Title/Name/Rules4");
  if (fourth.ok()) assign_label(rules_[3], fourth.text);
}

void HomeNicknamePrompt::set_input(std::string_view value) {
  if (input_ == value) return;
  input_ = value;
  rejection_ = core::validate_nickname(input_);
}

void HomeNicknamePrompt::set_error(std::string_view value) {
  assign_label(error_, value);
}

void HomeNicknamePrompt::set_touch_state(
    std::uint32_t active, std::uint32_t completed) noexcept {
  button_.active_touches = active;
  button_.released_touches = completed;
}

ui::CheckboxExtent HomeNicknamePrompt::measure_label(
    const Label& label) noexcept {
  return ui::measure_checkbox_text(
      {label.document.measure(measurer_).width, label.font_size, outline_ratio});
}

ui::CheckboxSizeRange HomeNicknamePrompt::measure(
    ui::CheckboxConstraints constraints) noexcept {
  (void)constraints;
  metrics_.title = measure_label(title_);
  metrics_.button = measure_label(button_label_);
  metrics_.button.width += 50.0f;
  metrics_.button.height = input_height;
  float width = std::max(row_width, metrics_.title.width);
  for (std::size_t index = 0; index < rules_.size(); ++index) {
    metrics_.rules[index] = measure_label(rules_[index]);
    width = std::max(width, metrics_.rules[index].width);
  }
  metrics_.error = measure_label(error_);
  width = std::max(width, metrics_.error.width);

  float height = metrics_.title.height + 0.0f + 2.0f;
  placement_.title = {centered(width, metrics_.title.width), 0.0f};
  const float row_x = centered(width, row_width);
  placement_.input = {row_x + 50.0f, height};
  placement_.button = {row_x + 420.0f, height};
  height = height + input_height + 4.0f;
  for (std::size_t index = 0; index < rules_.size(); ++index) {
    placement_.rules[index] = {
        centered(width, metrics_.rules[index].width), height};
    height += metrics_.rules[index].height;
  }
  height += 4.0f;
  placement_.error = {centered(width, metrics_.error.width), height};
  height += metrics_.error.height;
  const ui::CheckboxExtent extent{width, height};
  metrics_.size = {extent, extent, extent};
  return metrics_.size;
}

void HomeNicknamePrompt::render_label(
    render::CanvasCommands& commands, std::uint32_t surface,
    const Label& label, input::Affine transform, input::Point origin) noexcept {
  const auto raw_width = label.document.measure(measurer_).width;
  const auto extent = measure_label(label);
  // TextDocument's origin is the raw run origin; the stack allocates its outline.
  origin.x += (extent.width - raw_width) * 0.5f;
  ui::render_text_document(commands, measurer_, label.document,
                           {.context = surface, .transform = transform,
                            .origin = origin});
}

void HomeNicknamePrompt::render_input(
    render::CanvasCommands& commands, std::uint32_t surface,
    input::Affine transform, bool enabled) noexcept {
  transform = translated(transform, placement_.input);
  commands.save(surface);
  commands.set_transform(surface, transform);
  commands.set_fill_color(surface, 238, 238, 238);
  commands.fill_rect(surface, {0.0f, 0.0f, input_width, input_height});
  commands.set_stroke_color(surface, 0, 0, 0);
  commands.set_line_width(surface, 5.0f);
  commands.stroke_rect(surface, {0.0f, 0.0f, input_width, input_height});
  commands.begin_path(surface);
  commands.restore(surface);

  const auto region = input::rectangle(transform, 5.0f, 5.0f, 345.0f, 40.0f);
  float left = region[0].x, right = region[0].x;
  float top = region[0].y, bottom = region[0].y;
  for (const auto point : region) {
    left = std::min(left, point.x);
    right = std::max(right, point.x);
    top = std::min(top, point.y);
    bottom = std::max(bottom, point.y);
  }
  const float width = right - left;
  const float font_size = 32.0f * (width / 345.0f);
  native_placement_ = {
      left, top, width, bottom - top, font_size,
      static_cast<double>(font_size) * 0.24, {0, 0, 0},
      static_cast<std::uint32_t>(core::nickname_maximum_bytes),
      enabled, request_focus_};
  if (native_input_.place)
    native_input_.place(native_input_.context, native_placement_, input_);
}

void HomeNicknamePrompt::render_arrow(
    render::CanvasCommands& commands, std::uint32_t surface,
    input::Affine transform, ui::ButtonColor color) noexcept {
  transform = translated(
      transform, {metrics_.button.width - input_height * 0.5f,
                  input_height * 0.5f});
  for (std::size_t index = 0; index < 4; ++index)
    transform[index] *= input_height * 0.25f;
  commands.save(surface);
  commands.set_transform(surface, transform);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.set_fill_color(surface, color[0], color[1], color[2]);
  constexpr std::array resources{
      ui::ReadyIconPath::arrow, ui::ReadyIconPath::arrow_outline};
  for (std::size_t index = 0; index < resources.size(); ++index) {
    auto& path = arrow_paths_[index];
    const auto geometry = ui::ready_icon_path(resources[index]);
    if (!path.emitted) {
      path.id = commands.create_path();
      render::append_vector_icon_path(commands, path.id, geometry.commands);
      path.emitted = true;
    }
    commands.fill_path(surface, path.id, geometry.fill_rule);
  }
  commands.begin_path(surface);
  commands.restore(surface);
}

bool HomeNicknamePrompt::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform, bool enabled) noexcept {
  rendered_ = true;
  commands.save(surface);
  render_label(commands, surface, title_, transform, placement_.title);
  render_input(commands, surface, transform, enabled);
  const bool interactive = enabled;
  const ui::ButtonColor color = valid() ? ui::ButtonColor{90, 159, 219}
                                        : ui::ButtonColor{119, 119, 119};
  button_.interaction_registered = false;
  const auto button_transform = translated(transform, placement_.button);
  ui::render_button(
      commands, registry, &button_,
      {surface, button_transform, 0.0f, 0.0f, metrics_.button.width,
       input_height, 6.0f, 6.0f, color, {}, interactive, active_});
  const float text_y = static_cast<float>(
      static_cast<double>(input_height * 0.5f) +
      static_cast<double>(static_cast<float>(
          static_cast<double>(button_label_.font_size) * -1.4)) * 0.5);
  render_label(commands, surface, button_label_, button_transform,
               {static_cast<float>(static_cast<double>(input_height) * 0.22),
                text_y});
  render_arrow(commands, surface, button_transform,
               ui::button_colors(color, &button_, registry.generation(), active_)
                   .border);
  for (std::size_t index = 0; index < rules_.size(); ++index)
    render_label(commands, surface, rules_[index], transform,
                 placement_.rules[index]);
  render_label(commands, surface, error_, transform, placement_.error);
  commands.restore(surface);
  return interactive && valid() &&
         button_.target.pointer.generation == registry.generation() &&
         (button_.target.pointer.primary_released ||
          button_.released_touches != 0);
}

void HomeNicknamePrompt::release(render::CanvasCommands& commands) noexcept {
  for (auto& path : arrow_paths_) {
    if (path.emitted) commands.release_path(path.id);
    path = {};
  }
}

}  // namespace florr::client::browser
