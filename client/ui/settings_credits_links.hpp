#pragma once

#include "render/text_measurement.hpp"
#include "ui/button.hpp"
#include "ui/settings_credits.hpp"

#include <array>
#include <string_view>

namespace florr::client::ui {

struct SettingsCreditsLinkActions {
  void* context{};
  void (*open)(void*, SettingsCreditsLink){};
};

struct SettingsCreditsLinksView {
  std::uint32_t context{};
  // Positioned at the links group, before its five-pixel content inset.
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxClip clip{};
  input::Point clip_origin{};
  CheckboxExtent allocated{};
  std::optional<input::ScreenClip> input_clip{};
  CheckboxPalette palette{};
  CheckboxCanvasState canvas_state{};
  bool interactive{true};
};

class SettingsCreditsLinksOwner {
 public:
  SettingsCreditsLinksOwner();
  SettingsCreditsLinksOwner(const SettingsCreditsLinksOwner&) = delete;
  SettingsCreditsLinksOwner& operator=(const SettingsCreditsLinksOwner&) = delete;
  SettingsCreditsLinksOwner(SettingsCreditsLinksOwner&&) = delete;
  SettingsCreditsLinksOwner& operator=(SettingsCreditsLinksOwner&&) = delete;

  void set_label(SettingsCreditsLink kind, std::string_view text);
  void invalidate_measurements() noexcept;

  // The existing input router supplies focus/key and touch facts here. Link
  // activation itself only consumes pointer release or completed touches.
  ButtonControl& control(SettingsCreditsLink kind) noexcept;
  const ButtonControl& control(SettingsCreditsLink kind) const noexcept;

  void render(render::CanvasCommands& commands, input::InputRegistry& registry,
              render::TextMeasurer& measurer,
              const SettingsCreditsLinksMetrics& metrics,
              const SettingsCreditsLinksView& view,
              SettingsCreditsLinkActions actions = {});

  // The registry borrows both stable controls for the owner's lifetime.
  void release(input::InputRegistry& registry) noexcept;

 private:
  std::array<ButtonControl, 2> controls_{};
  std::array<render::MeasuredText, 2> labels_;
};

}  // namespace florr::client::ui
