#include "core/local_storage.hpp"
#include "net/home_socket_open.hpp"
#include "net/packet_reader.hpp"

#include <cassert>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace core = florr::client::core;
namespace net = florr::client::net;

struct Fixture {
  net::HomeConnectionPhase phase{net::HomeConnectionPhase::connecting};
  bool available{true};
  bool socket_present{true};
  bool ready{true};
  bool sent{};
  std::optional<std::string> external;
  std::string failure;
  std::vector<std::string> events;
  std::vector<std::byte> packet;

  void effect(std::string name) {
    events.push_back(name + ":" + std::to_string(static_cast<int>(phase)));
#if defined(__cpp_exceptions)
    if (name == failure) throw std::runtime_error(name);
#endif
  }

  core::LocalStorageHost host() {
    return {this,
        [](void* raw) {
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.effect("available");
          return fixture.available;
        },
        [](void* raw, std::string_view key) {
          assert(key == net::home_account_token_key);
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.effect("read");
          return fixture.external;
        },
        [](void*, std::string_view, std::string_view) { __builtin_trap(); },
        [](void*, std::string_view) { __builtin_trap(); }};
  }

  net::HomeSocketOpenEffects effects(bool consumer = true) {
    return {this,
        [](void* raw) { return static_cast<Fixture*>(raw)->socket_present; },
        [](void* raw) {
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.effect("ready");
          return fixture.ready;
        },
        [](void* raw, std::span<const std::byte> hello) {
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.packet.assign(hello.begin(), hello.end());
          fixture.effect("attempt");
          return fixture.sent;
        },
        consumer ? [](void* raw) {
          static_cast<Fixture*>(raw)->effect("notify");
        } : static_cast<void (*)(void*)>(nullptr)};
  }
};

void fresh_reads_at_open_and_notifies_after_attempt() {
  for (const bool sent : {false, true}) {
    Fixture fixture;
    fixture.sent = sent;
    fixture.external = "current-account";
    core::LocalStorage storage(fixture.host());
    const auto result = net::dispatch_home_socket_open(
        fixture.phase, {}, storage, fixture.effects());
    assert(result.sent == sent && result.notified);
    assert(fixture.phase == net::HomeConnectionPhase::open);
    const std::vector<std::string> expected{
        "available:1", "read:1", "ready:1", "attempt:1", "notify:2"};
    assert(fixture.events == expected);
    net::PacketReader packet(fixture.packet);
    assert(packet.read_byte() == 48);
    (void)packet.read_cstring();
    assert(packet.read_cstring() == "current-account");
    assert(!packet.failed());
  }
}

void resume_ignores_storage_and_prior_phase_does_not_guard_send() {
  for (const auto phase : {net::HomeConnectionPhase::inactive,
                          net::HomeConnectionPhase::connecting,
                          net::HomeConnectionPhase::open}) {
    Fixture fixture;
    fixture.phase = phase;
    fixture.socket_present = true;
    fixture.sent = true;
    fixture.failure = "available";
    core::LocalStorage storage(fixture.host());
    const auto result = net::dispatch_home_socket_open(
        fixture.phase, std::string_view("\0tail", 5), storage, fixture.effects());
    const auto number = std::to_string(static_cast<int>(phase));
    assert(fixture.events.front() == "ready:" + number);
    assert(fixture.packet == (std::vector{std::byte{49}, std::byte{}}));
    assert(result.notified == (phase == net::HomeConnectionPhase::connecting));
    assert(fixture.phase == (result.notified ? net::HomeConnectionPhase::open
                                           : phase));
  }
}

void shared_storage_cache_and_optional_consumer() {
  Fixture fixture;
  fixture.external = "first";
  fixture.socket_present = true;
  fixture.sent = true;
  core::LocalStorage storage(fixture.host());
  assert(storage.read(net::home_account_token_key) == "first");
  fixture.external = "changed-outside-cache";
  fixture.events.clear();
  const auto result = net::dispatch_home_socket_open(
      fixture.phase, {}, storage, fixture.effects(false));
  assert(!result.notified && fixture.phase == net::HomeConnectionPhase::open);
  assert((fixture.events == std::vector<std::string>{"ready:1", "attempt:1"}));
  net::PacketReader packet(fixture.packet);
  assert(packet.read_byte() == 48);
  (void)packet.read_cstring();
  assert(packet.read_cstring() == "first");
}

void absent_socket_skips_ready_and_send_but_opens() {
  Fixture fixture;
  fixture.socket_present = false;
  core::LocalStorage storage(fixture.host());
  const auto result = net::dispatch_home_socket_open(
      fixture.phase, {}, storage, fixture.effects());
  assert(!result.sent && result.notified);
  assert(fixture.phase == net::HomeConnectionPhase::open);
  assert((fixture.events == std::vector<std::string>{
      "available:1", "read:1", "notify:2"}));
}

void unready_socket_skips_send_but_opens() {
  Fixture fixture;
  fixture.ready = false;
  core::LocalStorage storage(fixture.host());
  const auto result = net::dispatch_home_socket_open(
      fixture.phase, "resume", storage, fixture.effects());
  assert(!result.sent && result.notified && fixture.packet.empty());
  assert(fixture.phase == net::HomeConnectionPhase::open);
  assert((fixture.events == std::vector<std::string>{"ready:1", "notify:2"}));
}

void throwing_effects_keep_original_partial_state() {
#if defined(__cpp_exceptions)
  for (const auto* failure : {"available", "read", "ready", "attempt", "notify"}) {
    Fixture fixture;
    fixture.failure = failure;
    fixture.sent = true;
    fixture.external = "account";
    core::LocalStorage storage(fixture.host());
    try {
      (void)net::dispatch_home_socket_open(
          fixture.phase, {}, storage, fixture.effects());
      assert(false);
    } catch (const std::runtime_error& error) {
      assert(std::string_view(error.what()) == failure);
    }
    assert(fixture.phase == (fixture.failure == "notify"
        ? net::HomeConnectionPhase::open : net::HomeConnectionPhase::connecting));
  }
#endif
}
}  // namespace

int main() {
  fresh_reads_at_open_and_notifies_after_attempt();
  resume_ignores_storage_and_prior_phase_does_not_guard_send();
  shared_storage_cache_and_optional_consumer();
  absent_socket_skips_ready_and_send_but_opens();
  unready_socket_skips_send_but_opens();
  throwing_effects_keep_original_partial_state();
}
