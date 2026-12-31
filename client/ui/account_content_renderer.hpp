#pragma once

#include "ui/account_content_layout.hpp"
#include "ui/account_controls.hpp"
#include "ui/account_text.hpp"
#include "ui/text_document.hpp"

#include <vector>

namespace florr::client::ui {

struct AccountContentState {
  const net::HomeProfileHeader* profile{};
  AccountProviderLinks links{};
  core::PasskeyMode passkey_mode{};
};

struct AccountContentEffects {
  void* context{};
  AccountContentState (*state)(void* context) noexcept{};
  void (*draw_icon)(void* context, render::CanvasCommands& commands,
                    std::uint32_t surface, AccountProvider provider,
                    const input::Affine& transform){};
  // The authorization owner applies its additional gates and retains requests.
  void (*provider_released)(void* context, AccountProvider provider){};
  // This is the original pre-registration call site, not a profile clear.
  void (*sign_out_released)(void* context){};
};

struct AccountContentMeasureInput {
  CheckboxConstraints constraints{};
  float provider_button_width{};
  float passkey_layout_progress{};
  bool passkey_available{};
};

struct AccountContentView {
  std::uint32_t surface{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxClip clip{};
  input::Point clip_origin{};
  std::optional<input::ScreenClip> input_clip{};
  CheckboxPalette palette{};
  CheckboxCanvasState canvas_state{};
  CheckboxAlignment horizontal_alignment{CheckboxAlignment::center};
  CheckboxAlignment vertical_alignment{CheckboxAlignment::center};
  float passkey_visual_progress{};
  float provider_button_width{};
  bool interactive{true};
};

// Owns content children only. The page retains layout/controller caches,
// provider construction dimensions, authorization, and the shared PIN lifetime.
class AccountContentRenderer {
 public:
  AccountContentRenderer(core::LocalizationCatalog& catalog,
                         render::TextMeasurer& measurer,
                         AccountSupportPinReveal& pin_reveal,
                         float constructed_provider_width,
                         AccountContentEffects effects);
  AccountContentRenderer(const AccountContentRenderer&) = delete;
  AccountContentRenderer& operator=(const AccountContentRenderer&) = delete;
  AccountContentRenderer(AccountContentRenderer&&) = delete;
  AccountContentRenderer& operator=(AccountContentRenderer&&) = delete;

  void set_provider_label(AccountProvider provider, std::string_view label);
  void set_constructed_provider_width(float width) noexcept;
  void set_sign_out_label(std::string_view label);
  void set_link_info(TextDocument document);
  void invalidate_measurements() noexcept;
  AccountContentLayoutInput layout_input(
      const AccountContentMeasureInput& input);
  ButtonControl& provider_control(AccountProvider provider) noexcept;
  ButtonControl& sign_out_control() noexcept { return sign_out_; }
  ButtonControl& pin_control() noexcept { return pin_; }

  void render(render::CanvasCommands& commands, input::InputRegistry& registry,
              const AccountOuterMetrics& outer,
              const AccountContentMetrics& content,
              const AccountContentView& view);
  void release(input::InputRegistry& registry) noexcept;

 private:
  struct Provider {
    ButtonControl control{};
    render::MeasuredText label{{}, 18.0f};
    render::MeasuredText linked_label{{}, 18.0f};
  };

  AccountContentState state() const noexcept;
  CheckboxTextMetrics text_metrics(render::MeasuredText& text) noexcept;
  void draw_provider(render::CanvasCommands& commands,
                     input::InputRegistry& registry, AccountProvider provider,
                     const input::Affine& transform,
                     const AccountContentView& view);
  void draw_sign_out(render::CanvasCommands& commands,
                     input::InputRegistry& registry,
                     const AccountContentCell& cell,
                     const input::Affine& transform, input::Point origin,
                     const AccountContentView& view);

  core::LocalizationCatalog& catalog_;
  render::TextMeasurer& measurer_;
  AccountSupportPinReveal& pin_reveal_;
  AccountContentEffects effects_;
  AccountText text_;
  float constructed_provider_width_;
  std::array<Provider, 3> providers_;
  TextDocument link_info_;
  std::vector<CheckboxExtent> linked_extents_;
  ButtonControl sign_out_;
  render::MeasuredText sign_out_label_{{}, 16.0f};
  ButtonControl pin_;
};

}  // namespace florr::client::ui
