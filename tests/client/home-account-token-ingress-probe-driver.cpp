#include "core/local_storage.hpp"
#include "net/home_account_token_ingress.hpp"
#include "net/home_socket_open.hpp"

#include <cassert>
#include <charconv>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace core = florr::client::core;
namespace net = florr::client::net;

std::string decode(std::string_view value) {
  assert(value.starts_with('+') && value.size() % 2 == 1);
  value.remove_prefix(1);
  std::string result;
  for (std::size_t at = 0; at < value.size(); at += 2) {
    unsigned byte{};
    const auto parsed = std::from_chars(
        value.data() + at, value.data() + at + 2, byte, 16);
    assert(parsed.ec == std::errc{});
    result.push_back(static_cast<char>(byte));
  }
  return result;
}

std::string hex(std::string_view value) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  for (const unsigned char byte : value) {
    result.push_back(digits[byte >> 4]);
    result.push_back(digits[byte & 15]);
  }
  return result;
}

std::string optional_json(const std::optional<std::string>& value) {
  return value ? "\"" + hex(*value) + "\"" : "null";
}

struct Fixture {
  bool available{};
  unsigned failure{};
  net::PacketReader* reader{};
  std::optional<std::string> browser;
  std::vector<std::string> events;

  void event(std::string kind, unsigned fault = 0) {
    const auto cursor = reader ? reader->cursor() : 0;
    const auto bit = reader ? reader->bit_cursor() : 0;
    events.push_back(kind + ":" + std::to_string(cursor) + ":" +
                     std::to_string(bit));
    if (fault && failure == fault)
      throw std::runtime_error("declared-storage-failure");
  }

  core::LocalStorageHost host() {
    return {this,
        [](void* raw) {
          auto& self = *static_cast<Fixture*>(raw);
          self.event("available", 1);
          return self.available;
        },
        [](void* raw, std::string_view key) {
          assert(key == net::home_account_token_key);
          auto& self = *static_cast<Fixture*>(raw);
          self.event("read");
          return self.browser && !self.browser->empty()
              ? self.browser : std::nullopt;
        },
        [](void* raw, std::string_view key, std::string_view value) {
          assert(key == net::home_account_token_key);
          auto& self = *static_cast<Fixture*>(raw);
          self.event("write:" + hex(value), 2);
          self.browser = value;
        },
        [](void*, std::string_view) { __builtin_trap(); }};
  }

  void write_events(std::ostream& out) const {
    out << '[';
    for (std::size_t index = 0; index < events.size(); ++index) {
      if (index) out << ',';
      out << '"' << events[index] << '"';
    }
    out << ']';
  }
};
}  // namespace

int main() {
  unsigned available, present, prime, action_count;
  std::string initial;
  while (std::cin >> available >> present >> prime >> action_count >> initial) {
    Fixture fixture;
    fixture.available = available != 0;
    if (present) fixture.browser = decode(initial);
    core::LocalStorage storage(fixture.host());
    if (prime) (void)storage.read(net::home_account_token_key);
    std::cout << "{\"dispatches\":[";
    bool separator = false;
    for (unsigned action = 0; action < action_count; ++action) {
      unsigned cursor, bit, skip, calls, failure;
      std::string encoded;
      std::cin >> cursor >> bit >> skip >> calls >> failure >> encoded;
      const auto payload = decode(encoded);
      net::PacketReader reader(
          std::as_bytes(std::span(payload.data(), payload.size())), cursor, bit);
      fixture.reader = &reader;
      fixture.failure = failure;
      for (unsigned call = 0; call < calls; ++call) {
        fixture.events.clear();
        bool failed = false;
        try {
          assert(reader.read_varuint32() == 91);
          const auto message = net::parse_home_account_token_ingress(reader);
          net::apply_home_account_token_ingress(storage, message, skip != 0);
        } catch (const std::runtime_error& error) {
          assert(std::string_view(error.what()) == "declared-storage-failure");
          failed = true;
        }
        if (separator) std::cout << ',';
        separator = true;
        std::cout << "{\"cursor\":" << reader.cursor()
                  << ",\"bit\":" << reader.bit_cursor()
                  << ",\"failed\":" << (failed ? "true" : "false")
                  << ",\"events\":";
        fixture.write_events(std::cout);
        std::cout << ",\"tail\":\""
                  << hex(std::string_view(payload).substr(reader.cursor()))
                  << "\"}";
      }
      fixture.reader = nullptr;
    }
    fixture.failure = 0;
    fixture.events.clear();
    const auto cached = storage.read(net::home_account_token_key);
    std::cout << "],\"cached\":" << optional_json(cached)
              << ",\"browser\":" << optional_json(fixture.browser)
              << ",\"readEvents\":";
    fixture.write_events(std::cout);
    std::cout << "}\n";
  }
}
