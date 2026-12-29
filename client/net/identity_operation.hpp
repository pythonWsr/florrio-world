#pragma once

#include <cstdint>

namespace florr::client::net {

class PacketWriter;

struct IdentityInputs {
  bool oauth2_data_available{};
  bool oauth2_login_available{};
  bool passkey_login_selected{};
  bool guest_selected{};
  bool active_session_available{};
};

enum class IdentityAction : std::uint8_t {
  none,
  authenticate_passkey,
  submit_oauth2_data,
  initialize,
};

struct IdentitySubmission {
  IdentityAction primary{};
  bool submit_oauth2_login{};
};

struct PasskeyLoginState {
  bool selected{};
  bool request_pending{};
};

struct PasskeyLoginCallback {
  bool result_available{};
  bool active_owner_available{};
  std::uint32_t owner_generation{};
  std::uint32_t callback_generation{};
};

enum class PasskeyLoginCompletion : std::uint8_t {
  ignored,
  refresh_login_choices,
  accept_assertion,
};

// One instance belongs to one native identity operation, not one socket.
class IdentityOperation {
 public:
  IdentitySubmission submit(IdentityInputs inputs) noexcept;
  // f5333 always clears the shared request-pending state. Failure/staleness
  // clears the current owner's latch before the caller refreshes login choices.
  PasskeyLoginCompletion complete_passkey_login(
      PasskeyLoginState& state, PasskeyLoginCallback callback) noexcept;
  void reset_submission() noexcept { submitted_ = false; }
  [[nodiscard]] bool submitted() const noexcept { return submitted_; }

 private:
  bool submitted_{};
};

// Writes only the application command; the reliable queue owns its sequence.
bool write_initialize_command(PacketWriter& writer) noexcept;

}  // namespace florr::client::net
