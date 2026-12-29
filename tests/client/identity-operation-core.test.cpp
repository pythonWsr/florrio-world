#include "net/identity_operation.hpp"
#include "net/packet_writer.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <span>

using florr::client::net::IdentityAction;
using florr::client::net::IdentityInputs;
using florr::client::net::IdentityOperation;
using florr::client::net::PacketWriter;
using florr::client::net::PasskeyLoginCompletion;
using florr::client::net::PasskeyLoginState;
using florr::client::net::write_initialize_command;

namespace {

void waiting_does_not_consume_the_operation() {
  IdentityOperation operation;
  const auto waiting = operation.submit({});
  assert(waiting.primary == IdentityAction::none);
  assert(!waiting.submit_oauth2_login);
  assert(!operation.submitted());

  IdentityInputs inputs;
  inputs.guest_selected = true;
  const auto started = operation.submit(inputs);
  assert(started.primary == IdentityAction::initialize);
  assert(!started.submit_oauth2_login);
  assert(operation.submitted());
}

void selection_matrix() {
  for (unsigned mask = 0; mask < 32; ++mask) {
    const IdentityInputs inputs{
        (mask & 1u) != 0, (mask & 2u) != 0, (mask & 4u) != 0,
        (mask & 8u) != 0, (mask & 16u) != 0};
    IdentityOperation operation;
    const auto result = operation.submit(inputs);
    if ((mask & 15u) == 0) {
      assert(result.primary == IdentityAction::none);
      assert(!result.submit_oauth2_login);
      assert(!operation.submitted());
      continue;
    }

    assert(operation.submitted());
    if (inputs.passkey_login_selected) {
      assert(result.primary == IdentityAction::authenticate_passkey);
      assert(!result.submit_oauth2_login);
    } else {
      assert(result.primary == (inputs.oauth2_data_available
                                    ? IdentityAction::submit_oauth2_data
                                    : IdentityAction::initialize));
      assert(result.submit_oauth2_login ==
             (inputs.oauth2_login_available &&
              inputs.active_session_available));
    }

    const auto repeated = operation.submit(inputs);
    assert(repeated.primary == IdentityAction::none);
    assert(!repeated.submit_oauth2_login);
    assert(operation.submitted());
  }
}

void changed_inputs_do_not_repeat_a_consumed_operation() {
  IdentityOperation operation;
  IdentityInputs guest;
  guest.guest_selected = true;
  assert(operation.submit(guest).primary == IdentityAction::initialize);

  IdentityInputs passkey;
  passkey.passkey_login_selected = true;
  assert(operation.submit(passkey).primary == IdentityAction::none);

  IdentityOperation next_operation;
  assert(next_operation.submit(passkey).primary ==
         IdentityAction::authenticate_passkey);
}

void initialize_is_one_application_byte() {
  std::array<std::byte, 1> storage{};
  PacketWriter writer(storage);
  assert(write_initialize_command(writer));
  assert(writer.size() == 1);
  assert(writer.bytes()[0] == std::byte{27});
  assert(!writer.failed());
}

void reliable_sequence_is_owned_by_the_caller() {
  std::array<std::byte, 3> storage{};
  PacketWriter writer(storage);
  assert(writer.write_varuint32(300));
  assert(write_initialize_command(writer));
  assert(writer.size() == storage.size());
  assert(writer.bytes()[0] == std::byte{0xac});
  assert(writer.bytes()[1] == std::byte{2});
  assert(writer.bytes()[2] == std::byte{27});
}

void failed_command_write_does_not_rearm_the_operation() {
  IdentityOperation operation;
  IdentityInputs inputs;
  inputs.guest_selected = true;
  assert(operation.submit(inputs).primary == IdentityAction::initialize);

  PacketWriter writer(std::span<std::byte>{});
  assert(!write_initialize_command(writer));
  assert(writer.failed());
  assert(writer.bytes().empty());
  assert(operation.submitted());
  assert(operation.submit(inputs).primary == IdentityAction::none);
}

void passkey_callback_matrix() {
  for (unsigned mask = 0; mask < 64; ++mask) {
    const bool selected = (mask & 1u) != 0;
    const bool pending = (mask & 2u) != 0;
    const bool result = (mask & 4u) != 0;
    const bool owner = (mask & 8u) != 0;
    const bool current = (mask & 16u) != 0;
    const bool submitted = (mask & 32u) != 0;
    IdentityOperation operation;
    if (submitted) {
      assert(operation.submit({false, false, true, false, false}).primary ==
             IdentityAction::authenticate_passkey);
    }
    PasskeyLoginState state{selected, pending};
    const auto completion = operation.complete_passkey_login(
        state, {result, owner, 7, current ? 7u : 6u});
    const bool accepted = selected && result && owner && current;
    const bool refresh = selected && !accepted;
    assert(!state.request_pending);
    assert(state.selected == (selected && !refresh));
    assert(operation.submitted() == (submitted && !(refresh && owner)));
    assert(completion ==
           (!selected ? PasskeyLoginCompletion::ignored
                      : accepted ? PasskeyLoginCompletion::accept_assertion
                                 : PasskeyLoginCompletion::refresh_login_choices));
  }
}

void stale_passkey_callback_rearms_the_current_owner_only() {
  IdentityOperation operation;
  const IdentityInputs passkey{false, false, true, false, true};
  assert(operation.submit(passkey).primary == IdentityAction::authenticate_passkey);
  PasskeyLoginState state{true, true};
  assert(operation.complete_passkey_login(state, {true, true, 8, 7}) ==
         PasskeyLoginCompletion::refresh_login_choices);
  assert(!operation.submitted() && !state.selected && !state.request_pending);
  assert(operation.submit({}).primary == IdentityAction::none);
  assert(operation.submit(passkey).primary == IdentityAction::authenticate_passkey);
}

void explicit_submission_reset_preserves_selected_inputs() {
  IdentityOperation operation;
  const IdentityInputs inputs{true, true, false, false, true};
  auto result = operation.submit(inputs);
  assert(result.primary == IdentityAction::submit_oauth2_data);
  assert(result.submit_oauth2_login);
  operation.reset_submission();
  assert(!operation.submitted());
  result = operation.submit(inputs);
  assert(result.primary == IdentityAction::submit_oauth2_data);
  assert(result.submit_oauth2_login);
  assert(operation.submitted());
}

}  // namespace

int main() {
  waiting_does_not_consume_the_operation();
  selection_matrix();
  changed_inputs_do_not_repeat_a_consumed_operation();
  initialize_is_one_application_byte();
  reliable_sequence_is_owned_by_the_caller();
  failed_command_write_does_not_rearm_the_operation();
  passkey_callback_matrix();
  stale_passkey_callback_rearms_the_current_owner_only();
  explicit_submission_reset_preserves_selected_inputs();
}
