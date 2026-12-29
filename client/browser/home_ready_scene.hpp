#pragma once

#include "core/localization.hpp"
#include "render/text_measurement.hpp"
#include "ui/biome_choice_grid.hpp"
#include "ui/button.hpp"
#include "ui/home_ready.hpp"
#include "ui/home_ready_activation.hpp"
#include "ui/home_ready_layout.hpp"
#include "ui/ready_icon_paths.hpp"

#include <array>
#include <optional>
#include <string>

namespace florr::client::browser {

struct HomeReadySceneState {
  bool owner_present{};
  std::optional<std::uint8_t> first_view_flags{};
  bool profile_fresh{};
  std::optional<ui::HomeReadyProfileFacts> profile{};
  std::string_view nickname{};
  std::optional<double> world_unix_seconds{};
};

class HomeReadyScene {
 public:
  HomeReadyScene(render::TextMeasurer& measurer,
                 core::LocalizationCatalog& catalog) noexcept;

  void refresh_labels() noexcept;
  void set_state(const HomeReadySceneState& state) noexcept;
  void set_command_sink(ui::HomeReadyCommandSink sink) noexcept { sink_ = sink; }
  ui::HomeReadyRequestResult request_checked(
      bool desired, core::ScalarClock clock) noexcept;
  void begin_frame() noexcept {
    rendered_ = false;
    biome_button_count_ = 0;
  }
  ui::CheckboxSizeRange measure(ui::CheckboxConstraints constraints) noexcept;
  void render(render::CanvasCommands& commands, input::InputRegistry& registry,
              std::uint32_t surface, input::Affine transform,
              core::ScalarClock clock, const input::Keyboard& keyboard,
              bool shortcuts_allowed) noexcept;
  void release(render::CanvasCommands& commands) noexcept;

  [[nodiscard]] const ui::HomeReadyLayoutMetrics& metrics() const noexcept {
    return metrics_;
  }
  [[nodiscard]] const ui::HomeReadyLayoutPlacement& placement() const noexcept {
    return placement_;
  }
  [[nodiscard]] std::string_view nickname() const noexcept {
    return nickname_label_.text();
  }
  [[nodiscard]] std::size_t biome_button_count() const noexcept {
    return biome_button_count_;
  }
  [[nodiscard]] bool rendered() const noexcept { return rendered_; }
  [[nodiscard]] bool toggle_checked() const noexcept { return checked_; }

 private:
  struct PathHandle {
    std::uint32_t id{};
    bool emitted{};
  };

  ui::HomeReadyInput model_input() const noexcept;
  ui::CheckboxTextMetrics text_metrics(render::MeasuredText& text) noexcept;
  void render_text(render::CanvasCommands& commands, std::uint32_t surface,
                   render::MeasuredText& text, input::Affine transform,
                   input::Point origin,
                   ui::CheckboxColor fill = {255, 255, 255}) noexcept;
  void render_toggle(render::CanvasCommands& commands,
                     input::InputRegistry& registry, std::uint32_t surface,
                     input::Affine transform, core::ScalarClock clock,
                     const input::Keyboard& keyboard,
                     bool shortcuts_allowed) noexcept;
  void render_biomes(render::CanvasCommands& commands,
                     input::InputRegistry& registry, std::uint32_t surface,
                     input::Affine transform, core::ScalarClock clock) noexcept;
  void draw_arrow(render::CanvasCommands& commands, std::uint32_t surface,
                  input::Affine transform) noexcept;

  render::TextMeasurer& measurer_;
  core::LocalizationCatalog& catalog_;
  ui::HomeReadyModel model_{};
  ui::HomeReadyCommandSink sink_{};
  bool owner_present_{};
  std::optional<std::uint8_t> first_view_flags_{};
  bool profile_fresh_{};
  std::optional<ui::HomeReadyProfileFacts> profile_{};
  std::optional<double> world_unix_seconds_{};
  render::MeasuredText nickname_label_{{}, 32.0f};
  render::MeasuredText ready_label_{{}, 27.5f};
  render::MeasuredText locked_label_{{}, 16.0f};
  render::MeasuredText guest_label_{{}, 16.0f};
  std::array<render::MeasuredText, 5> biome_labels_{};
  std::string guest_name_{};
  std::string source_nickname_{};
  std::optional<double> locked_remaining_{};
  ui::BiomeChoiceOptions choices_{ui::BiomeChoiceOptions::title_choices()};
  ui::BiomeChoiceGridCache grid_{};
  ui::BiomeChoiceGroupCache group_{};
  ui::HomeReadyLayoutMetrics metrics_{};
  ui::HomeReadyLayoutPlacement placement_{};
  ui::ButtonControl toggle_{};
  std::array<ui::ButtonControl, 5> biome_buttons_{};
  std::array<PathHandle, 2> arrow_paths_{};
  float shared_biome_width_{};
  bool shared_biome_width_valid_{};
  std::size_t biome_button_count_{};
  bool rendered_{};
  bool checked_{};
};

}  // namespace florr::client::browser
