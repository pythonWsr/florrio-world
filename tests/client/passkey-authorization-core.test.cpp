#include "core/passkey_authorization.hpp"
#include "net/identity_operation.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

using namespace florr::client::core;
using namespace florr::client::net;
std::size_t checks{};

void check(bool value) {
  assert(value);
  ++checks;
}

std::vector<std::byte> bytes(std::initializer_list<unsigned> input) {
  std::vector<std::byte> result;
  for (const auto value : input) result.push_back(static_cast<std::byte>(value));
  return result;
}

PasskeyEnvironment environment(bool supported = true) {
  return {supported, {true, true, false, "public-handle", {}, "Localized Guest"}};
}

PasskeyRegistration registration() {
  return {bytes({1, 2}), -7, bytes({3, 4, 5}), "{\"type\":\"webauthn.create\"}"};
}

PasskeyAssertion assertion() {
  return {"{\"type\":\"webauthn.get\"}", bytes({6, 7}), bytes({8, 9}),
          "public-handle", bytes({10, 11})};
}

template <class T>
const T& effect(const PasskeyEffects& effects, std::size_t at = 0) {
  check(effects.size() > at);
  check(std::holds_alternative<T>(effects[at]));
  return std::get<T>(effects[at]);
}

void challenge_and_request_lifetimes() {
  PasskeyAuthorization model;
  const auto host = environment();
  check(!model.owner());
  check(model.advance(host).empty());
  model.replace_owner(7);
  check(model.owner()->generation == 7);
  check(model.owner()->challenge_requested);
  check(model.owner()->challenge.empty());
  check(model.install_challenge(bytes({20, 21}), host).empty());
  check(!model.owner()->challenge_requested);
  check(model.select_sign_in());
  auto started = model.advance(host);
  const auto get = effect<PasskeyGetRequest>(started);
  check(get.request_id == 1);
  check(get.challenge == bytes({20, 21}));
  check(model.operation_in_flight());
  check(model.pending_get_count() == 1);
  check(!model.select_sign_in());
  check(model.advance(host).empty());
  check(model.complete_get(99, assertion()).empty());
  check(model.operation_in_flight());
  check(model.pending_get_count() == 1);
  const auto completed = model.complete_get(get.request_id, assertion());
  effect<PasskeySubmitAssertion>(completed);
  check(model.pending_get_count() == 0);
  check(!model.operation_in_flight());
  check(model.mode() == PasskeyMode::sign_in);
  check(model.owner()->challenge.empty());
  check(!model.owner()->challenge_requested);
  check(model.retained_assertion()->credential_id == bytes({10, 11}));
  check(model.complete_get(get.request_id, std::nullopt).empty());
  effect<PasskeyRequestChallenge>(model.advance(host));
  check(model.owner()->challenge_requested);
  check(model.advance(host).empty());

  PasskeyAuthorization waiting;
  waiting.replace_owner(1);
  check(waiting.select_sign_in());
  check(waiting.advance(host).empty());
  check(!waiting.operation_in_flight());
  check(waiting.install_challenge({}, host).size() == 1);
  check(waiting.owner()->challenge_requested);
}

void callback_matrix() {
  for (unsigned mask = 0; mask < 8; ++mask) {
    const bool success = (mask & 1u) != 0;
    const bool owner = (mask & 2u) != 0;
    const bool generation = (mask & 4u) != 0;
    PasskeyAuthorization model;
    model.replace_owner(5);
    check(model.select_sign_in());
    const auto request = effect<PasskeyGetRequest>(
        model.install_challenge(bytes({1}), environment()));
    if (!owner) model.remove_owner();
    else if (!generation) model.replace_owner(6);
    const auto result = model.complete_get(
        request.request_id,
        success ? std::optional<PasskeyAssertion>(assertion()) : std::nullopt);
    const bool accepted = success && owner && generation;
    check(!model.operation_in_flight());
    check(model.mode() == (accepted ? PasskeyMode::sign_in : PasskeyMode::idle));
    if (accepted) {
      check(result.size() == 1);
      effect<PasskeySubmitAssertion>(result);
      check(model.retained_assertion().has_value());
    } else {
      check(result.size() == (owner ? 2u : 1u));
      if (owner) effect<PasskeyResetIdentitySubmission>(result);
      effect<PasskeyResetTransientLogin>(result, owner ? 1 : 0);
      check(!model.retained_assertion());
    }
    check(model.pending_get_count() == 0);
  }
  for (unsigned mask = 0; mask < 8; ++mask) {
    const bool success = (mask & 1u) != 0;
    const bool owner = (mask & 2u) != 0;
    const bool generation = (mask & 4u) != 0;
    PasskeyAuthorization model;
    model.replace_owner(5);
    model.install_challenge(bytes({1}), environment());
    const auto request =
        effect<PasskeyCreateRequest>(model.begin_link(environment()));
    if (!owner) model.remove_owner();
    else if (!generation) model.replace_owner(6);
    const auto result = model.complete_create(
        request.request_id,
        success ? std::optional<PasskeyRegistration>(registration()) : std::nullopt);
    check(!model.operation_in_flight());
    check(model.mode() == PasskeyMode::idle);
    check(model.pending_create_count() == 0);
    if (success && owner && generation) {
      check(result.size() == 1);
      effect<PasskeySubmitRegistration>(result);
      check(model.owner()->challenge.empty());
    } else {
      check(result.empty());
    }
  }
}

void link_gates_and_profile_lifetime() {
  for (unsigned mask = 0; mask < 32; ++mask) {
    const bool owner = (mask & 1u) != 0;
    auto host = environment((mask & 16u) != 0);
    host.profile.fresh = (mask & 2u) != 0;
    host.profile.account_present = (mask & 4u) != 0;
    host.profile.suppresses_prompt = (mask & 8u) != 0;
    PasskeyAuthorization model;
    if (owner) model.replace_owner(3);
    if (owner) model.install_challenge(bytes({2}), host);
    const auto effects = model.begin_link(host);
    const bool allowed = owner && host.profile.fresh &&
                         host.profile.account_present &&
                         !host.profile.suppresses_prompt;
    const bool browser = allowed && host.browser_supports_passkeys;
    check(effects.size() == (browser ? 1u : 0u));
    check(model.operation_in_flight() == browser);
    check(model.mode() == (browser ? PasskeyMode::link : PasskeyMode::idle));
    if (browser) {
      const auto request = effect<PasskeyCreateRequest>(effects);
      check(request.account_handle == "public-handle");
      check(request.name == "Localized Guest");
      check(request.display_name == request.name);
      check(model.begin_link(host).empty());
      check(model.complete_create(request.request_id, std::nullopt).empty());
      check(model.owner()->challenge == bytes({2}));
    }
  }
  PasskeyAuthorization model;
  model.replace_owner(2);
  model.install_challenge(bytes({4}), environment());
  auto host = environment();
  host.profile.permanent_nickname = "Permanent Name";
  const auto request = effect<PasskeyCreateRequest>(model.begin_link(host));
  check(request.name == "Permanent Name");
  check(request.display_name == "Permanent Name");
  check(!model.select_sign_in());
  model.replace_owner(3);
  check(model.operation_in_flight());
  check(model.mode() == PasskeyMode::idle);
  check(model.complete_create(request.request_id, registration()).empty());
  check(!model.operation_in_flight());

  PasskeyAuthorization waiting;
  waiting.replace_owner(2);
  check(waiting.begin_link(environment()).empty());
  check(waiting.mode() == PasskeyMode::link);
  auto absent = environment();
  absent.profile.account_present = false;
  check(waiting.install_challenge(bytes({3}), absent).empty());
  check(waiting.mode() == PasskeyMode::idle);
  check(waiting.owner()->challenge == bytes({3}));
}

void capability_failure_reset_and_retry() {
  PasskeyAuthorization model;
  IdentityOperation identity;
  model.replace_owner(2);
  const IdentityInputs inputs{false, false, true, false, true};
  check(identity.submit(inputs).primary == IdentityAction::authenticate_passkey);
  check(model.select_sign_in());
  const auto effects = model.install_challenge(bytes({4}), environment(false));
  effect<PasskeyResetIdentitySubmission>(effects);
  effect<PasskeyResetTransientLogin>(effects, 1);
  identity.reset_submission();
  check(!identity.submitted());
  check(identity.submit(inputs).primary == IdentityAction::authenticate_passkey);
  check(!model.operation_in_flight());
  check(model.mode() == PasskeyMode::idle);
  check(model.owner()->challenge == bytes({4}));
  check(model.select_sign_in());
  const auto request = effect<PasskeyGetRequest>(model.advance(environment()));
  check(request.challenge == bytes({4}));
  const auto reset = model.reset(true);
  effect<PasskeyPreventSilentAccess>(reset);
  effect<PasskeyClearExternalLoginAndProfile>(reset, 1);
  effect<PasskeyResetTransientLogin>(reset, 2);
  effect<PasskeyRefreshOwner>(reset, 3);
  check(model.mode() == PasskeyMode::idle);
  check(model.operation_in_flight());
  check(model.pending_get_count() == 1);
  check(model.owner()->challenge == bytes({4}));
  check(model.owner()->generation == 2);
  check(model.complete_get(request.request_id, assertion()).empty());
  check(!model.operation_in_flight());
  check(!model.retained_assertion());
  check(model.reset(false).size() == 3);
  model.remove_owner();
  check(model.reset(false).size() == 4);
}

PasskeyAuthorization accepted_assertion() {
  PasskeyAuthorization model;
  model.replace_owner(7);
  check(model.select_sign_in());
  const auto request = effect<PasskeyGetRequest>(
      model.install_challenge(bytes({9}), environment()));
  effect<PasskeySubmitAssertion>(
      model.complete_get(request.request_id, assertion()));
  return model;
}

void reset_captures_owner_after_browser_effect() {
  for (unsigned mask = 0; mask < 4; ++mask) {
    auto model = accepted_assertion();
    struct Context {
      PasskeyAuthorization& model;
      bool remove_owner;
      bool submitted;
      unsigned calls{};
    } context{model, (mask & 1u) != 0, (mask & 2u) != 0};
    const auto effects = model.reset(PasskeyResetHost{
        &context,
        [](void* user) {
          auto& context = *static_cast<Context*>(user);
          check(context.calls++ == 0);
          check(context.model.mode() == PasskeyMode::idle);
          check(!context.model.retained_assertion());
          if (context.remove_owner) context.model.remove_owner();
        },
        [](void* user) noexcept {
          auto& context = *static_cast<Context*>(user);
          check(context.calls++ == 1);
          return context.submitted;
        }});
    check(context.calls == 2);
    effect<PasskeyClearExternalLoginAndProfile>(effects);
    effect<PasskeyResetTransientLogin>(effects, 1);
    const bool refresh = context.remove_owner || context.submitted;
    check(effects.size() == (refresh ? 3u : 2u));
    if (refresh) effect<PasskeyRefreshOwner>(effects, 2);
  }
}

void advisories_are_gated_by_retained_values() {
  for (unsigned mask = 0; mask < 16; ++mask) {
    auto model = accepted_assertion();
    auto profile = environment().profile;
    profile.account_present = (mask & 1u) != 0;
    profile.account_handle = (mask & 2u) != 0 ? "public-handle" : "other";
    profile.permanent_nickname = (mask & 4u) != 0 ? "Nickname" : "";
    const bool browser = (mask & 8u) != 0;
    const auto effects = model.profile_installed(profile, browser);
    const bool signal = profile.account_present && profile.account_handle ==
                            "public-handle" &&
                        !profile.permanent_nickname.empty() && browser;
    check(effects.size() == (signal ? 1u : 0u));
    check(model.retained_assertion().has_value() == !profile.account_present);
    if (signal) {
      const auto details = effect<PasskeyCurrentUserDetails>(effects);
      check(details.user_handle == "public-handle");
      check(details.name == "Nickname");
      check(details.display_name == "Nickname");
    }
  }
  auto model = accepted_assertion();
  check(model.credential_unknown(bytes({10}), true).empty());
  check(model.retained_assertion().has_value());
  check(model.credential_unknown(bytes({10, 12}), true).empty());
  check(model.retained_assertion().has_value());
  effect<PasskeyUnknownCredential>(
      model.credential_unknown(bytes({10, 11}), true));
  check(!model.retained_assertion());
  model = accepted_assertion();
  check(model.credential_unknown(bytes({10, 11}), false).empty());
  check(!model.retained_assertion());
}

void original_cstrings_and_bounded_wire() {
  PasskeyRegistration create{bytes({1, 2}), -7, bytes({3, 4, 5}),
                              std::string("abc\0ignored", 11)};
  const auto size = passkey_registration_size(create);
  check(size == 14);
  std::vector<std::byte> packet(*size);
  PacketWriter writer(packet);
  check(write_passkey_registration(writer, create));
  check(writer.size() == *size);
  check(packet == bytes({1, 12, 2, 1, 2, 13, 3, 3, 4, 5, 97, 98, 99, 0}));
  for (std::size_t capacity = 0; capacity < packet.size(); ++capacity) {
    std::vector<std::byte> destination(capacity);
    PacketWriter limited(destination);
    check(!write_passkey_registration(limited, create));
    check(limited.failed());
    check(limited.size() <= capacity);
  }
  const auto [minimum, maximum] = std::pair{
      std::numeric_limits<std::int32_t>::min(),
      std::numeric_limits<std::int32_t>::max()};
  for (const auto algorithm : {-257, -7, 0, 1, minimum, maximum}) {
    create.algorithm = algorithm;
    std::vector<std::byte> storage(*passkey_registration_size(create));
    PacketWriter encoded(storage);
    check(write_passkey_registration(encoded, create));
    PacketReader parsed(encoded.bytes());
    check(parsed.read_byte() == 1);
    check(parsed.read_varuint32() == encoded.size() - parsed.cursor());
    const auto length = parsed.read_varuint32();
    check(parsed.read_bytes(length).size() == length);
    check(parsed.read_varint32() == algorithm);
    check(!parsed.failed());
  }
  PasskeyAssertion get{std::string("hi\0rest", 7), bytes({4, 5}), bytes({6}),
                       std::string("u\0x", 3), bytes({7, 8})};
  check(passkey_assertion_size(get) == 15);
  std::vector<std::byte> storage(*passkey_assertion_size(get));
  PacketWriter encoded(storage);
  check(write_passkey_assertion(encoded, get));
  check(storage == bytes({57, 13, 104, 105, 0, 2, 4, 5, 1, 6, 117, 0, 2, 7, 8}));
  for (std::size_t capacity = 0; capacity < storage.size(); ++capacity) {
    std::vector<std::byte> destination(capacity);
    PacketWriter limited(destination);
    check(!write_passkey_assertion(limited, get));
    check(limited.failed());
    check(limited.size() <= capacity);
  }
  std::array<std::byte, 1> challenge_request{};
  PacketWriter request(challenge_request);
  check(write_passkey_challenge_request(request));
  check(request.size() == 1 && challenge_request[0] == std::byte{46});
  std::vector<std::byte> wrapped{std::byte{3}, std::byte{1},
                                std::byte{2}, std::byte{3}, std::byte{99}};
  PacketReader challenge(wrapped);
  const auto decoded = read_passkey_challenge(challenge);
  check(decoded && *decoded == bytes({1, 2, 3}));
  check(challenge.cursor() == 4);
  check(challenge.read_byte() == 99);
  for (std::size_t limit = 0; limit < 4; ++limit) {
    PacketReader truncated(std::span<const std::byte>(wrapped).first(limit));
    check(!read_passkey_challenge(truncated));
    check(truncated.failed());
  }
}

std::vector<std::byte> hex_bytes(const std::string& input) {
  if (input == "-") return {};
  check(input.size() % 2 == 0);
  std::vector<std::byte> result;
  for (std::size_t index = 0; index < input.size(); index += 2) {
    result.push_back(static_cast<std::byte>(
        std::stoul(input.substr(index, 2), nullptr, 16)));
  }
  return result;
}

std::string wire_text(const std::string& input) {
  const auto value = hex_bytes(input);
  std::string result;
  for (const auto byte : value) {
    result.push_back(static_cast<char>(std::to_integer<unsigned char>(byte)));
  }
  return result;
}

int observe_wire() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream input(line);
    std::string kind;
    input >> kind;
    std::vector<std::byte> storage;
    if (kind == "create") {
      std::int32_t algorithm{};
      std::string id, key, text;
      input >> algorithm >> id >> key >> text;
      check(static_cast<bool>(input));
      const PasskeyRegistration value{
          hex_bytes(id), algorithm, hex_bytes(key), wire_text(text)};
      storage.resize(*passkey_registration_size(value));
      PacketWriter writer(storage);
      check(write_passkey_registration(writer, value));
    } else {
      check(kind == "get");
      std::string text, data, signature, user, id;
      input >> text >> data >> signature >> user >> id;
      check(static_cast<bool>(input));
      const PasskeyAssertion value{wire_text(text), hex_bytes(data),
                                   hex_bytes(signature), wire_text(user),
                                   hex_bytes(id)};
      storage.resize(*passkey_assertion_size(value));
      PacketWriter writer(storage);
      check(write_passkey_assertion(writer, value));
    }
    constexpr std::string_view digits = "0123456789abcdef";
    for (const auto byte : storage) {
      const auto value = std::to_integer<unsigned char>(byte);
      std::cout << digits[value >> 4] << digits[value & 15];
    }
    std::cout << '\n';
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--observe-wire") {
    return observe_wire();
  }
  challenge_and_request_lifetimes();
  callback_matrix();
  link_gates_and_profile_lifetime();
  capability_failure_reset_and_retry();
  reset_captures_owner_after_browser_effect();
  advisories_are_gated_by_retained_values();
  original_cstrings_and_bounded_wire();
  std::cout << "passkey-core-checks=" << checks << '\n';
}
