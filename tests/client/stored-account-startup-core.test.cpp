#include "core/stored_account_startup.hpp"

#include "core/base64_record.hpp"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;

namespace {

std::vector<std::byte> record(std::string_view provider = "fixture-provider",
                              std::string_view source = "") {
  std::vector<std::byte> bytes;
  const auto text = [&](std::string_view value) {
    for (const unsigned char character : value)
      bytes.push_back(static_cast<std::byte>(character));
    bytes.push_back(std::byte{});
  };
  text(provider);
  text("fixture-first");
  text("fixture-second");
  text("fixture-aux");
  const auto scalar = std::bit_cast<std::uint64_t>(17.25);
  for (unsigned shift = 0; shift < 64; shift += 8)
    bytes.push_back(static_cast<std::byte>((scalar >> shift) & 255u));
  text(source);
  for (unsigned shift = 0; shift < 32; shift += 8)
    bytes.push_back(static_cast<std::byte>((0x87654321u >> shift) & 255u));
  return bytes;
}

struct Fixture {
  bool available{true};
  std::string failure;
  std::optional<bool> declared_verdict;
  std::map<std::string, std::string, std::less<>> storage;
  std::vector<std::string> events;
  unsigned verifications{};
  core::StoredAccountOwner* owner{};
  core::StoredAccountStartup* startup{};

  struct Resource final : core::StoredAccountResource {
    std::vector<std::string>& events;
    explicit Resource(std::vector<std::string>& events) : events(events) {
      events.emplace_back("resource-create");
    }
    ~Resource() override { events.emplace_back("resource-destroy"); }
  };

  void effect(std::string_view value) {
    events.emplace_back(value);
#if defined(__cpp_exceptions)
    if (failure == value) throw std::runtime_error(std::string(value));
#endif
  }

  core::LocalStorageHost storage_host() {
    return {
        this,
        [](void* context) {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.effect("available");
          return fixture.available;
        },
        [](void* context, std::string_view key)
            -> std::optional<std::string> {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.effect("read");
          const auto value = fixture.storage.find(key);
          if (value == fixture.storage.end() || value->second.empty())
            return std::nullopt;
          return value->second;
        },
        [](void*, std::string_view, std::string_view) { __builtin_trap(); },
        [](void* context, std::string_view key) {
          auto& fixture = *static_cast<Fixture*>(context);
          if (key == core::legacy_account_key) {
            assert(fixture.owner && !fixture.owner->account());
            fixture.effect("remove-legacy");
          } else {
            assert(key == core::stored_account_key);
            assert(fixture.owner && !fixture.owner->account());
            fixture.effect("remove-stored");
          }
          fixture.storage.erase(std::string(key));
        }};
  }

  core::StoredAccountVerification verification() {
    return {
        this,
        [](void* context, const core::StoredAccount& account,
           std::span<const std::byte> decoded) {
          auto& fixture = *static_cast<Fixture*>(context);
          ++fixture.verifications;
          assert(fixture.owner && !fixture.owner->initialized());
          assert(fixture.owner->account());
          assert(&*fixture.owner->account() == &account);
          assert(!decoded.empty() || account.fields.provider.empty());
          fixture.effect("verify-required-boundary");
          // Predetermined interface verdicts are not a verification algorithm.
          if (!fixture.declared_verdict) __builtin_trap();
          return *fixture.declared_verdict;
        }};
  }

  core::StoredAccountCapabilities capabilities(
      core::StoredAccountStartup& initializer) {
    startup = &initializer;
    return {
        this,
        [](void* context, core::StoredAccountOwner& owner,
           core::LocalStorage& storage) {
          static_cast<Fixture*>(context)->startup->initialize(owner, storage);
        },
        [](void*, const core::StoredAccountFields&) -> std::string {
          __builtin_trap();
        },
        [](void* context, std::string_view)
            -> std::unique_ptr<core::StoredAccountResource> {
          auto& fixture = *static_cast<Fixture*>(context);
          return std::make_unique<Resource>(fixture.events);
        }};
  }
};

void parses_owned_record() {
  auto bytes = record();
  auto parsed = core::parse_stored_account_record(bytes);
  assert(parsed.complete && parsed.consumed == bytes.size());
  assert(parsed.fields.provider == "fixture-provider");
  assert(parsed.fields.credential == "fixture-first");
  assert(parsed.fields.additional_credential == "fixture-second");
  assert(parsed.fields.auxiliary == "fixture-aux");
  assert(parsed.fields.retained_value == 17.25);
  assert(parsed.fields.resource_source.empty());
  assert(parsed.opaque_trailing_value == 0x87654321u);
  bytes.assign(bytes.size(), std::byte{});
  assert(parsed.fields.provider == "fixture-provider");

  bytes = record();
  for (std::size_t size = 0; size < bytes.size(); ++size) {
    parsed = core::parse_stored_account_record(
        std::span<const std::byte>(bytes).first(size));
    assert(!parsed.complete);
    assert(parsed.consumed <= size);
  }
  const auto original_size = bytes.size();
  bytes.push_back(std::byte{0xff});
  parsed = core::parse_stored_account_record(bytes);
  assert(parsed.complete && parsed.consumed == original_size);

  bytes = {std::byte{'a'}, std::byte{}, std::byte{'b'}, std::byte{},
           std::byte{'c'}, std::byte{}, std::byte{'d'}, std::byte{},
           std::byte{1}, std::byte{2}, std::byte{3}};
  parsed = core::parse_stored_account_record(bytes);
  assert(!parsed.complete && parsed.consumed == bytes.size());
  assert(parsed.fields.retained_value == 0.0);
  assert(parsed.fields.resource_source == std::string("\1\2\3", 3));
  assert(parsed.opaque_trailing_value == 0);
}

void absent_startup_is_once() {
  for (const bool available : {false, true}) {
    Fixture fixture;
    fixture.available = available;
    core::LocalStorage storage(fixture.storage_host());
    core::StoredAccountStartup startup(fixture.verification());
    core::StoredAccountOwner owner(storage, fixture.capabilities(startup));
    fixture.owner = &owner;
    owner.ensure_initialized();
    const auto events = fixture.events;
    owner.ensure_initialized();
    assert(fixture.events == events);
    assert(owner.initialized() && !owner.account());
    assert(fixture.verifications == 0);
  }
}

void declared_verdict_cleanup() {
  for (const auto* provider : {"fixture-provider", "passkey"}) {
    for (const bool verdict : {false, true}) {
      Fixture fixture;
      fixture.declared_verdict = verdict;
      fixture.storage[std::string(core::legacy_account_key)] = "legacy";
      fixture.storage[std::string(core::stored_account_key)] =
          core::encode_base64_record(record(provider));
      core::LocalStorage storage(fixture.storage_host());
      core::StoredAccountStartup startup(fixture.verification());
      core::StoredAccountOwner owner(storage, fixture.capabilities(startup));
      fixture.owner = &owner;
      owner.ensure_initialized();
      assert(owner.initialized() && fixture.verifications == 1);
      assert(!fixture.storage.contains(core::legacy_account_key));
      const bool retained = verdict && std::string_view(provider) != "passkey";
      assert(owner.account().has_value() == retained);
      const bool removed = verdict && std::string_view(provider) == "passkey";
      assert(fixture.storage.contains(core::stored_account_key) != removed);
      if (removed)
        assert(fixture.events.back() == "remove-stored");
      else
        assert(fixture.events.back() == "verify-required-boundary");
    }
  }
}

void declared_faults_preserve_order() {
#if defined(__cpp_exceptions)
  for (const auto* failure :
       {"available", "remove-legacy", "read", "verify-required-boundary",
        "remove-stored"}) {
    Fixture fixture;
    fixture.declared_verdict = true;
    fixture.failure = failure;
    fixture.storage[std::string(core::stored_account_key)] =
        core::encode_base64_record(record("passkey"));
    core::LocalStorage storage(fixture.storage_host());
    core::StoredAccountStartup startup(fixture.verification());
    core::StoredAccountOwner owner(storage, fixture.capabilities(startup));
    fixture.owner = &owner;
    try {
      owner.ensure_initialized();
      assert(false);
    } catch (const std::runtime_error& error) {
      assert(std::string_view(error.what()) == failure);
    }
    assert(!owner.initialized());
    const bool installed =
        std::string_view(failure) == "verify-required-boundary";
    assert(owner.account().has_value() == installed);
    fixture.failure.clear();
    owner.ensure_initialized();
    assert(owner.initialized() && !owner.account());
  }
#endif
}

void declared_verification_sees_resource_lifetime() {
  for (const bool verdict : {false, true}) {
    Fixture fixture;
    fixture.declared_verdict = verdict;
    fixture.storage[std::string(core::stored_account_key)] =
        core::encode_base64_record(record("fixture-provider", "fixture-source"));
    core::LocalStorage storage(fixture.storage_host());
    core::StoredAccountStartup startup(fixture.verification());
    {
      core::StoredAccountOwner owner(storage, fixture.capabilities(startup));
      fixture.owner = &owner;
      owner.ensure_initialized();
      const auto creation = std::find(fixture.events.begin(), fixture.events.end(),
                                      "resource-create");
      const auto verification = std::find(
          fixture.events.begin(), fixture.events.end(), "verify-required-boundary");
      assert(creation < verification);
      const auto destructions =
          std::count(fixture.events.begin(), fixture.events.end(),
                     "resource-destroy");
      assert(destructions == (verdict ? 0 : 1));
      assert(owner.account().has_value() == verdict);
    }
    assert(std::count(fixture.events.begin(), fixture.events.end(),
                      "resource-destroy") == 1);
  }
}

}  // namespace

int main() {
  parses_owned_record();
  absent_startup_is_once();
  declared_verdict_cleanup();
  declared_faults_preserve_order();
  declared_verification_sees_resource_lifetime();
}
