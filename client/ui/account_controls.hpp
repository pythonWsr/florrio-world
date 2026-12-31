#pragma once

#include "core/passkey_authorization.hpp"
#include "ui/button.hpp"

namespace florr::client::ui {

enum class AccountProvider { passkey, discord, apple };

struct AccountProviderLinks {
  bool passkey{};
  bool discord{};
  bool apple{};
};

struct AccountProviderPresentation {
  ButtonColor color{};
  bool interactive{};
  bool linked_label{};
};

AccountProviderPresentation account_provider_presentation(
    AccountProvider provider, ButtonColor configured_color,
    const AccountProviderLinks* profile, core::PasskeyMode mode) noexcept;

// Consume after drawing the provider. Passkey authorization has further gates
// owned by PasskeyAuthorization; this predicate does not begin an operation.
bool account_provider_released(
    const AccountProviderPresentation& presentation,
    const ButtonControl& control, input::InputGeneration generation) noexcept;

class AccountSupportPinReveal {
 public:
  [[nodiscard]] bool revealed() const noexcept { return revealed_; }

  // Only the reached PIN cell calls this, after text drawing and registration.
  // Text displayed on a release frame therefore uses the previous reveal state.
  void after_cell_registered(bool profile_present, const ButtonControl& control,
                             input::InputGeneration generation) noexcept;

 private:
  bool revealed_{};
};

}  // namespace florr::client::ui
