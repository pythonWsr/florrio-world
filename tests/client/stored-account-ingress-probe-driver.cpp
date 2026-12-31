#include "core/stored_account.hpp"
#include "net/stored_account_ingress.hpp"

#include <bit>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;
namespace net = florr::client::net;

namespace {

std::vector<std::byte> decode(std::string_view token) {
  assert(token.starts_with('+') && token.size() % 2 == 1);
  token.remove_prefix(1);
  std::vector<std::byte> result;
  for (std::size_t at = 0; at < token.size(); at += 2) {
    unsigned byte{};
    const auto parsed = std::from_chars(
        token.data() + at, token.data() + at + 2, byte, 16);
    assert(parsed.ec == std::errc{});
    result.push_back(static_cast<std::byte>(byte));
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

struct Fixture {
  bool initialize_with_storage{};
  bool old{};
  bool fail{};
  unsigned mode{1};
  bool pending{true};
  std::vector<std::string> events;

  core::LocalStorageHost storage_host() {
    return {
        this,
        [](void* context) {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.emplace_back("\"capability\"");
          return true;
        },
        [](void* context, std::string_view key)
            -> std::optional<std::string> {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.push_back("{\"get\":\"" + std::string(key) + "\"}");
          return std::nullopt;
        },
        [](void*, std::string_view, std::string_view) {
          throw std::runtime_error("unexpected-storage-write");
        },
        [](void* context, std::string_view key) {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.push_back("{\"remove\":\"" + std::string(key) + "\"}");
          if (fixture.fail)
            throw std::runtime_error("synthetic-storage-failure");
        }};
  }

  core::StoredAccountCapabilities capabilities() {
    return {
        this,
        [](void* context, core::StoredAccountOwner& owner,
           core::LocalStorage& storage) {
          auto& fixture = *static_cast<Fixture*>(context);
          if (fixture.initialize_with_storage) {
            owner.install_initialized(std::nullopt);
            storage.remove("oauth2_token_DO_NOT_SHARE");
            assert(!storage.read(core::stored_account_key));
          }
          if (fixture.old) {
            owner.install_initialized(core::StoredAccountFields{
                "old-provider", "old-first", "old-second", 7.0, "old-aux", ""});
          }
        },
        [](void*, const core::StoredAccountFields&) -> std::string {
          throw std::runtime_error("unrecovered-persistence-capability");
        },
        [](void*, std::string_view)
            -> std::unique_ptr<core::StoredAccountResource> {
          throw std::runtime_error("unrecovered-resource-capability");
        }};
  }

  core::StoredAccountLoginCleanup cleanup() {
    return {
        this,
        [](void* context) noexcept {
          auto& fixture = *static_cast<Fixture*>(context);
          if (fixture.mode == 1) fixture.mode = 0;
        },
        [](void* context) noexcept {
          static_cast<Fixture*>(context)->pending = false;
        }};
  }
};

std::string snapshot(const core::StoredAccountOwner& owner,
                     const Fixture& fixture) {
  std::ostringstream out;
  const auto* fields = owner.account() ? &owner.account()->fields : nullptr;
  out << "{\"present\":" << (fields ? 1 : 0) << ",\"strings\":[";
  const std::string empty;
  bool separator = false;
  for (const auto* text :
       {fields ? &fields->provider : &empty,
        fields ? &fields->credential : &empty,
        fields ? &fields->additional_credential : &empty,
        fields ? &fields->auxiliary : &empty,
        fields ? &fields->resource_source : &empty}) {
    if (separator) out << ',';
    separator = true;
    out << '"' << hex(*text) << '"';
  }
  out << "],\"scalar\":\"" << std::hex
      << (fields ? std::bit_cast<std::uint64_t>(fields->retained_value) : 0)
      << std::dec << "\",\"mode\":" << fixture.mode
      << ",\"pending\":" << (fixture.pending ? 1 : 0)
      << ",\"initialized\":" << (owner.initialized() ? 1 : 0) << '}';
  return out.str();
}

}  // namespace

int main() {
  unsigned initialized, old, fail, mode, skip;
  std::string token;
  while (std::cin >> initialized >> old >> fail >> mode >> skip >> token) {
    Fixture fixture;
    fixture.initialize_with_storage = !initialized;
    fixture.old = old != 0;
    fixture.fail = fail != 0;
    fixture.mode = mode;
    core::LocalStorage storage(fixture.storage_host());
    core::StoredAccountOwner owner(storage, fixture.capabilities());
    if (initialized) owner.ensure_initialized();
    const auto before = snapshot(owner, fixture);
    const auto bytes = decode(token);
    net::PacketReader reader(bytes);
    assert(reader.read_byte() == 28);
    const auto ingress = net::parse_stored_account_ingress(reader);
    std::string error;
    try {
      owner.apply_ingress(ingress.fields, skip != 0, fixture.cleanup());
    } catch (const std::runtime_error& caught) {
      error = caught.what();
    }
    std::cout << "{\"before\":" << before
              << ",\"after\":" << snapshot(owner, fixture)
              << ",\"cursor\":" << reader.cursor()
              << ",\"bit\":" << reader.bit_cursor()
              << ",\"payloadBytes\":" << bytes.size() << ",\"events\":[";
    bool separator = false;
    for (const auto& event : fixture.events) {
      if (separator) std::cout << ',';
      separator = true;
      std::cout << event;
    }
    std::cout << "],\"error\":";
    if (error.empty())
      std::cout << "null";
    else
      std::cout << '"' << error << '"';
    std::cout << "}\n";
  }
}
