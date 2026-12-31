#include "browser/home_ready_scene.hpp"

#include "render/vector_icon_path.hpp"

#include <algorithm>
#include <cstdio>

namespace florr::client::browser {
namespace {

constexpr float kOutlineRatio = 0.12f;
constexpr std::array<ui::ButtonColor, 5> kBiomeColors{{
    {30, 167, 97}, {236, 220, 184}, {87, 133, 186},
    {58, 160, 73}, {143, 56, 56}}};

input::Affine translated(input::Affine matrix, input::Point point) noexcept {
  matrix[4] += matrix[0] * point.x + matrix[2] * point.y;
  matrix[5] += matrix[1] * point.x + matrix[3] * point.y;
  return matrix;
}

bool released(const ui::ButtonControl& control,
              const input::InputRegistry& registry) noexcept {
  return control.target.pointer.generation == registry.generation() &&
         (control.target.pointer.primary_released ||
          control.released_touch_count() != 0);
}

ui::CheckboxSizeRange checkbox_size(
    const ui::BiomeChoiceSizeRange& size) noexcept {
  return {{size.minimum.width, size.minimum.height},
          {size.preferred.width, size.preferred.height},
          {size.maximum.width, size.maximum.height}};
}

void assign_text(render::MeasuredText& text, std::string_view value) {
  if (text.text() != value) text.set_text(value);
}

}  // namespace

HomeReadyScene::HomeReadyScene(
    render::TextMeasurer& measurer,
    core::LocalizationCatalog& catalog) noexcept
    : measurer_(measurer), catalog_(catalog) {
  toggle_.target.id = {0x52454144u};
  for (std::size_t index = 0; index < biome_buttons_.size(); ++index) {
    biome_buttons_[index].target.id = {
        static_cast<std::uint32_t>(0x42494f00u + index)};
    biome_labels_[index].set_font_size(16.0f);
  }
}

void HomeReadyScene::refresh_labels() noexcept {
  const auto guest_name = catalog_.translate("UI/Title/GuestName");
  if (guest_name.ok()) guest_name_ = guest_name.text;
  const auto ready = catalog_.translate("UI/Title/Ready");
  if (ready.ok()) assign_text(ready_label_, ready.text);
  const std::array<net::TranslationArgument, 1> guest_arguments{std::int32_t{10}};
  const auto guest =
      catalog_.translate("UI/Title/GuestLimitation", guest_arguments);
  if (guest.ok()) assign_text(guest_label_, guest.text);
  for (std::uint32_t biome = 0; biome < biome_labels_.size(); ++biome) {
    const std::array<net::TranslationArgument, 1> arguments{biome};
    const auto label = catalog_.translate("UI/Title/Biome", arguments);
    if (label.ok()) assign_text(biome_labels_[biome], label.text);
  }
  shared_biome_width_valid_ = false;
  locked_remaining_.reset();
}

void HomeReadyScene::set_state(const HomeReadySceneState& state) noexcept {
  owner_present_ = state.owner_present;
  first_view_flags_ = state.first_view_flags;
  profile_fresh_ = state.profile_fresh;
  profile_ = state.profile;
  world_unix_seconds_ = state.world_unix_seconds;
  if (!state.profile) {
    assign_text(nickname_label_, "???");
    source_nickname_.clear();
  } else if (state.nickname.empty()) {
    assign_text(nickname_label_, guest_name_);
    source_nickname_.clear();
  } else if (state.nickname != source_nickname_) {
    std::array<char, 64> bounded{};
    source_nickname_ = state.nickname;
    (void)std::snprintf(bounded.data(), bounded.size(), "%s",
                        source_nickname_.c_str());
    assign_text(nickname_label_, bounded.data());
  }
  const auto remaining = ui::home_hel_lock_remaining(
      profile_ ? &*profile_ : nullptr, world_unix_seconds_);
  if (remaining && remaining != locked_remaining_) {
    const std::array<net::TranslationArgument, 1> arguments{*remaining};
    const auto label = catalog_.translate("UI/Title/LockedInHel", arguments);
    if (label.ok()) assign_text(locked_label_, label.text);
  }
  locked_remaining_ = remaining;
}

ui::HomeReadyInput HomeReadyScene::model_input() const noexcept {
  return {owner_present_, first_view_flags_, profile_fresh_,
          profile_ ? &*profile_ : nullptr, world_unix_seconds_};
}

ui::HomeReadyRequestResult HomeReadyScene::request_checked(
    bool desired, core::ScalarClock clock) noexcept {
  return model_.request_checked(desired, model_input(), clock, sink_);
}

ui::CheckboxTextMetrics HomeReadyScene::text_metrics(
    render::MeasuredText& text) noexcept {
  return {measurer_.width(text), text.font_size(), kOutlineRatio};
}

ui::CheckboxSizeRange HomeReadyScene::measure(
    ui::CheckboxConstraints constraints) noexcept {
  if (!shared_biome_width_valid_) {
    shared_biome_width_ = 0.0f;
    for (auto& label : biome_labels_) {
      const auto extent = ui::measure_checkbox_text(text_metrics(label));
      shared_biome_width_ = std::max(shared_biome_width_, extent.width);
    }
    shared_biome_width_ += 20.0f;
    shared_biome_width_valid_ = true;
  }
  grid_.invalidate();
  group_.invalidate();
  const auto toggle_label = ui::measure_checkbox_text(text_metrics(ready_label_));
  metrics_ = ui::measure_home_ready_layout({
      .constraints = constraints,
      .nickname = text_metrics(nickname_label_),
      .toggle = {toggle_label.width + 50.0f, 50.0f},
      .biome = {
          this, [](void* user, ui::CheckboxConstraints limits) noexcept
                    -> std::optional<ui::CheckboxSizeRange> {
            auto& scene = *static_cast<HomeReadyScene*>(user);
            if (!ui::home_biome_choices_visible(
                    scene.profile_ ? &*scene.profile_ : nullptr,
                    scene.world_unix_seconds_)) return std::nullopt;
            const auto& measured = scene.group_.measure(
                scene.grid_, scene.choices_,
                {{limits.minimum.width, limits.minimum.height},
                 {limits.maximum.width, limits.maximum.height}},
                scene.shared_biome_width_,
                {&scene, [](void* owner, std::uint32_t biome) noexcept {
                   auto& value = *static_cast<HomeReadyScene*>(owner);
                   return value.profile_ && value.world_unix_seconds_ &&
                          ui::home_biome_available(*value.profile_,
                                                   *value.world_unix_seconds_,
                                                   biome);
                 }});
            return checkbox_size(measured.size);
          }},
      .locked = {
          this, [](void* user, ui::CheckboxConstraints) noexcept
                    -> std::optional<ui::CheckboxSizeRange> {
            auto& scene = *static_cast<HomeReadyScene*>(user);
            if (!ui::home_hel_lock_remaining(
                    scene.profile_ ? &*scene.profile_ : nullptr,
                    scene.world_unix_seconds_)) return std::nullopt;
            return ui::measure_home_ready_locked_text(
                scene.text_metrics(scene.locked_label_));
          }},
      .guest = {
          this, [](void* user, ui::CheckboxConstraints) noexcept
                    -> std::optional<ui::CheckboxSizeRange> {
            auto& scene = *static_cast<HomeReadyScene*>(user);
            if (!scene.profile_ || !scene.profile_->guest_limited)
              return std::nullopt;
            return ui::measure_home_ready_guest_text(
                scene.text_metrics(scene.guest_label_));
          }},
  });
  placement_ = ui::arrange_home_ready_layout(metrics_);
  return metrics_.size;
}

void HomeReadyScene::render_text(
    render::CanvasCommands& commands, std::uint32_t surface,
    render::MeasuredText& text, input::Affine transform,
    input::Point origin, ui::CheckboxColor fill) noexcept {
  const auto bounds = measurer_.font_bounds(text.font_size());
  commands.save(surface);
  commands.set_transform(surface, translated(transform, origin));
  ui::render_checkbox_text(
      commands, {},
      {.context = surface,
       .text = text.text(),
       .metrics = text_metrics(text),
       .fill = fill,
       .font_bounds = ui::CheckboxFontBounds{bounds.top, bounds.bottom}});
  commands.restore(surface);
}

void HomeReadyScene::draw_arrow(
    render::CanvasCommands& commands, std::uint32_t surface,
    input::Affine transform) noexcept {
  const auto extent = placement_.toggle.extent;
  transform = translated(transform,
                         {extent.width - extent.height * 0.5f,
                          extent.height * 0.5f});
  for (std::size_t index = 0; index < 4; ++index)
    transform[index] *= extent.height * 0.25f;
  commands.save(surface);
  commands.set_transform(surface, transform);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.set_fill_color(surface, 23, 169, 33);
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

void HomeReadyScene::render_toggle(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform,
    core::ScalarClock clock, const input::Keyboard& keyboard,
    bool shortcuts_allowed) noexcept {
  const auto input = model_input();
  if (ui::home_ready_activation(keyboard, shortcuts_allowed, toggle_,
                                registry.generation()))
    (void)model_.request_checked(!model_.checked(input, clock), input, clock,
                                 sink_);
  checked_ = model_.checked(input, clock);
  transform = translated(transform, placement_.toggle.origin);
  const auto extent = placement_.toggle.extent;
  ui::render_button(
      commands, registry, &toggle_,
      {surface, transform, 0.0f, 0.0f, extent.width, extent.height, 6.0f, 6.0f,
       {29, 209, 41}, {}, true, checked_});
  const float font = extent.height * 0.55f;
  if (ready_label_.font_size() != font) ready_label_.set_font_size(font);
  const float text_y = static_cast<float>(
      static_cast<double>(extent.height * 0.5f) +
      static_cast<double>(static_cast<float>(
          static_cast<double>(font) * -1.4)) * 0.5);
  render_text(commands, surface, ready_label_, transform,
              {static_cast<float>(static_cast<double>(extent.height) * 0.22),
               text_y});
  draw_arrow(commands, surface, transform);
}

void HomeReadyScene::render_biomes(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform,
    core::ScalarClock clock) noexcept {
  if (!metrics_.biome.present) return;
  commands.save(surface);
  commands.set_transform(surface, translated(transform, placement_.biome.origin));
  commands.set_global_alpha(surface, 60.0f / 255.0f);
  commands.set_fill_color(surface, 0, 0, 0);
  commands.begin_path(surface);
  const auto backdrop = group_.metrics().padded_grid.size.minimum;
  commands.rounded_rect(
      surface, {0.0f, 0.0f, backdrop.width, backdrop.height,
                5.0f, 5.0f, 5.0f, 5.0f});
  commands.fill(surface);
  commands.restore(surface);
  const auto input = model_input();
  const auto placement = ui::arrange_biome_choice_grid(
      grid_.metrics(),
      {.origin = {placement_.biome.origin.x + 5.0f,
                  placement_.biome.origin.y + 5.0f}});
  for (std::size_t index = 0; index < placement.cell_count; ++index) {
    const auto& cell = placement.cells[index];
    if (!cell.visible || cell.extent.width == 0.0f ||
        cell.extent.height == 0.0f) continue;
    ++biome_button_count_;
    auto& button = biome_buttons_[index];
    const bool enabled =
        input.profile_fresh && input.profile && input.world_unix_seconds &&
        ui::home_biome_available(*input.profile, *input.world_unix_seconds,
                                 static_cast<std::uint32_t>(index));
    if (enabled && released(button, registry)) {
      (void)model_.request_biome(static_cast<std::uint32_t>(index), input,
                                 clock, sink_);
    }
    const auto frame = ui::arrange_biome_choice_button(
        grid_.metrics().cells[index], cell.origin, shared_biome_width_);
    const auto matrix = translated(transform, frame.origin);
    ui::render_button(
        commands, registry, &button,
        {surface, matrix, 0.0f, 0.0f, frame.extent.width, frame.extent.height,
         4.0f, 4.0f, enabled ? kBiomeColors[index] : ui::ButtonColor{119, 119, 119},
         {}, enabled,
         model_.selected_biome(input, clock) == index});
    const auto label = ui::measure_checkbox_text(text_metrics(biome_labels_[index]));
    render_text(commands, surface, biome_labels_[index], matrix,
                {frame.extent.width * 0.5f - label.width * 0.5f,
                 static_cast<float>(
                     static_cast<double>(biome_labels_[index].font_size()) *
                     -1.4) * 0.5f + 12.0f});
  }
}

void HomeReadyScene::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    std::uint32_t surface, input::Affine transform,
    core::ScalarClock clock, const input::Keyboard& keyboard,
    bool shortcuts_allowed) noexcept {
  rendered_ = true;
  biome_button_count_ = 0;
  commands.save(surface);
  render_text(commands, surface, nickname_label_, transform,
              placement_.nickname.origin);
  render_toggle(commands, registry, surface, transform, clock, keyboard,
                shortcuts_allowed);
  render_biomes(commands, registry, surface, transform, clock);
  if (metrics_.locked.present)
    render_text(commands, surface, locked_label_, transform,
                placement_.locked.origin, {255, 51, 51});
  if (metrics_.guest.present) {
    auto origin = placement_.guest.origin;
    origin.y += 20.0f;
    render_text(commands, surface, guest_label_, transform, origin);
  }
  commands.restore(surface);
}

void HomeReadyScene::release(render::CanvasCommands& commands) noexcept {
  for (auto& path : arrow_paths_) {
    if (path.emitted) commands.release_path(path.id);
    path = {};
  }
}

}  // namespace florr::client::browser
