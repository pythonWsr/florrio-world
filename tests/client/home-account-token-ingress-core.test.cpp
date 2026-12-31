#include "core/local_storage.hpp"
#include "net/home_account_token_ingress.hpp"
#include "net/home_socket_open.hpp"

#include <array>
#include <cassert>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace core = florr::client::core;
namespace net = florr::client::net;

struct Fixture {
  std::optional<std::string> browser_value{"old"};
  bool fail{};
  std::vector<std::string> events;
  net::PacketReader* reader{};

  core::LocalStorageHost host() {
    return {this,
        [](void* raw) {
          auto& self = *static_cast<Fixture*>(raw);
          self.events.emplace_back("available");
          return true;
        },
        [](void* raw, std::string_view key) {
          assert(key == net::home_account_token_key);
          auto& self = *static_cast<Fixture*>(raw);
          self.events.emplace_back("read");
          return self.browser_value;
        },
        [](void* raw, std::string_view key, std::string_view value) {
          assert(key == net::home_account_token_key);
          auto& self = *static_cast<Fixture*>(raw);
          assert(self.reader && self.reader->remaining() == 0);
          self.events.emplace_back("write");
#if defined(__cpp_exceptions)
          if (self.fail) throw std::runtime_error("storage-write");
#endif
          self.browser_value = value;
        },
        [](void*, std::string_view) { __builtin_trap(); }};
  }
};

void missing_nul_retains_an_owned_value_and_consumes_input() {
  Fixture fixture;
  core::LocalStorage storage(fixture.host());
  std::array bytes{std::byte{'n'}, std::byte{'e'}, std::byte{'w'}};
  net::PacketReader reader(bytes);
  fixture.reader = &reader;
  const auto message = net::parse_home_account_token_ingress(reader);
  assert(message.value == "new" && !message.complete);
  assert(!reader.failed());
  assert(reader.cursor() == bytes.size() && reader.remaining() == 0);
  bytes[0] = std::byte{'x'};
  net::apply_home_account_token_ingress(storage, message, false);
  assert(fixture.browser_value == "new");
  assert((fixture.events == std::vector<std::string>{"available", "write"}));
}

void empty_and_missing_values_both_reach_the_effect() {
  for (const bool terminated : {false, true}) {
    Fixture fixture;
    core::LocalStorage storage(fixture.host());
    const std::array bytes{std::byte{}};
    net::PacketReader reader(std::span(bytes).first(terminated ? 1 : 0));
    fixture.reader = &reader;
    const auto message = net::parse_home_account_token_ingress(reader);
    assert(message.value.empty() && message.complete == terminated);
    assert(!reader.failed());
    net::apply_home_account_token_ingress(storage, message, false);
    assert(fixture.browser_value == "");
  }
}

void alignment_and_nul_leave_the_following_record() {
  const std::array bytes{std::byte{255}, std::byte{'a'}, std::byte{},
                         std::byte{91}, std::byte{'b'}, std::byte{}};
  net::PacketReader reader(bytes, 0, 7);
  const auto first = net::parse_home_account_token_ingress(reader);
  assert(first.complete && first.value == "a");
  assert(reader.cursor() == 3 && reader.bit_cursor() == 0);
  assert(reader.read_varuint32() == 91);
  const auto second = net::parse_home_account_token_ingress(reader);
  assert(second.complete && second.value == "b" && reader.remaining() == 0);
}

void skipped_input_is_parsed_without_touching_storage() {
  Fixture fixture;
  core::LocalStorage storage(fixture.host());
  const std::array bytes{std::byte{'n'}};
  net::PacketReader reader(bytes);
  const auto message = net::parse_home_account_token_ingress(reader);
  net::apply_home_account_token_ingress(storage, message, true);
  assert(reader.cursor() == 1 && !message.complete);
  assert(fixture.events.empty() && fixture.browser_value == "old");
}

void failed_write_keeps_new_cache_and_suppresses_repeat() {
#if defined(__cpp_exceptions)
  Fixture fixture;
  core::LocalStorage storage(fixture.host());
  assert(storage.read(net::home_account_token_key) == "old");
  fixture.events.clear();
  const std::array bytes{std::byte{'n'}, std::byte{'e'}, std::byte{'w'}};
  net::PacketReader reader(bytes);
  fixture.reader = &reader;
  const auto message = net::parse_home_account_token_ingress(reader);
  fixture.fail = true;
  try {
    net::apply_home_account_token_ingress(storage, message, false);
    assert(false);
  } catch (const std::runtime_error& error) {
    assert(std::string_view(error.what()) == "storage-write");
  }
  assert(fixture.browser_value == "old");
  assert(storage.read(net::home_account_token_key) == "new");
  net::apply_home_account_token_ingress(storage, message, false);
  assert((fixture.events == std::vector<std::string>{"write"}));
#endif
}
}  // namespace

int main() {
  missing_nul_retains_an_owned_value_and_consumes_input();
  empty_and_missing_values_both_reach_the_effect();
  alignment_and_nul_leave_the_following_record();
  skipped_input_is_parsed_without_touching_storage();
  failed_write_keeps_new_cache_and_suppresses_repeat();
}
