#include "core/changelog.hpp"
#include "core/changelog_read_state.hpp"

#ifdef __EMSCRIPTEN__
#include "browser/changelog_revision.hpp"
#endif

#include <cassert>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace core = florr::client::core;

std::string hex(std::string_view text) {
  if (text.empty()) return "-";
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  for (const unsigned char value : text) {
    result += digits[value >> 4];
    result += digits[value & 15];
  }
  return result;
}

std::string unhex(const std::string& text) {
  if (text == "-") return {};
  std::string result;
  for (std::size_t index = 0; index < text.size(); index += 2)
    result += static_cast<char>(std::stoul(text.substr(index, 2), nullptr, 16));
  return result;
}

struct Host {
  bool available{};
  std::optional<std::string> stored;
  std::vector<std::string> effects;

  core::LocalStorageHost callbacks() {
    return {
        this,
        [](void* user) {
          auto& host = *static_cast<Host*>(user);
          host.effects.push_back("available");
          return host.available;
        },
        [](void* user, std::string_view key) {
          auto& host = *static_cast<Host*>(user);
          host.effects.push_back("read:" + std::string(key));
          return host.stored && !host.stored->empty() ? host.stored
                                                    : std::nullopt;
        },
        [](void* user, std::string_view key, std::string_view value) {
          auto& host = *static_cast<Host*>(user);
          host.stored = value;
          host.effects.push_back("write:" + std::string(key) + ":" +
                                 std::string(value));
        },
        [](void* user, std::string_view key) {
          auto& host = *static_cast<Host*>(user);
          host.effects.push_back("remove:" + std::string(key));
          host.stored.reset();
        }};
  }
};

int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream input(line);
    std::string locale, source_hex, revision, stored_hex;
    bool available{}, present{};
    input >> std::quoted(locale) >> source_hex >> revision >> available >>
        present >> stored_hex;
    const auto source = unhex(source_hex);
    Host host{available, present ? std::optional(unhex(stored_hex))
                                : std::nullopt, {}};
    core::LocalStorage storage(host.callbacks());
    core::ChangelogReadState state(storage, locale, revision);
    std::string candidate_revision;
#ifdef __EMSCRIPTEN__
    const auto document = core::parse_changelog(source);
    assert(!document.entries.empty());
    candidate_revision =
        florr::client::browser::changelog_revision(document.entries.front());
#endif
    std::cout << "{\"revision\":\"" << candidate_revision << "\",\"steps\":[";
    std::string operation;
    bool first = true;
    while (input >> operation) {
      host.effects.clear();
      bool result = false;
      if (operation == "attention") result = state.attention();
      else if (operation == "mark") state.mark_read();
      else {
        assert(operation == "remove");
        storage.remove("changelog");
      }
      if (!first) std::cout << ',';
      first = false;
      std::cout << "{\"value\":" << (result ? "true" : "false")
                << ",\"acknowledged\":"
                << (state.acknowledged() ? "true" : "false")
                << ",\"effects\":[";
      for (std::size_t index = 0; index < host.effects.size(); ++index) {
        if (index) std::cout << ',';
        std::cout << '"' << hex(host.effects[index]) << '"';
      }
      std::cout << "],\"stored\":";
      if (host.stored) std::cout << '"' << hex(*host.stored) << '"';
      else std::cout << "null";
      std::cout << '}';
    }
    std::cout << "]}\n";
  }
}
