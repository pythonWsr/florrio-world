#include "core/local_storage.hpp"

#include <cassert>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using florr::client::core::LocalStorage;
using florr::client::core::LocalStorageHost;

struct Fixture {
  bool available{true};
  std::string failure;
  std::map<std::string, std::string, std::less<>> values;
  std::vector<std::string> events;
  LocalStorage* owner{};
  bool observe_mutations{};

  void effect(std::string_view name) {
    events.emplace_back(name);
#if defined(__cpp_exceptions)
    if (failure == name) throw std::runtime_error(std::string(name));
#endif
  }

  LocalStorageHost host() {
    return {
        this,
        [](void* user) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.effect("available");
          return fixture.available;
        },
        [](void* user, std::string_view key) -> std::optional<std::string> {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.effect("read");
          const auto found = fixture.values.find(key);
          if (found == fixture.values.end() || found->second.empty())
            return std::nullopt;
          return found->second;
        },
        [](void* user, std::string_view key, std::string_view value) {
          auto& fixture = *static_cast<Fixture*>(user);
          if (fixture.observe_mutations) {
            assert(fixture.owner);
            assert(fixture.owner->read(key) == value);
          }
          fixture.effect("write");
          fixture.values[std::string(key)] = value;
        },
        [](void* user, std::string_view key) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.effect("remove");
          fixture.values.erase(std::string(key));
        }};
  }
};

void absence_presence_and_copies() {
  Fixture fixture;
  LocalStorage storage(fixture.host());
  fixture.owner = &storage;
  assert(!storage.read("state"));
  assert(!storage.read("state"));
  fixture.values["state"] = "";
  assert(!storage.read("state"));
  fixture.values["state"] = "first";
  auto first = storage.read("state");
  assert(first == "first");
  first->assign(4096, 'x');
  fixture.values["state"] = "external";
  assert(storage.read("state") == "first");
  assert((fixture.events == std::vector<std::string>{
                                "available", "read", "read", "read", "read"}));
  storage.remove("state");
  assert(!storage.read("state"));
  fixture.values["state"] = "external";
  assert(storage.read("state") == "external");
  fixture.values["zero"] = std::string("\0suffix", 7);
  assert(storage.read("zero") == "");
  fixture.values["zero"] = "external";
  assert(storage.read("zero") == "");
}

void mutations_and_availability() {
  Fixture fixture;
  fixture.available = false;
  LocalStorage storage(fixture.host());
  fixture.owner = &storage;
  storage.write("state", "");
  assert(storage.read("state") == "");
  storage.write("state", "");
  assert((fixture.events == std::vector<std::string>{"available"}));
  fixture.available = true;
  storage.write("state", "new");
  storage.write("other", "new");
  storage.remove("state");
  assert(!storage.read("state"));
  assert(storage.read("other") == "new");
  assert((fixture.events == std::vector<std::string>{"available"}));
  assert(fixture.values.empty());

  Fixture online;
  LocalStorage writable(online.host());
  online.owner = &writable;
  online.observe_mutations = true;
  writable.write(std::string("key\0tail", 8), std::string("value\0tail", 10));
  assert(writable.read("key") == "value");
  assert(writable.read(std::string("key\0other", 9)) == "value");
  assert(online.values.at("key") == "value");
  writable.remove("missing");
  writable.remove("missing");
  assert((online.events ==
          std::vector<std::string>{"available", "write", "remove", "remove"}));
  for (unsigned index = 0; index < 2048; ++index)
    writable.write("key-" + std::to_string(index), std::to_string(index));
  for (unsigned index = 0; index < 2048; ++index)
    assert(writable.read("key-" + std::to_string(index)) ==
           std::to_string(index));
}

void exceptions_preserve_mutation_order() {
#if defined(__cpp_exceptions)
  Fixture fixture;
  LocalStorage storage(fixture.host());
  fixture.owner = &storage;
  const auto fails = [&](std::string name, auto action) {
    fixture.failure = name;
    try {
      action();
      assert(false);
    } catch (const std::runtime_error& error) {
      assert(error.what() == name);
    }
    fixture.failure.clear();
  };
  fails("available", [&] { storage.write("first", "cached"); });
  assert(storage.read("first") == "cached");
  assert((fixture.events == std::vector<std::string>{"available"}));
  assert(!storage.read("other"));
  assert((fixture.events ==
          std::vector<std::string>{"available", "available", "read"}));
  fails("write", [&] { storage.write("first", "new"); });
  assert(storage.read("first") == "new");
  storage.write("first", "new");
  assert(!fixture.values.contains("first"));
  fixture.values["first"] = "external";
  fails("remove", [&] { storage.remove("first"); });
  assert(storage.read("first") == "external");
  fails("read", [&] { (void)storage.read("retry"); });
  fixture.values["retry"] = "loaded";
  assert(storage.read("retry") == "loaded");
#endif
}

}  // namespace

int main() {
  absence_presence_and_copies();
  mutations_and_availability();
  exceptions_preserve_mutation_order();
}
