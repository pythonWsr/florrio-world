#pragma once

#include "core/localization.hpp"
#include "core/nickname_validation.hpp"
#include "input/registry.hpp"
#include "render/canvas_commands.hpp"
#include "render/text_measurement.hpp"
#include "ui/button.hpp"
#include "ui/text_document.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace florr::client::browser {

struct HomeNicknameInputPlacement {
  float x{};
  float y{};
  float width{};
  float height{};
  float font_size{};
  double padding{};
  ui::CheckboxColor color{};
  std::uint32_t max_length{13};
  bool enabled{};
  bool request_focus{};
};

struct HomeNicknameInputSink {
  void* context{};
  void (*place)(void*, const HomeNicknameInputPlacement&,
                std::string_view) noexcept{};
};

struct HomeNicknamePromptMetrics {
  ui::CheckboxSizeRange size{};
  ui::CheckboxExtent title{};
  ui::CheckboxExtent row{565.0f, 50.0f};
  ui::CheckboxExtent button{};
  std::array<ui::CheckboxExtent, 4> rules{};
  ui::CheckboxExtent error{};
};

struct HomeNicknamePromptPlacement {
  input::Point title{};
  input::Point input{};
  input::Point button{};
  std::array<input::Point, 4> rules{};
  input::Point error{};
};

class HomeNicknamePrompt {
 public:
  HomeNicknamePrompt(render::TextMeasurer& measurer,
                     core::LocalizationCatalog& catalog) noexcept;

  void refresh_labels() noexcept;
  void set_input(std::string_view value);
  void set_error(std::string_view value);
  void set_native_input_sink(HomeNicknameInputSink sink) noexcept {
    native_input_ = sink;
  }
  void request_focus(bool value) noexcept { request_focus_ = value; }
  void set_active(bool value) noexcept { active_ = value; }
  void set_touch_state(std::uint32_t active,
                       std::uint32_t completed) noexcept;
  void begin_frame() noexcept { rendered_ = false; }

  ui::CheckboxSizeRange measure(ui::CheckboxConstraints constraints) noexcept;
  // Returns an activation only. The owner applies retry, account and queue gates.
  bool render(render::CanvasCommands& commands, input::InputRegistry& registry,
              std::uint32_t surface, input::Affine transform,
              bool enabled = true) noexcept;
  void release(render::CanvasCommands& commands) noexcept;

  [[nodiscard]] std::string_view input() const noexcept { return input_; }
  [[nodiscard]] bool valid() const noexcept {
    return rejection_ == core::NicknameRejection::none;
  }
  [[nodiscard]] core::NicknameRejection rejection() const noexcept {
    return rejection_;
  }
  [[nodiscard]] bool rendered() const noexcept { return rendered_; }
  [[nodiscard]] const HomeNicknamePromptMetrics& metrics() const noexcept {
    return metrics_;
  }
  [[nodiscard]] const HomeNicknamePromptPlacement& placement() const noexcept {
    return placement_;
  }
  [[nodiscard]] const HomeNicknameInputPlacement& native_input_placement()
      const noexcept {
    return native_placement_;
  }

 private:
  struct Label {
    float font_size{};
    ui::CheckboxColor fill{255, 255, 255};
    ui::TextDocument document{};
  };
  struct PathHandle {
    std::uint32_t id{};
    bool emitted{};
  };

  void assign_label(Label& label, std::string_view value);
  ui::CheckboxExtent measure_label(const Label& label) noexcept;
  void render_label(render::CanvasCommands& commands, std::uint32_t surface,
                    const Label& label, input::Affine transform,
                    input::Point origin) noexcept;
  void render_input(render::CanvasCommands& commands, std::uint32_t surface,
                    input::Affine transform, bool enabled) noexcept;
  void render_arrow(render::CanvasCommands& commands, std::uint32_t surface,
                    input::Affine transform, ui::ButtonColor color) noexcept;

  render::TextMeasurer& measurer_;
  core::LocalizationCatalog& catalog_;
  Label title_{20.0f};
  Label button_label_{27.5f};
  std::array<Label, 4> rules_{
      Label{14.0f}, Label{14.0f}, Label{14.0f}, Label{14.0f}};
  Label error_{14.0f, {255, 102, 102}};
  std::string input_{};
  core::NicknameRejection rejection_{core::NicknameRejection::raw_length};
  ui::ButtonControl button_{};
  std::array<PathHandle, 2> arrow_paths_{};
  HomeNicknameInputSink native_input_{};
  HomeNicknameInputPlacement native_placement_{};
  HomeNicknamePromptMetrics metrics_{};
  HomeNicknamePromptPlacement placement_{};
  bool request_focus_{};
  bool active_{};
  bool rendered_{};
};

}  // namespace florr::client::browser
