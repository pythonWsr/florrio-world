#include "identity_operation.hpp"

#include "packet_writer.hpp"

namespace florr::client::net {

IdentitySubmission IdentityOperation::submit(IdentityInputs inputs) noexcept {
  if (submitted_) return {};
  if (!inputs.oauth2_data_available && !inputs.oauth2_login_available &&
      !inputs.passkey_login_selected && !inputs.guest_selected) {
    return {};
  }
  submitted_ = true;
  if (inputs.passkey_login_selected) {
    return {IdentityAction::authenticate_passkey, false};
  }
  return {
      inputs.oauth2_data_available ? IdentityAction::submit_oauth2_data
                                   : IdentityAction::initialize,
      inputs.oauth2_login_available && inputs.active_session_available};
}

PasskeyLoginCompletion IdentityOperation::complete_passkey_login(
    PasskeyLoginState& state, PasskeyLoginCallback callback) noexcept {
  state.request_pending = false;
  if (!state.selected) return PasskeyLoginCompletion::ignored;
  if (!callback.result_available || !callback.active_owner_available ||
      callback.owner_generation != callback.callback_generation) {
    state.selected = false;
    if (callback.active_owner_available) reset_submission();
    return PasskeyLoginCompletion::refresh_login_choices;
  }
  return PasskeyLoginCompletion::accept_assertion;
}

bool write_initialize_command(PacketWriter& writer) noexcept {
  // Original f2347; see docs/client/recovery/identity-operation-evidence.md.
  constexpr std::uint8_t initialize = 27;
  return writer.write_byte(initialize);
}

}  // namespace florr::client::net
