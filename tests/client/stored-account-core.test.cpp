#include "core/stored_account.hpp"
#include "net/stored_account_ingress.hpp"

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;
namespace net = florr::client::net;

namespace {

struct Fixture {
  std::vector<std::string> events;
  bool fail_initialize{};
  bool fail_remove{};
  unsigned mode{1};
  bool pending{true};
  core::StoredAccountFields initial{
      "old-provider", "old-first", "old-second", 7.0, "old-aux", ""};
  bool initial_present{};

  struct Resource final : core::StoredAccountResource {
    std::vector<std::string>& events;
    std::string source;
    Resource(std::vector<std::string>& events, std::string_view source)
        : events(events), source(source) {
      events.push_back("create:" + this->source);
    }
    ~Resource() override { events.push_back("destroy:" + source); }
  };

  core::LocalStorageHost storage_host() {
    return {
        this, [](void*) { return true; },
        [](void*, std::string_view) -> std::optional<std::string> {
          return std::nullopt;
        },
        [](void*, std::string_view, std::string_view) {
          assert(false && "No persistence implementation is supplied");
        },
        [](void* context, std::string_view key) {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.push_back("remove:" + std::string(key));
#if defined(__cpp_exceptions)
          if (fixture.fail_remove) throw std::runtime_error("remove");
#endif
        }};
  }

  core::StoredAccountCapabilities capabilities() {
    return {
        this,
        [](void* context, core::StoredAccountOwner& owner, core::LocalStorage&) {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.emplace_back("initialize");
          if (fixture.initial_present)
            owner.install_initialized(fixture.initial);
#if defined(__cpp_exceptions)
          if (fixture.fail_initialize) throw std::runtime_error("initialize");
#endif
        },
        [](void*, const core::StoredAccountFields&) -> std::string {
#if defined(__cpp_exceptions)
          throw std::runtime_error("unrecovered-persistence-capability");
#else
          __builtin_trap();
#endif
        },
        [](void* context, std::string_view source)
            -> std::unique_ptr<core::StoredAccountResource> {
          auto& fixture = *static_cast<Fixture*>(context);
          return std::make_unique<Resource>(fixture.events, source);
        }};
  }

  core::StoredAccountLoginCleanup cleanup() {
    return {
        this,
        [](void* context) noexcept {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.emplace_back("clear-sign-in");
          if (fixture.mode == 1) fixture.mode = 0;
        },
        [](void* context) noexcept {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.events.emplace_back("clear-pending");
          fixture.pending = false;
        }};
  }
};

void scalar_normalization() {
  for (const auto bits : {std::uint64_t{0}, std::uint64_t{1},
                          std::uint64_t{0x8000000000000000},
                          std::uint64_t{0x7ff0000000000000},
                          std::uint64_t{0xfff0000000000000},
                          std::uint64_t{0x7ff8000000001234}}) {
    assert(std::bit_cast<std::uint64_t>(core::normalize_stored_account_scalar(
               std::bit_cast<double>(bits))) == 0);
  }
  for (const double value :
       {1.0, -2.0, std::numeric_limits<double>::min(),
        -std::numeric_limits<double>::min(),
        std::numeric_limits<double>::max()})
    assert(std::bit_cast<std::uint64_t>(
               core::normalize_stored_account_scalar(value)) ==
           std::bit_cast<std::uint64_t>(value));
}

void owns_partial_parsed_fields() {
  std::vector<std::byte> bytes;
  for (const auto byte : std::string("passkey\0fixtur", 14))
    bytes.push_back(static_cast<std::byte>(byte));
  net::PacketReader reader(bytes);
  const auto result = net::parse_stored_account_ingress(reader);
  assert(!result.complete);
  assert(reader.cursor() == bytes.size());
  assert(result.fields.provider == "passkey");
  assert(result.fields.credential == "fixtur");
  assert(result.fields.additional_credential.empty());
  assert(result.fields.retained_value == 0.0);
  bytes.assign(bytes.size(), std::byte{});
  assert(result.fields.provider == "passkey");
  assert(result.fields.credential == "fixtur");
}

void success_and_skip() {
  Fixture fixture;
  core::LocalStorage storage(fixture.storage_host());
  core::StoredAccountOwner owner(storage, fixture.capabilities());
  const core::StoredAccountFields fields{
      "passkey", "first", "second", 1.25, "aux", ""};
  owner.apply_ingress(fields, true, {});
  assert(!owner.initialized() && !owner.account());
  assert(fixture.events.empty());
  owner.apply_ingress(fields, false, fixture.cleanup());
  assert(owner.initialized() && owner.account());
  assert(owner.account()->fields.credential == "first");
  assert(owner.account()->fields.additional_credential == "second");
  assert(owner.account()->fields.retained_value == 1.25);
  assert(fixture.mode == 0 && !fixture.pending);
  assert((fixture.events == std::vector<std::string>{
                                "initialize",
                                "remove:oauth2_data_DO_NOT_SHARE",
                                "clear-sign-in", "clear-pending"}));
  fixture.mode = 2;
  fixture.pending = true;
  fixture.events.clear();
  owner.apply_ingress(fields, false, fixture.cleanup());
  assert(fixture.mode == 2 && !fixture.pending);
  assert(fixture.events.front() == "remove:oauth2_data_DO_NOT_SHARE");
}

void resource_lifetime() {
  Fixture fixture;
  core::LocalStorage storage(fixture.storage_host());
  core::StoredAccountOwner owner(storage, fixture.capabilities());
  core::StoredAccountFields fields{
      "passkey", "first", "second", 2.0, std::string("aux\0tail", 8),
      std::string("a\0tail", 6)};
  owner.apply_ingress(fields, false, fixture.cleanup());
  assert(owner.account()->fields.auxiliary == "aux");
  assert(owner.account()->fields.resource_source == "a");
  const auto* resource = owner.account()->resource.get();
  fixture.events.clear();
  owner.apply_ingress(fields, false, fixture.cleanup());
  assert(owner.account()->resource.get() == resource);
  assert(fixture.events.front() == "remove:oauth2_data_DO_NOT_SHARE");
  fields.resource_source = "b";
  fixture.events.clear();
  owner.apply_ingress(fields, false, fixture.cleanup());
  assert(fixture.events[0] == "destroy:a");
  assert(fixture.events[1] == "create:b");
  fields.resource_source.clear();
  fixture.events.clear();
  owner.apply_ingress(fields, false, fixture.cleanup());
  assert(!owner.account()->resource);
  assert(fixture.events[0] == "destroy:b");
}

void failures_do_not_complete() {
#if defined(__cpp_exceptions)
  Fixture fixture;
  core::LocalStorage storage(fixture.storage_host());
  core::StoredAccountOwner owner(storage, fixture.capabilities());
  const core::StoredAccountFields fields{
      "passkey", "first", "second", 3.0, "aux", ""};
  fixture.initial_present = true;
  fixture.fail_initialize = true;
  try {
    owner.apply_ingress(fields, false, fixture.cleanup());
    assert(false);
  } catch (const std::runtime_error& error) {
    assert(std::string_view(error.what()) == "initialize");
  }
  assert(!owner.initialized());
  assert(owner.account()->fields.provider == "old-provider");
  assert(fixture.mode == 1 && fixture.pending);
  fixture.fail_initialize = false;
  fixture.fail_remove = true;
  try {
    owner.apply_ingress(fields, false, fixture.cleanup());
    assert(false);
  } catch (const std::runtime_error& error) {
    assert(std::string_view(error.what()) == "remove");
  }
  assert(owner.initialized());
  assert(owner.account()->fields.provider == "passkey");
  assert(fixture.mode == 1 && fixture.pending);
  auto nonpasskey = fields;
  nonpasskey.provider = "unresolved-provider";
  fixture.fail_remove = false;
  try {
    owner.apply_ingress(nonpasskey, false, fixture.cleanup());
    assert(false);
  } catch (const std::runtime_error& error) {
    assert(std::string_view(error.what()) ==
           "unrecovered-persistence-capability");
  }
  assert(owner.account()->fields.provider == "unresolved-provider");
  assert(fixture.mode == 1 && fixture.pending);
#endif
}

}  // namespace

int main() {
  scalar_normalization();
  owns_partial_parsed_fields();
  success_and_skip();
  resource_lifetime();
  failures_do_not_complete();
}
