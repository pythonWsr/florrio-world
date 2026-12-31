#include "ui/account_controls.hpp"

namespace florr::client::ui {
namespace {

bool provider_linked(AccountProvider provider,
                     const AccountProviderLinks& links) noexcept {
  switch (provider) {
    case AccountProvider::passkey: return links.passkey;
    case AccountProvider::discord: return links.discord;
    case AccountProvider::apple: return links.apple;
  }
  __builtin_trap();
}

bool released(const ButtonControl& control,
              input::InputGeneration generation) noexcept {
  return control.target.pointer.generation == generation &&
         (control.target.pointer.primary_released ||
          control.released_touch_count() != 0);
}

}  // namespace

AccountProviderPresentation account_provider_presentation(
    AccountProvider provider, ButtonColor configured_color,
    const AccountProviderLinks* profile, core::PasskeyMode mode) noexcept {
  if (profile && provider_linked(provider, *profile))
    return {{119, 119, 119}, false, true};
  if (provider == AccountProvider::passkey && mode == core::PasskeyMode::link)
    return {{119, 119, 119}, false, false};
  return {configured_color, true, false};
}

bool account_provider_released(
    const AccountProviderPresentation& presentation,
    const ButtonControl& control, input::InputGeneration generation) noexcept {
  return presentation.interactive && released(control, generation);
}

void AccountSupportPinReveal::after_cell_registered(
    bool profile_present, const ButtonControl& control,
    input::InputGeneration generation) noexcept {
  if (!profile_present) {
    revealed_ = false;
  } else if (released(control, generation)) {
    revealed_ = !revealed_;
  }
}

}  // namespace florr::client::ui
