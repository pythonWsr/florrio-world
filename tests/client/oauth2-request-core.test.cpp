#include "core/oauth2_callback.hpp"
#include "core/oauth2_provider.hpp"
#include "net/identity_operation.hpp"
#include "net/oauth2_request.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;
namespace net = florr::client::net;

namespace {

void application_field_order_and_embedded_terminators() {
  const std::string provider{"discord\0unused", 14};
  const std::string code{"code\0unused", 11};
  const net::OAuth2LoginRequest request{
      provider, code, "https://fixture.invalid/callback", "extra"};
  constexpr char expected_bytes[] =
      "\x18" "discord\0code\0extra\0https://fixture.invalid/callback";
  const std::string_view expected{expected_bytes, sizeof(expected_bytes)};
  assert(net::oauth2_login_request_size(request) == expected.size());
  std::vector<std::byte> bytes(expected.size());
  net::PacketWriter writer(bytes);
  assert(net::write_oauth2_login_request(writer, request));
  assert(writer.size() == expected.size());
  for (std::size_t at = 0; at < expected.size(); ++at)
    assert(writer.bytes()[at] == static_cast<std::byte>(expected[at]));
}

void every_capacity_is_bounded_and_failure_does_not_rearm_identity() {
  const net::OAuth2LoginRequest request{"appleid", "", "redirect", ""};
  const auto size = *net::oauth2_login_request_size(request);
  for (std::size_t capacity = 0; capacity <= size; ++capacity) {
    std::vector<std::byte> bytes(capacity + 2, std::byte{0x7a});
    net::PacketWriter writer(std::span(bytes).subspan(1, capacity));
    net::IdentityOperation operation;
    const auto decision = operation.submit({false, true, false, false, true});
    assert(decision.primary == net::IdentityAction::initialize);
    assert(decision.submit_oauth2_login);
    assert(net::write_oauth2_login_request(writer, request) == (capacity == size));
    assert(writer.failed() == (capacity < size));
    assert(writer.size() <= capacity);
    assert(bytes.front() == std::byte{0x7a} && bytes.back() == std::byte{0x7a});
    assert(operation.submitted());
    assert(operation.submit({false, true, false, false, true}).primary ==
           net::IdentityAction::none);
  }
}

void callback_to_identity_keeps_owned_values_and_original_order() {
  struct Host {
    bool cleaned{};
    std::string code{"fixture-code"};
  } host;
  core::OAuth2CallbackHost effects{
      &host,
      [](void*) { return std::optional<std::string>{"fixture-state"}; },
      [](void* context, core::OAuth2QueryValue value) {
        return std::optional<std::string>{
            value == core::OAuth2QueryValue::state ? "fixture-state"
                : static_cast<Host*>(context)->code};
      },
      [](void*, std::string_view url) {
        return url == "https://florr.io/?oauth2=appleid";
      },
      [](void* context) { static_cast<Host*>(context)->cleaned = true; }};
  core::OAuth2StartupCallbacks startup;
  assert(startup.consume(effects,
      core::oauth2_provider(core::OAuth2ProviderKind::discord),
      core::oauth2_provider(core::OAuth2ProviderKind::appleid)));
  host.code = "modified";
  assert(host.cleaned);
  const auto& pending = *startup.pending();
  net::IdentityOperation operation;
  const auto decision = operation.submit({false, true, false, false, true});
  assert(decision.primary == net::IdentityAction::initialize);
  assert(decision.submit_oauth2_login);
  std::array<std::byte, 1> initialize{};
  net::PacketWriter first(initialize);
  assert(net::write_initialize_command(first));
  assert(first.bytes().front() == std::byte{27});
  std::array<std::byte, 128> login{};
  net::PacketWriter second(login);
  assert(net::write_oauth2_login_request(second, {
      pending.provider, pending.code, pending.redirect_uri, pending.additional}));
  net::PacketReader reader(second.bytes());
  assert(reader.read_byte() == 24);
  assert(reader.read_cstring() == "appleid");
  assert(reader.read_cstring() == "fixture-code");
  assert(reader.read_cstring().empty());
  assert(reader.read_cstring() ==
         "https://oauth2.florr.io/callback?oauth2=appleid");
  assert(!reader.failed() && reader.remaining() == 0);
}

}  // namespace

int main() {
  application_field_order_and_embedded_terminators();
  every_capacity_is_bounded_and_failure_does_not_rearm_identity();
  callback_to_identity_keeps_owned_values_and_original_order();
}
