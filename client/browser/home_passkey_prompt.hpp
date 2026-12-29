#pragma once

#include "core/localization.hpp"
#include "core/scalar_animation.hpp"
#include "render/vector_icon_renderer.hpp"
#include "ui/button.hpp"
#include "ui/text_document.hpp"

#include <optional>
#include <string>

namespace florr::client::browser {

enum class PasskeyLinkOperation : std::uint8_t {
  idle,
  other,
  link_passkey,
};

enum class HomePasskeyPromptAction : std::uint8_t {
  none,
  link_passkey,
};

struct HomePasskeyPromptState {
  bool browser_supports_passkeys{};
  bool profile_fresh{};
  bool account_present{};
  std::uint32_t displayed_level{};
  bool profile_suppresses_prompt{};
  bool owner_present{};
  bool operation_in_flight{};
  PasskeyLinkOperation operation{};
};

struct HomePasskeyPromptSession {
  bool skipped{};
  bool timer_started{};
  double timer_started_at_ms{};
};

struct HomePasskeyPromptCell {
  ui::CheckboxConstraints constraints{};
  ui::CheckboxExtent extent{};
  input::Point origin{};
};

struct HomePasskeyPromptMetrics {
  ui::CheckboxSizeRange size{};
  HomePasskeyPromptCell title{};
  HomePasskeyPromptCell primary{};
  HomePasskeyPromptCell info{};
  HomePasskeyPromptCell warning{};
  HomePasskeyPromptCell skip{};
};

class HomePasskeyPromptScene {
 public:
  HomePasskeyPromptScene(render::TextMeasurer& measurer,
                         core::LocalizationCatalog& catalog) noexcept;

  void refresh_labels() noexcept;
  void set_state(const HomePasskeyPromptState& state) noexcept { state_ = state; }
  void set_provider_button_width(float width) noexcept;
  void reset_session() noexcept;
  void begin_frame() noexcept { rendered_ = false; }

  ui::CheckboxSizeRange measure(ui::CheckboxConstraints constraints) noexcept;
  // The clip is in the prompt's untransformed local coordinates. Culling a
  // Skip row must also defer its countdown and completed-control handling.
  void render(render::CanvasCommands& commands, input::InputRegistry& registry,
              std::uint32_t surface, input::Affine transform,
              core::ScalarClock clock,
              std::optional<ui::CheckboxClip> clip = {}) noexcept;
  HomePasskeyPromptAction take_action() noexcept;
  void release(render::CanvasCommands& commands) noexcept;

  [[nodiscard]] const HomePasskeyPromptSession& session() const noexcept {
    return session_;
  }
  [[nodiscard]] bool prompt_skipped() const noexcept { return session_.skipped; }
  [[nodiscard]] bool skip_enabled() const noexcept { return skip_enabled_; }
  [[nodiscard]] std::optional<std::int32_t> skip_seconds() const noexcept {
    return skip_seconds_;
  }
  [[nodiscard]] bool primary_interactive() const noexcept;
  [[nodiscard]] std::string_view skip_label() const noexcept {
    return skip_label_.text();
  }
  [[nodiscard]] const HomePasskeyPromptMetrics& metrics() const noexcept {
    return metrics_;
  }
  [[nodiscard]] bool rendered() const noexcept { return rendered_; }

  static constexpr input::InputTargetId primary_target_id{0x504b5052u};
  static constexpr input::InputTargetId skip_target_id{0x504b534bu};

 private:
  ui::CheckboxTextMetrics text_metrics(render::MeasuredText& text) noexcept;
  void render_text(render::CanvasCommands& commands, std::uint32_t surface,
                   render::MeasuredText& text, input::Affine transform,
                   input::Point origin) noexcept;
  void render_primary(render::CanvasCommands& commands,
                      input::InputRegistry& registry, std::uint32_t surface,
                      input::Affine transform) noexcept;
  void render_skip(render::CanvasCommands& commands,
                   input::InputRegistry& registry, std::uint32_t surface,
                   input::Affine transform, core::ScalarClock clock) noexcept;
  void update_skip_label(core::ScalarClock clock) noexcept;
  void rebuild_document(ui::TextDocument& document, std::string_view text,
                        ui::CheckboxColor color) noexcept;

  render::TextMeasurer& measurer_;
  core::LocalizationCatalog& catalog_;
  HomePasskeyPromptState state_{};
  HomePasskeyPromptSession session_{};
  HomePasskeyPromptAction action_{};
  render::MeasuredText title_{{}, 20.0f};
  render::MeasuredText primary_label_{{}, 18.0f};
  render::MeasuredText linked_label_{{}, 18.0f};
  render::MeasuredText skip_label_{{}, 14.0f};
  render::MeasuredText skip_plain_{{}, 14.0f};
  render::MeasuredText skip_ten_{{}, 14.0f};
  ui::TextDocument info_{};
  ui::TextDocument warning_{};
  render::VectorIconRenderer passkey_;
  ui::ButtonControl primary_{};
  ui::ButtonControl skip_{};
  HomePasskeyPromptMetrics metrics_{};
  float provider_width_{};
  float skip_width_{};
  bool measured_{};
  bool rendered_{};
  bool skip_enabled_{};
  std::optional<std::int32_t> skip_seconds_{};
};

}  // namespace florr::client::browser
