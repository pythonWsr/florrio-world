#include "browser/home_passkey_prompt.hpp"

#include "ui/login_icon_paths.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace florr::client::browser {
namespace {

constexpr float kOutlineRatio = 0.12f;
constexpr ui::ButtonColor kDisabled{119, 119, 119};

input::Affine translated(const input::Affine& matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f;
  const float zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + a * 0.0f + c, zero_y + b * 0.0f + d,
          left + a * x + c * y, top + b * x + d * y};
}

input::Affine scaled(const input::Affine& matrix, float scale) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f;
  const float zero_y = top * 0.0f;
  return {zero_x + a * scale + c * 0.0f,
          zero_y + b * scale + d * 0.0f,
          zero_x + a * 0.0f + c * scale,
          zero_y + b * 0.0f + d * scale,
          left + a * 0.0f + c * 0.0f,
          top + b * 0.0f + d * 0.0f};
}

bool visible(const HomePasskeyPromptCell& cell,
             std::optional<ui::CheckboxClip> clip) noexcept {
  if (!clip) return true;
  const float width = cell.extent.width < cell.constraints.minimum.width
                          ? cell.constraints.minimum.width
                          : cell.extent.width;
  const float height = cell.extent.height < cell.constraints.minimum.height
                           ? cell.constraints.minimum.height
                           : cell.extent.height;
  return !(clip->left > cell.origin.x + width ||
           clip->left + clip->width < cell.origin.x ||
           clip->top > cell.origin.y + height ||
           clip->top + clip->height < cell.origin.y);
}

bool released(const ui::ButtonControl& control,
              input::InputGeneration generation) noexcept {
  return control.target.pointer.generation == generation &&
         (control.target.pointer.primary_released ||
          control.released_touch_count() != 0);
}

void assign_text(render::MeasuredText& target, std::string_view value) {
  if (target.text() != value) target.set_text(value);
}

void consume_height(ui::CheckboxConstraints& limits, float height) noexcept {
  limits.minimum.height = std::max(limits.minimum.height - height, 0.0f);
  limits.maximum.height = std::max(limits.maximum.height - height, 0.0f);
}

}  // namespace

HomePasskeyPromptScene::HomePasskeyPromptScene(
    render::TextMeasurer& measurer,
    core::LocalizationCatalog& catalog) noexcept
    : measurer_(measurer),
      catalog_(catalog),
      passkey_(ui::login_icon_path(ui::LoginIconPath::passkey)) {
  primary_.target.id = primary_target_id;
  skip_.target.id = skip_target_id;
}

void HomePasskeyPromptScene::rebuild_document(
    ui::TextDocument& document, std::string_view text,
    ui::CheckboxColor color) noexcept {
  document = {};
  bool first = true;
  for (;;) {
    const auto newline = text.find("<n/>");
    const ui::TextAtom atom{text.substr(0, newline),
                            {14.0f, color, kOutlineRatio, {0, 0, 0}}};
    auto& line = document.append_line(std::span{&atom, 1});
    line.set_horizontal_alignment(ui::TextHorizontalAlignment::center);
    line.set_minimum_height(first ? 0.0f : 12.0f);
    first = false;
    if (newline == std::string_view::npos) break;
    text.remove_prefix(newline + 4);
  }
}

void HomePasskeyPromptScene::refresh_labels() noexcept {
  const auto refresh = [&](render::MeasuredText& text, std::string_view key) {
    const auto translated_text = catalog_.translate(key);
    if (translated_text.ok()) assign_text(text, translated_text.text);
  };
  refresh(title_, "UI/Login/PasskeyRequired/Title");
  refresh(primary_label_, "UI/Login/LinkPasskey");
  refresh(linked_label_, "UI/Login/Linked");
  refresh(skip_plain_, "UI/Login/PasskeyRequired/Skip");
  const std::array<net::TranslationArgument, 1> ten{std::int32_t{10}};
  const auto skip_ten = catalog_.translate("UI/Login/PasskeyRequired/SkipN", ten);
  if (skip_ten.ok()) assign_text(skip_ten_, skip_ten.text);
  const auto info = catalog_.translate("UI/Login/PasskeyRequired/Info");
  if (info.ok()) rebuild_document(info_, info.text, {255, 255, 255});
  const auto warning = catalog_.translate("UI/Login/PasskeyRequired/Warning");
  if (warning.ok()) {
    std::string_view text = warning.text;
    constexpr std::string_view prefix = "<c val=\"";
    if (text.starts_with(prefix)) {
      const auto end = text.find("\">", prefix.size());
      if (end != std::string_view::npos && text.ends_with("</c>")) {
        text.remove_prefix(end + 2);
        text.remove_suffix(4);
      }
    }
    rebuild_document(warning_, text, {255, 51, 51});
  }
  skip_width_ = std::max(
      ui::measure_checkbox_text(text_metrics(skip_plain_)).width,
      ui::measure_checkbox_text(text_metrics(skip_ten_)).width) + 10.0f;
  measured_ = false;
}

void HomePasskeyPromptScene::set_provider_button_width(float width) noexcept {
  if (provider_width_ == width) return;
  provider_width_ = width;
  measured_ = false;
}

void HomePasskeyPromptScene::reset_session() noexcept {
  session_.skipped = false;
  session_.timer_started = false;
}

ui::CheckboxTextMetrics HomePasskeyPromptScene::text_metrics(
    render::MeasuredText& text) noexcept {
  return {measurer_.width(text), text.font_size(), kOutlineRatio};
}

ui::CheckboxSizeRange HomePasskeyPromptScene::measure(
    ui::CheckboxConstraints constraints) noexcept {
  const auto title = ui::measure_checkbox_text(text_metrics(title_));
  const auto info = info_.measure(measurer_);
  const auto warning = warning_.measure(measurer_);
  const ui::CheckboxExtent primary{provider_width_ + 10.0f, 45.0f};
  const ui::CheckboxExtent skip{skip_width_ + 10.0f, 37.0f};
  float height = primary.height + title.height + 0.0f + 6.0f + 6.0f +
                 info.height + 6.0f + warning.height + 15.0f + skip.height;
  float width = title.width > 0.0f ? title.width : 0.0f;
  width = std::max(std::max(width, primary.width), 0.0f);
  width = std::max(std::max(width, info.width), 0.0f);
  width = std::max(std::max(width, warning.width), 0.0f);
  width = std::max(width, skip.width);
  const ui::CheckboxExtent extent{width, height};
  metrics_ = {};
  metrics_.size = {extent, extent, extent};
  float top{};
  const auto place = [&](HomePasskeyPromptCell& cell,
                         ui::CheckboxExtent child) {
    cell = {constraints, child,
            {width * 0.5f - child.width * 0.5f, top}};
    top += child.height;
    consume_height(constraints, child.height);
  };
  place(metrics_.title, title);
  top += 6.0f;
  consume_height(constraints, 6.0f);
  place(metrics_.primary, primary);
  top += 6.0f;
  consume_height(constraints, 6.0f);
  place(metrics_.info, {info.width, info.height});
  top += 6.0f;
  consume_height(constraints, 6.0f);
  place(metrics_.warning, {warning.width, warning.height});
  top += 15.0f;
  consume_height(constraints, 15.0f);
  place(metrics_.skip, skip);
  measured_ = true;
  return metrics_.size;
}

bool HomePasskeyPromptScene::primary_interactive() const noexcept {
  return !(state_.account_present && state_.profile_suppresses_prompt) &&
         state_.operation != PasskeyLinkOperation::link_passkey;
}

void HomePasskeyPromptScene::render_text(
    render::CanvasCommands& commands, std::uint32_t surface,
    render::MeasuredText& text, input::Affine transform,
    input::Point origin) noexcept {
  const auto bounds = measurer_.font_bounds(text.font_size());
  commands.save(surface);
  commands.set_transform(surface, translated(transform, origin.x, origin.y));
  ui::render_checkbox_text(
      commands, {},
      {.context = surface,
       .text = text.text(),
       .metrics = text_metrics(text),
       .font_bounds = ui::CheckboxFontBounds{bounds.top, bounds.bottom}});
  commands.restore(surface);
}

void HomePasskeyPromptScene::render_primary(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform) noexcept {
  const auto origin = metrics_.primary.origin;
  transform = translated(transform, origin.x, origin.y);
  transform = translated(transform, 5.0f, 5.0f);
  const bool interactive = primary_interactive();
  ui::render_button(commands, registry, &primary_,
                    {surface, transform, 0.0f, 0.0f, provider_width_, 35.0f,
                     3.0f, 3.0f,
                     interactive ? ui::ButtonColor{255, 231, 99} : kDisabled,
                     {}, interactive, false});
  commands.save(surface);
  commands.set_fill_color(surface, 255, 255, 255);
  auto icon = translated(transform, 20.5f, 17.5f);
  icon = scaled(icon, static_cast<float>(
                          static_cast<double>(std::min(35.0f, provider_width_)) *
                          0.6));
  render::VectorIconDrawContext context{
      .surface = surface,
      .local = translated(scaled(icon, 1.0f / 512.0f), -256.0f, -256.0f),
      .matrix_dirty = true};
  passkey_.draw(commands, context);
  commands.begin_path(surface);
  commands.restore(surface);
  auto& label = state_.account_present && state_.profile_suppresses_prompt
                    ? linked_label_ : primary_label_;
  const auto text_extent = ui::measure_checkbox_text(text_metrics(label));
  const float text_x = static_cast<float>(
      static_cast<double>((provider_width_ + 35.0f) * 0.5f) -
      static_cast<double>(text_extent.width) * 0.5);
  const float text_y = static_cast<float>(
      static_cast<double>(17.5f) +
      static_cast<double>(static_cast<float>(
          static_cast<double>(label.font_size()) * -1.4)) * 0.5);
  render_text(commands, surface, label, transform, {text_x, text_y});
  if (interactive && released(primary_, registry.generation()) &&
      state_.owner_present && state_.profile_fresh && state_.account_present &&
      !state_.profile_suppresses_prompt && !state_.operation_in_flight &&
      state_.operation != PasskeyLinkOperation::other) {
    action_ = HomePasskeyPromptAction::link_passkey;
  }
}

void HomePasskeyPromptScene::update_skip_label(
    core::ScalarClock clock) noexcept {
  double remaining = 10000.0;
  if (state_.browser_supports_passkeys && !session_.skipped &&
      state_.profile_fresh && state_.account_present &&
      state_.displayed_level >= 50 && !state_.profile_suppresses_prompt) {
    if (!session_.timer_started) {
      session_.timer_started_at_ms = clock.now();
      session_.timer_started = true;
    }
    remaining = session_.timer_started_at_ms - clock.now() + 10000.0;
  } else {
    session_.timer_started = false;
  }
  skip_enabled_ = remaining <= 0.0;
  if (skip_enabled_) {
    skip_seconds_.reset();
    assign_text(skip_label_, skip_plain_.text());
    return;
  }
  const auto rounded = std::ceil(remaining / 1000.0);
  skip_seconds_ = std::abs(rounded) < 2147483648.0
                      ? static_cast<std::int32_t>(rounded)
                      : std::numeric_limits<std::int32_t>::min();
  const std::array<net::TranslationArgument, 1> arguments{*skip_seconds_};
  const auto label =
      catalog_.translate("UI/Login/PasskeyRequired/SkipN", arguments);
  if (label.ok()) assign_text(skip_label_, label.text);
}

void HomePasskeyPromptScene::render_skip(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform,
    core::ScalarClock clock) noexcept {
  update_skip_label(clock);
  const auto origin = metrics_.skip.origin;
  transform = translated(transform, origin.x, origin.y);
  transform = translated(transform, 5.0f, 5.0f);
  ui::render_button(commands, registry, &skip_,
                    {surface, transform, 0.0f, 0.0f, skip_width_, 27.0f,
                     3.0f, 3.0f,
                     skip_enabled_ ? ui::ButtonColor{90, 159, 219} : kDisabled,
                     {}, skip_enabled_, false});
  const auto text_extent = ui::measure_checkbox_text(text_metrics(skip_label_));
  const float text_x = static_cast<float>(
      static_cast<double>(skip_width_ * 0.5f) -
      static_cast<double>(text_extent.width) * 0.5);
  const float text_y = static_cast<float>(
      static_cast<double>(13.5f) +
      static_cast<double>(static_cast<float>(
          static_cast<double>(skip_label_.font_size()) * -1.4)) * 0.5);
  render_text(commands, surface, skip_label_, transform, {text_x, text_y});
  if (skip_enabled_ && released(skip_, registry.generation()))
    session_.skipped = true;
}

void HomePasskeyPromptScene::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform, core::ScalarClock clock,
    std::optional<ui::CheckboxClip> clip) noexcept {
  if (!measured_) __builtin_trap();
  rendered_ = true;
  commands.save(surface);
  if (visible(metrics_.title, clip))
    render_text(commands, surface, title_, transform, metrics_.title.origin);
  if (visible(metrics_.primary, clip))
    render_primary(commands, registry, surface, transform);
  if (visible(metrics_.info, clip)) {
    const auto origin = metrics_.info.origin;
    ui::render_text_document(
        commands, measurer_, info_,
        {.context = surface, .transform = transform, .origin = origin});
  }
  if (visible(metrics_.warning, clip)) {
    const auto origin = metrics_.warning.origin;
    ui::render_text_document(
        commands, measurer_, warning_,
        {.context = surface, .transform = transform, .origin = origin});
  }
  if (visible(metrics_.skip, clip))
    render_skip(commands, registry, surface, transform, clock);
  commands.restore(surface);
}

HomePasskeyPromptAction HomePasskeyPromptScene::take_action() noexcept {
  const auto action = action_;
  action_ = HomePasskeyPromptAction::none;
  return action;
}

void HomePasskeyPromptScene::release(
    render::CanvasCommands& commands) noexcept {
  passkey_.release(commands);
}

}  // namespace florr::client::browser
