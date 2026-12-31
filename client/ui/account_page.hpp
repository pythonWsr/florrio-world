#pragma once

#include "core/passkey_authorization.hpp"
#include "core/scalar_animation.hpp"
#include "ui/account_content_renderer.hpp"
#include "ui/account_panel_layout.hpp"
#include "ui/navigation.hpp"
#include "ui/viewport.hpp"

#include <string_view>

namespace florr::client::ui {

struct AccountPageCallbacks {
  void* context{};
  AccountContentState (*state)(void* context) noexcept{};
  void (*draw_icon)(void* context, render::CanvasCommands& commands,
                    std::uint32_t surface, AccountProvider provider,
                    const input::Affine& transform){};
  void (*provider_released)(void* context, AccountProvider provider){};
  void (*sign_out_released)(void* context){};
};

// Owns the full Account overlay lifetime. Content children remain in
// AccountContentRenderer; this class owns page transitions, layout caches,
// logical visibility and the close target.
class AccountPage {
 public:
  AccountPage(render::TextMeasurer& measurer,
              core::LocalizationCatalog& catalog,
              core::ScalarClock clock, float provider_button_width,
              bool initial_touch_layout,
              AccountPageCallbacks callbacks);
  AccountPage(const AccountPage&) = delete;
  AccountPage& operator=(const AccountPage&) = delete;
  AccountPage(AccountPage&&) = delete;
  AccountPage& operator=(AccountPage&&) = delete;

  void frame(render::CanvasCommands& commands, input::InputRegistry& registry,
             PageSelection& selection, const UiViewport& viewport,
             double delta_ms, bool touch_layout, bool passkey_available,
             std::uint32_t surface);
  void release(render::CanvasCommands& commands,
               input::InputRegistry& registry) noexcept;
  void set_provider_button_width(float width) noexcept;
  void set_title(std::string_view title);
  void refresh_labels();

  bool rendered() const noexcept { return rendered_; }
  float panel_alpha() const noexcept { return motion_.alpha; }
  float scroll_offset() const noexcept { return 0.0f; }
  bool support_pin_revealed() const noexcept { return pin_reveal_.revealed(); }
  float reserved_header_height() const noexcept {
    return panel_layout_.reserved_header().height;
  }

 private:
  core::LocalizationCatalog& catalog_;
  AccountPageCallbacks callbacks_{};
  AccountSupportPinReveal pin_reveal_{};
  ButtonControl close_{};
  AccountHeader header_;
  AccountPanelLayoutOwner panel_layout_;
  AccountContentRenderer content_;
  AccountPanelMotion motion_{};
  CheckboxCanvasState canvas_state_{};
  float provider_button_width_{};
  float measured_width_{500.0f};
  bool last_touch_layout_{};
  bool last_passkey_available_{};
  bool rendered_{};
};

}  // namespace florr::client::ui
