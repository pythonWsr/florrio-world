#include "core/changelog_read_state.hpp"
#include "core/changelog_source.hpp"

#ifdef __EMSCRIPTEN__
#include "browser/changelog_revision.hpp"
#endif

#include <cassert>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace core = florr::client::core;

namespace {

std::string hex(std::string_view text) {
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
  std::map<std::string, std::string, std::less<>> values;
  std::vector<std::string> effects;

  core::LocalStorageHost callbacks() {
    return {
        this,
        [](void* user) {
          auto& host = *static_cast<Host*>(user);
          host.effects.emplace_back("available");
          return host.available;
        },
        [](void* user, std::string_view key) -> std::optional<std::string> {
          auto& host = *static_cast<Host*>(user);
          host.effects.push_back("read:" + std::string(key));
          const auto found = host.values.find(key);
          if (found == host.values.end()) return std::nullopt;
          return found->second;
        },
        [](void* user, std::string_view key, std::string_view value) {
          auto& host = *static_cast<Host*>(user);
          host.values[std::string(key)] = value;
          host.effects.push_back("write:" + std::string(key) + ":" +
                                 std::string(value));
        },
        [](void* user, std::string_view key) {
          auto& host = *static_cast<Host*>(user);
          host.effects.push_back("remove:" + std::string(key));
          host.values.erase(std::string(key));
        }};
  }
};

struct Revision {
  core::ChangelogSource& source;
  std::string expected;
  std::optional<std::string> value;

  core::ChangelogRevisionSource callback() {
    return {this, [](void* user) {
              auto& self = *static_cast<Revision*>(user);
              const auto& document = self.source.document();
#ifdef __EMSCRIPTEN__
              self.value = florr::client::browser::changelog_revision(document);
#else
              (void)document;
              self.value = self.expected;
#endif
              return *self.value;
            }};
  }
};

void print_document(const core::ChangelogDocument& document) {
  std::cout << '[';
  bool first = true;
  for (const auto& entry : document.entries) {
    if (!first) std::cout << ',';
    first = false;
    std::cout << "{\"date\":\"" << hex(entry.date) << "\",\"lines\":[";
    for (std::size_t index = 0; index < entry.lines.size(); ++index) {
      if (index) std::cout << ',';
      std::cout << '"' << hex(entry.lines[index].text) << '"';
    }
    std::cout << "]}";
  }
  std::cout << ']';
}

}  // namespace

int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream input(line);
    std::string locale, source_hex, saved_hex, replacement_hex, revision;
    bool available{}, custom_present{}, saved_present{};
    input >> std::quoted(locale) >> available >> custom_present >> source_hex >>
        saved_present >> saved_hex >> replacement_hex >> revision;
    Host host;
    host.available = available;
    if (custom_present)
      host.values["florrio_custom_changelog"] = unhex(source_hex);
    if (saved_present) host.values["changelog"] = unhex(saved_hex);
    core::LocalStorage storage(host.callbacks());
    core::ChangelogSource source(storage, locale);
    Revision revision_source{source, revision, std::nullopt};
    core::ChangelogReadState state(storage, locale, revision_source.callback());
    std::cout << '[';
    std::string operation;
    bool first = true;
    while (input >> operation) {
      host.effects.clear();
      bool value = false;
      if (operation == "document") (void)source.document();
      else if (operation == "attention") value = state.attention();
      else if (operation == "mark") state.mark_read();
      else if (operation == "replace")
        host.values["florrio_custom_changelog"] = unhex(replacement_hex);
      else {
        assert(operation == "remove-saved");
        storage.remove("changelog");
      }
      if (!first) std::cout << ',';
      first = false;
      std::cout << "{\"value\":" << (value ? "true" : "false")
                << ",\"sourceInitialized\":" << (source.initialized() ? "true" : "false")
                << ",\"acknowledged\":" << (state.acknowledged() ? "true" : "false")
                << ",\"revision\":";
      if (revision_source.value) std::cout << '"' << *revision_source.value << '"';
      else std::cout << "null";
      std::cout << ",\"entries\":";
      if (source.initialized()) print_document(source.document());
      else std::cout << "null";
      std::cout << ",\"effects\":[";
      for (std::size_t index = 0; index < host.effects.size(); ++index) {
        if (index) std::cout << ',';
        std::cout << '"' << hex(host.effects[index]) << '"';
      }
      std::cout << "],\"stored\":[";
      bool first_stored = true;
      for (const auto& [key, data] : host.values) {
        if (!first_stored) std::cout << ',';
        first_stored = false;
        std::cout << "[\"" << key << "\",\"" << hex(data) << "\"]";
      }
      std::cout << "]}";
    }
    std::cout << "]\n";
  }
}
