#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "ui/settings_local_record.hpp"

namespace ui = florr::client::ui;

struct RecordStorageFixture {
  std::optional<std::string> saved;
  bool available{true};
  bool fail_write{};
  unsigned reads{};
  unsigned writes{};
  unsigned scheduled{};

  ui::SettingsPreferenceStorageHost host() {
    return {
        this, [](void* context) {
          return static_cast<RecordStorageFixture*>(context)->available;
        },
        [](void* context, ui::SettingsPreferenceKey key) {
          assert(key == ui::SettingsPreferenceKey::local_record);
          auto& fixture = *static_cast<RecordStorageFixture*>(context);
          ++fixture.reads;
          if (fixture.saved && fixture.saved->empty())
            return std::optional<std::string>{};
          return fixture.saved;
        },
        [](void* context, ui::SettingsPreferenceKey key, std::string_view value) {
          assert(key == ui::SettingsPreferenceKey::local_record);
          auto& fixture = *static_cast<RecordStorageFixture*>(context);
          ++fixture.writes;
#if defined(__cpp_exceptions)
          if (fixture.fail_write) throw std::runtime_error("declared write fault");
#endif
          fixture.saved = std::string(value);
        },
        [](void*, ui::SettingsPreferenceKey) { assert(false); }};
  }

  ui::SettingsPreferencesCallbacks callbacks() {
    return {this,
            [](void* context, std::uint32_t delay) {
              assert(delay == 0);
              ++static_cast<RecordStorageFixture*>(context)->scheduled;
            },
            nullptr};
  }
};

void defaults_and_partial_inputs() {
  ui::SettingsLocalRecordOwner record;
  assert(record.favorite_count() == 1);
  assert(record.contains_favorite(""));
  assert(record.encode({}) == "AgAAgD8BAA==");
  const auto empty = record.decode("");
  assert(empty.quality == 0 && empty.scale == 0);
  assert(record.favorite_count() == 0);
  assert(record.encode(empty) == "AAAAAAAA");
  const auto truncated = record.decode("AgAAgD8BYWJj");
  assert(truncated.quality == 2 && truncated.scale == 1);
  assert(record.favorite_count() == 1 && record.contains_favorite("abc"));
  assert(record.encode(truncated) == "AgAAgD8BYWJjAA==");
  record.reset_defaults();
  assert(record.favorite_count() == 1 && record.contains_favorite(""));
}

void scalar_and_base64_semantics() {
  for (const auto source :
       {"Av//f38BAA==", "Av__f38BAA==", "Av__f38BAA",
        "Av__f38BAA==ignored"}) {
    ui::SettingsLocalRecordOwner record;
    const auto value = record.decode(source);
    assert(value.quality == 2);
    assert(std::bit_cast<std::uint32_t>(value.scale) == 0x7f7fffffu);
    assert(record.encode(value) == "Av//f38BAA==");
  }
  for (const auto source : {"AgAAAAABAA==", "AgAAgIABAA==", "AgAAAAABAA=="}) {
    ui::SettingsLocalRecordOwner record;
    const auto value = record.decode(source);
    assert(record.favorite_count() == 1);
    assert(value.quality == 2);
  }
  for (const auto source : {"!", " AQAAgD8BAA==", "=AQAAgD8BAA==", "A"}) {
    ui::SettingsLocalRecordOwner record;
    const auto value = record.decode(source);
    assert(value.quality == 0 && value.scale == 0 && record.favorite_count() == 0);
  }
  ui::SettingsLocalRecordOwner record;
  const auto value = record.decode("/wEAAIA/AQA=");
  assert(value.quality == 255 && value.scale == 1);
  assert(record.encode(value) == "/wEAAIA/AQA=");
}

void favorites_are_complete_bytes() {
  ui::SettingsLocalRecordOwner record;
  const auto value = record.decode("AgAAgD8FYQBiAGEAYwBhAA==");
  assert(value.quality == 2 && value.scale == 1);
  auto favorites = record.favorite_values();
  std::sort(favorites.begin(), favorites.end());
  assert((favorites == std::vector<std::string>{"a", "b", "c"}));
  const auto malformed = record.decode("AgAAgD8DwygAYYAA//4A");
  assert(malformed.quality == 2 && record.favorite_count() == 3);
  assert(record.contains_favorite(std::string("\xff\xfe", 2)));
  assert(record.contains_favorite(std::string("\xc3\x28", 2)));
  assert(record.contains_favorite(std::string("a\x80", 2)));
}

void preferences_keep_the_full_record() {
  std::optional<std::string> saved{"AgAAgD8FYQBiAGEAYwBhAA=="};
  unsigned scheduled{};
  struct Host {
    std::optional<std::string>& saved;
    unsigned& scheduled;
  } host{saved, scheduled};
  ui::SettingsPreferenceStore store({
      &host, [](void*) { return true; },
      [](void* context, ui::SettingsPreferenceKey key) {
        assert(key == ui::SettingsPreferenceKey::local_record);
        return static_cast<Host*>(context)->saved;
      },
      [](void* context, ui::SettingsPreferenceKey key, std::string_view value) {
        assert(key == ui::SettingsPreferenceKey::local_record);
        static_cast<Host*>(context)->saved = std::string(value);
      },
      [](void*, ui::SettingsPreferenceKey) { assert(false); }});
  ui::SettingsLocalRecordOwner record;
  ui::SettingsPreferencesOwner owner(store, record.codec(), {
      &host,
      [](void* context, std::uint32_t delay) {
        assert(delay == 0);
        ++static_cast<Host*>(context)->scheduled;
      },
      nullptr,
  });
  assert(owner.load_local_record() == ui::SettingsLocalLoadResult::decoded);
  assert(owner.select_quality_index(1));
  assert(owner.select_quality_index(0));
  assert(scheduled == 1);
  assert(owner.save_local_record() == ui::SettingsLocalSaveResult::completed);
  assert(!owner.state().local_save_dirty);
  ui::SettingsLocalRecordOwner restored;
  const auto decoded = restored.decode(*saved);
  assert(decoded.quality == 0 && decoded.scale == 1);
  assert(restored.favorite_count() == 3);
  for (const auto* favorite : {"a", "b", "c"})
    assert(restored.contains_favorite(favorite));
}

void fresh_startup_keeps_defaults_without_a_record() {
  for (const auto missing : {0, 1, 2}) {
    RecordStorageFixture fixture;
    if (missing == 1) fixture.saved = "";
    if (missing == 2) fixture.available = false;
    ui::SettingsPreferenceStore store(fixture.host());
    ui::SettingsLocalRecordOwner record;
    ui::SettingsPreferencesOwner owner(store, record.codec(), fixture.callbacks());
    assert(owner.load_local_record() == ui::SettingsLocalLoadResult::defaults);
    assert(owner.state().local.quality == 2 && owner.state().local.scale == 1);
    assert(record.favorite_count() == 1 && record.contains_favorite(""));
    assert(fixture.reads == (fixture.available ? 1u : 0u));
    assert(owner.select_quality_index(0));
    assert(fixture.scheduled == 1);
    assert(owner.save_local_record() == ui::SettingsLocalSaveResult::completed);
    assert(fixture.writes == (fixture.available ? 1u : 0u));
    const auto cached = store.read(ui::SettingsPreferenceKey::local_record);
    assert(cached == "AAAAgD8BAA==");
  }
}

#if defined(__cpp_exceptions)
void failed_full_record_write_keeps_cache_and_clears_dirty() {
  RecordStorageFixture fixture;
  fixture.saved = "AgAAgD8FYQBiAGEAYwBhAA==";
  ui::SettingsPreferenceStore store(fixture.host());
  ui::SettingsLocalRecordOwner record;
  ui::SettingsPreferencesOwner owner(store, record.codec(), fixture.callbacks());
  assert(owner.load_local_record() == ui::SettingsLocalLoadResult::decoded);
  assert(owner.select_quality_index(1));
  fixture.fail_write = true;
  bool threw{};
  try {
    (void)owner.save_local_record();
  } catch (const std::runtime_error&) {
    threw = true;
  }
  assert(threw && !owner.state().local_save_dirty && fixture.writes == 1);
  assert(record.favorite_count() == 3);
  const auto cached = store.read(ui::SettingsPreferenceKey::local_record);
  assert(cached && *cached != *fixture.saved);
  ui::SettingsLocalRecordOwner restored;
  assert(restored.decode(*cached).quality == 1);
  assert(restored.favorite_count() == 3);
  assert(owner.save_local_record() == ui::SettingsLocalSaveResult::completed);
  assert(fixture.writes == 1);
}
#endif

int main() {
  defaults_and_partial_inputs();
  scalar_and_base64_semantics();
  favorites_are_complete_bytes();
  preferences_keep_the_full_record();
  fresh_startup_keeps_defaults_without_a_record();
#if defined(__cpp_exceptions)
  failed_full_record_write_keeps_cache_and_clears_dirty();
#endif
}
