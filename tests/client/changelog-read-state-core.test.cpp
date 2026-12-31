#include "core/base64_record.hpp"
#include "core/changelog_read_state.hpp"

#include <cassert>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace core = florr::client::core;

namespace {

std::string record(std::string_view locale, std::string_view revision) {
  std::string bytes(locale);
  bytes.push_back('\0');
  bytes.append(revision);
  bytes.push_back('\0');
  return core::encode_base64_record(std::as_bytes(std::span(bytes)));
}

struct Fixture {
  bool available{true};
  bool fail_write{};
  std::map<std::string, std::string, std::less<>> values;
  std::vector<std::string> events;
  core::ChangelogReadState* state{};

  core::LocalStorageHost host() {
    return {
        this,
        [](void* user) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("available");
          return fixture.available;
        },
        [](void* user, std::string_view key) -> std::optional<std::string> {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("read");
          const auto found = fixture.values.find(key);
          if (found == fixture.values.end() || found->second.empty())
            return std::nullopt;
          return found->second;
        },
        [](void* user, std::string_view key, std::string_view value) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("write");
          assert(!fixture.state->acknowledged());
#if defined(__cpp_exceptions)
          if (fixture.fail_write) throw std::runtime_error("write");
#endif
          fixture.values[std::string(key)] = value;
        },
        [](void* user, std::string_view key) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("remove");
          fixture.values.erase(std::string(key));
        }};
  }
};

void missing_and_lifetime() {
  Fixture fixture;
  core::LocalStorage storage(fixture.host());
  core::ChangelogReadState state(storage, "en_US", "123");
  fixture.state = &state;
  assert(!state.attention());
  assert(state.acknowledged());
  assert(fixture.values.at("changelog") == record("en_US", "123"));
  assert(!state.attention());
  state.mark_read();
  assert((fixture.events ==
          std::vector<std::string>{"available", "read", "write"}));
  storage.remove("changelog");
  assert(!state.attention());
  assert(!state.attention());
  assert(!fixture.values.contains("changelog"));
  assert((fixture.events == std::vector<std::string>{
      "available", "read", "write", "remove", "read", "read"}));
}

void revision_locale_and_cache() {
  for (const auto& [locale, revision, attention] :
       std::vector<std::tuple<std::string, std::string, bool>>{
           {"en_US", "old", true}, {"en_US", "123", false},
           {"other", "old", false}}) {
    Fixture fixture;
    fixture.values["changelog"] = record(locale, revision);
    core::LocalStorage storage(fixture.host());
    core::ChangelogReadState state(storage, "en_US", "123");
    fixture.state = &state;
    assert(state.attention() == attention);
    assert(!state.acknowledged());
    fixture.values["changelog"] = "externally replaced";
    assert(state.attention() == attention);
    assert((fixture.events == std::vector<std::string>{"available", "read"}));
    state.mark_read();
    assert(state.acknowledged());
    assert(!state.attention());
    assert(fixture.values.at("changelog") ==
           (revision == "123" ? "externally replaced"
                              : record("en_US", "123")));
  }
}

void unavailable_and_throw_order() {
  Fixture fixture;
  fixture.available = false;
  core::LocalStorage storage(fixture.host());
  core::ChangelogReadState state(storage, "en_US", "123");
  fixture.state = &state;
  assert(!state.attention());
  assert(state.acknowledged());
  assert(!state.attention());
  assert(fixture.values.empty());
  assert((fixture.events == std::vector<std::string>{"available"}));
#if defined(__cpp_exceptions)
  Fixture failing;
  core::LocalStorage writable(failing.host());
  core::ChangelogReadState retry(writable, "en_US", "123");
  failing.state = &retry;
  failing.fail_write = true;
  try {
    retry.mark_read();
    assert(false);
  } catch (const std::runtime_error&) {
    assert(!retry.acknowledged());
  }
  // The shared owner cached its mutation before the host threw. The retry
  // completes the latch without repeating the browser write.
  failing.fail_write = false;
  retry.mark_read();
  assert(retry.acknowledged());
  assert(failing.values.empty());
  assert((failing.events == std::vector<std::string>{"available", "write"}));
#endif
}

void lazy_revision_and_retry() {
  struct Revision {
    unsigned calls{};
    bool fail{};
    core::ChangelogRevisionSource source() {
      return {this, [](void* user) -> std::string {
                auto& self = *static_cast<Revision*>(user);
                ++self.calls;
#if defined(__cpp_exceptions)
                if (self.fail) throw std::runtime_error("revision");
#endif
                return "123";
              }};
    }
  } revision;
  Fixture fixture;
  fixture.values["changelog"] = record("other", "old");
  core::LocalStorage storage(fixture.host());
  core::ChangelogReadState state(storage, "en_US", revision.source());
  fixture.state = &state;
  assert(revision.calls == 0);
  assert(!state.attention());
  assert(revision.calls == 0);
#if defined(__cpp_exceptions)
  revision.fail = true;
  try {
    state.mark_read();
    assert(false);
  } catch (const std::runtime_error&) {
    assert(revision.calls == 1);
    assert(!state.acknowledged());
    assert(fixture.values.at("changelog") == record("other", "old"));
  }
  revision.fail = false;
#endif
  const auto calls_before = revision.calls;
  state.mark_read();
  assert(revision.calls == calls_before + 1);
  assert(state.acknowledged());
  assert(!state.attention());
  state.mark_read();
  assert(revision.calls == calls_before + 1);
}

}  // namespace

int main() {
  missing_and_lifetime();
  revision_locale_and_cache();
  unavailable_and_throw_order();
  lazy_revision_and_retry();
}
