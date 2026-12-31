#include "browser/home_ready_scene.hpp"
#include "input/keyboard.hpp"
#include "ui/home_ready_activation.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace browser = florr::client::browser;
namespace core = florr::client::core;
namespace input = florr::client::input;
namespace render = florr::client::render;
namespace ui = florr::client::ui;

constexpr input::Affine kTransform{2.0f, 0.25f, -0.5f, 1.5f, 100.0f, 150.0f};
constexpr std::uint32_t kReadyTarget = 0x52454144u;
constexpr std::uint32_t kBiomeTarget = 0x42494f00u;

struct Reader {
  std::span<const std::byte> remaining;

  template <class T>
  T take() {
    assert(remaining.size() >= sizeof(T));
    T result{};
    std::memcpy(&result, remaining.data(), sizeof(T));
    remaining = remaining.subspan(sizeof(T));
    return result;
  }

  void floats(unsigned count) {
    for (unsigned index = 0; index < count; ++index) (void)take<float>();
  }

  std::string text() {
    std::string result;
    for (;;) {
      const auto value = take<char>();
      if (!value) return result;
      result.push_back(value);
    }
  }
};

struct CanvasState {
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  std::array<std::uint8_t, 3> fill{};
  float alpha{1.0f};
  float font{};
};

struct TextDraw {
  std::string text;
  CanvasState state;
  input::Point origin;
};

struct RoundedRectangleDraw {
  CanvasState state;
  std::array<float, 8> geometry;
};

struct Decoded {
  std::vector<TextDraw> text;
  std::vector<RoundedRectangleDraw> rectangles;
  unsigned paths_created{};
  unsigned paths_released{};
  unsigned paths_filled{};
  unsigned rounded_rectangles{};

  const TextDraw& find(std::string_view value) const {
    const auto found = std::find_if(text.begin(), text.end(),
        [value](const auto& draw) { return draw.text == value; });
    assert(found != text.end());
    return *found;
  }
};

Decoded decode(const render::CanvasCommands& commands) {
  Reader reader{commands.command_bytes()};
  CanvasState state;
  std::vector<CanvasState> stack;
  std::optional<std::array<float, 8>> rounded_path;
  Decoded result;
  while (!reader.remaining.empty()) {
    const auto opcode = reader.take<std::uint8_t>();
    (void)reader.take<std::uint32_t>();
    switch (opcode) {
      case 3: stack.push_back(state); break;
      case 4:
        assert(!stack.empty());
        state = stack.back();
        stack.pop_back();
        break;
      case 6:
        for (auto& value : state.transform) value = reader.take<float>();
        break;
      case 8:
        if (rounded_path) result.rectangles.push_back({state, *rounded_path});
        break;
      case 14: rounded_path.reset(); break;
      case 70: break;
      case 10:
        (void)reader.take<std::uint32_t>();
        (void)reader.take<std::uint8_t>();
        ++result.paths_filled;
        break;
      case 21:
        for (auto& value : state.fill) value = reader.take<std::uint8_t>();
        break;
      case 22:
        for (unsigned index = 0; index < 3; ++index)
          (void)reader.take<std::uint8_t>();
        break;
      case 25: state.alpha = reader.take<float>(); break;
      case 30: {
        std::array<float, 8> geometry{};
        for (auto& value : geometry) value = reader.take<float>();
        rounded_path = geometry;
        ++result.rounded_rectangles;
        break;
      }
      case 33: reader.floats(1); break;
      case 40:
      case 41: {
        const input::Point point{reader.take<float>(), reader.take<float>()};
        auto text = reader.text();
        if (opcode == 40) result.text.push_back({std::move(text), state, point});
        break;
      }
      case 42: state.font = reader.take<float>(); break;
      case 43:
      case 44:
      case 45: (void)reader.take<std::uint8_t>(); break;
      case 61: ++result.paths_created; break;
      case 62: ++result.paths_released; break;
      case 63:
      case 64: reader.floats(2); break;
      case 68: reader.floats(4); break;
      case 69: reader.floats(6); break;
      default: assert(false && "Unexpected Ready scene command");
    }
  }
  assert(stack.empty());
  return result;
}

struct Host {
  double now{100.0};
  std::vector<std::vector<std::byte>> requests;
  bool accept{true};

  render::TextMeasurementHost text() {
    return {this, [](void*, std::string_view value, float size) noexcept {
      return static_cast<double>(value.size()) * size * 0.5;
    }, nullptr, nullptr, false, true};
  }

  core::ScalarClock clock() {
    return {this, [](void* user) noexcept {
      return static_cast<Host*>(user)->now;
    }};
  }

  ui::HomeReadyCommandSink sink() {
    return {this, [](void* user, std::span<const std::byte> bytes) noexcept {
      auto& host = *static_cast<Host*>(user);
      host.requests.emplace_back(bytes.begin(), bytes.end());
      return host.accept;
    }};
  }
};

struct Fixture {
  Host host;
  render::TextMeasurer measurer{host.text()};
  core::LocalizationCatalog catalog;
  browser::HomeReadyScene scene{measurer, catalog};
  input::InputRegistry registry;
  input::Keyboard keyboard;
  bool shortcuts_allowed{true};
  std::unique_ptr<render::CanvasCommands> commands{
      std::make_unique<render::CanvasCommands>()};

  Fixture() {
    const auto loaded = catalog.load("en_US", "ready-test.txt",
        "UI/Title/GuestName=Visitor\nUI/Title/Ready=Prepare\n"
        "UI/Title/GuestLimitation=Guest limit {0}\n"
        "UI/Title/LockedInHel=Hel remaining {0}\n"
        "UI/Title/Biome=Biome {0}\n");
    assert(loaded.loaded == 5 && loaded.invalid == 0);
    scene.refresh_labels();
    scene.set_command_sink(host.sink());
  }

  ~Fixture() {
    registry.reset();
    commands->clear();
    scene.release(*commands);
  }

  Decoded paint() {
    commands->clear();
    scene.begin_frame();
    assert(!scene.rendered() && scene.biome_button_count() == 0);
    (void)scene.measure({{}, {1000.0f, 1000.0f}});
    scene.render(*commands, registry, 7, kTransform, host.clock(), keyboard,
                 shortcuts_allowed);
    assert(scene.rendered());
    return decode(*commands);
  }

  void advance(input::PointerFrame frame = {{-1000.0f, -1000.0f}}) {
    assert(registry.dispatch_frame(frame).has_value());
  }

  input::Point center(std::uint32_t id) const {
    for (const auto* target : registry.previous_registrations()) {
      if (target->id.value != id) continue;
      input::Point result{};
      for (const auto& point : target->region) {
        result.x += point.x * 0.25f;
        result.y += point.y * 0.25f;
      }
      assert(input::contains(target->region, result));
      return result;
    }
    assert(false && "Expected registered Ready target");
    return {};
  }

  void click(std::uint32_t id) {
    const auto point = center(id);
    advance({point, true, true});
    assert(registry.selected_target() &&
           registry.selected_target()->value == id);
    (void)paint();
    advance({point, false, false, true});
    assert(registry.selected_target() &&
           registry.selected_target()->value == id);
    const auto target = std::find_if(registry.previous_registrations().begin(),
        registry.previous_registrations().end(), [id](const auto* candidate) {
          return candidate->id.value == id;
        });
    assert(target != registry.previous_registrations().end());
    assert((*target)->pointer.primary_released);
    (void)paint();
  }
};

browser::HomeReadySceneState state(std::uint16_t mask = 31) {
  return {
      .owner_present = true,
      .first_view_flags = std::uint8_t{0},
      .profile_fresh = true,
      .profile = ui::HomeReadyProfileFacts{mask, 1, {}, false},
      .nickname = "Alice",
      .world_unix_seconds = 100.0,
  };
}

void labels_and_owned_state() {
  Fixture fixture;
  std::string nickname(127, 'A');
  auto value = state();
  value.nickname = nickname;
  value.first_view_flags = 2;
  fixture.scene.set_state(value);
  nickname.assign(127, 'Z');
  value.profile.reset();
  value.first_view_flags = 0;
  value.world_unix_seconds.reset();
  const auto drawn = fixture.paint();
  assert(fixture.scene.nickname() == std::string(63, 'A'));
  assert(fixture.scene.toggle_checked());
  assert(fixture.scene.biome_button_count() == 5);
  assert(drawn.find(std::string(63, 'A')).state.font == 32.0f);
  assert(drawn.find("Prepare").state.font == 27.5f);
  for (unsigned biome = 0; biome < 5; ++biome)
    assert(drawn.find("Biome " + std::to_string(biome)).state.font == 16.0f);

  nickname = std::string(62, 'x') + "\xc3\xa9";
  value = state(0);
  value.nickname = nickname;
  fixture.scene.set_state(value);
  assert(fixture.scene.nickname() == nickname.substr(0, 63));
  assert(fixture.scene.nickname().back() == '\xc3');
  nickname = std::string{"A\0B", 3};
  value.nickname = nickname;
  fixture.scene.set_state(value);
  assert(fixture.scene.nickname() == "A");

  value = state();
  value.nickname = {};
  value.profile->guest_limited = true;
  value.profile->hel_lock_until = 105.0;
  fixture.scene.set_state(value);
  fixture.advance();
  const auto locked = fixture.paint();
  assert(locked.find("Hel remaining 5").state.font == 16.0f);

  const auto loaded = fixture.catalog.load("xx", "ready-local.txt",
      "UI/Title/GuestName=Local visitor\nUI/Title/Ready=Local ready\n"
      "UI/Title/GuestLimitation=Local limit {0}\n"
      "UI/Title/LockedInHel=Local lock {0}\n"
      "UI/Title/Biome=Zone {0}\n");
  assert(loaded.loaded == 5);
  assert(fixture.catalog.select_locale("xx"));
  fixture.scene.refresh_labels();
  fixture.scene.set_state(value);
  fixture.advance();
  const auto local = fixture.paint();
  assert(fixture.scene.nickname() == "Local visitor");
  assert(local.find("Local ready").state.font == 27.5f);
  assert(local.find("Local limit 10").state.font == 16.0f);
  assert(local.find("Local lock 5").state.font == 16.0f);
  assert(!fixture.scene.metrics().biome.present);

  value.profile.reset();
  value.nickname = {};
  fixture.scene.set_state(value);
  assert(fixture.scene.nickname() == "???");
}

void sparse_profile_gates() {
  for (const auto mask : std::array<std::uint16_t, 3>{0, 2, 31}) {
    for (const bool guest : {false, true}) {
      for (const auto lock : std::array<double, 3>{99.0, 100.0, 101.0}) {
        Fixture fixture;
        auto value = state(mask);
        value.profile->guest_limited = guest;
        value.profile->hel_lock_until = lock;
        fixture.scene.set_state(value);
        const auto drawn = fixture.paint();
        const bool active_lock = lock > 100.0;
        assert(fixture.scene.metrics().locked.present == active_lock);
        assert(fixture.scene.metrics().guest.present == guest);
        assert(fixture.scene.metrics().biome.present == (mask != 0 && !active_lock));
        const unsigned count = active_lock || mask == 0 ? 0 : mask == 2 ? 2 : 5;
        assert(fixture.scene.biome_button_count() == count);
        assert(fixture.registry.registration_count() == count + 1);
        assert(drawn.rounded_rectangles ==
               (count + 1) * 2 + fixture.scene.metrics().biome.present);
        assert(drawn.text.size() == 2 + count + active_lock + guest);
      }
    }
  }
  for (const bool have_profile : {false, true}) {
    Fixture fixture;
    auto value = state();
    if (!have_profile) value.profile.reset();
    value.world_unix_seconds.reset();
    fixture.scene.set_state(value);
    (void)fixture.paint();
    assert(!fixture.scene.metrics().biome.present);
    assert(!fixture.scene.metrics().locked.present);
    assert(fixture.scene.biome_button_count() == 0);
  }
}

void biome_backdrop() {
  for (const auto mask : std::array<std::uint16_t, 3>{0, 2, 31}) {
    Fixture fixture;
    fixture.scene.set_state(state(mask));
    const auto drawn = fixture.paint();
    const auto backgrounds = std::count_if(
        drawn.rectangles.begin(), drawn.rectangles.end(), [](const auto& draw) {
          return draw.state.fill == std::array<std::uint8_t, 3>{0, 0, 0};
        });
    assert(backgrounds == (mask != 0));
    for (const auto& draw : drawn.rectangles) {
      if (draw.state.fill != std::array<std::uint8_t, 3>{0, 0, 0}) {
        assert(draw.state.alpha == 1.0f);
        continue;
      }
      assert(draw.state.alpha == 60.0f / 255.0f);
      const auto expected_transform =
          input::Affine{2.0f, 0.25f, -0.5f, 1.5f, 250.25f, 371.90625f};
      assert(draw.state.transform == expected_transform);
      const float width = 102.0f;
      const float height = mask == 2 ? 78.0f : 180.0f;
      assert((draw.geometry == std::array<float, 8>{
          0.0f, 0.0f, width, height, 5.0f, 5.0f, 5.0f, 5.0f}));
    }
    for (const auto& draw : drawn.text) assert(draw.state.alpha == 1.0f);
  }
}

void natural_pointer_requests() {
  Fixture fixture;
  auto value = state();
  fixture.scene.set_state(value);
  const auto first = fixture.paint();
  assert(first.paths_created == 2 && first.paths_filled == 2);
  fixture.advance();
  const auto cached = fixture.paint();
  assert(cached.paths_created == 0 && cached.paths_filled == 2);

  fixture.click(kReadyTarget);
  assert(fixture.host.requests.size() == 1);
  assert((fixture.host.requests[0] ==
          std::vector<std::byte>{std::byte{93}, std::byte{1}}));
  assert(fixture.scene.toggle_checked());
  fixture.advance();
  (void)fixture.paint();
  assert(fixture.host.requests.size() == 1);
  fixture.click(kReadyTarget);
  assert((fixture.host.requests.back() ==
          std::vector<std::byte>{std::byte{93}, std::byte{0}}));
  assert(!fixture.scene.toggle_checked());

  fixture.advance();
  (void)fixture.paint();
  fixture.click(kBiomeTarget + 3);
  assert((fixture.host.requests.back() ==
          std::vector<std::byte>{std::byte{75}, std::byte{3}}));
  assert(fixture.host.requests.size() == 3);
  fixture.advance();
  (void)fixture.paint();
  assert(fixture.host.requests.size() == 3);

  fixture.commands->clear();
  fixture.scene.release(*fixture.commands);
  assert(decode(*fixture.commands).paths_released == 2);
  fixture.commands->clear();
  fixture.scene.release(*fixture.commands);
  assert(fixture.commands->command_bytes().empty());
}

void keyboard_requests() {
  for (const auto key : {input::keys::enter, input::keys::keypad_enter,
                         input::keys::return2}) {
    Fixture fixture;
    fixture.scene.set_state(state(0));
    (void)fixture.paint();
    fixture.advance();
    assert(fixture.keyboard.dispatch({key, true}));
    (void)fixture.paint();
    assert((fixture.host.requests ==
            std::vector<std::vector<std::byte>>{
                {std::byte{93}, std::byte{1}}}));
    assert(fixture.scene.toggle_checked());

    fixture.keyboard.finish_frame();
    assert(!fixture.keyboard.dispatch({key, true}));
    fixture.advance();
    (void)fixture.paint();
    assert(fixture.host.requests.size() == 1);
    assert(fixture.keyboard.dispatch({key, false}));
    fixture.advance();
    (void)fixture.paint();
    assert(fixture.host.requests.size() == 1);

    fixture.keyboard.finish_frame();
    assert(fixture.keyboard.dispatch({key, true}));
    fixture.advance();
    (void)fixture.paint();
    assert(fixture.host.requests.size() == 2);
    assert((fixture.host.requests.back() ==
            std::vector<std::byte>{std::byte{93}, std::byte{0}}));
    assert(!fixture.scene.toggle_checked());
  }

  Fixture fixture;
  fixture.shortcuts_allowed = false;
  fixture.scene.set_state(state(0));
  (void)fixture.paint();
  fixture.advance();
  assert(fixture.keyboard.dispatch({input::keys::enter, true}));
  (void)fixture.paint();
  assert(fixture.host.requests.empty());
  assert(!fixture.scene.toggle_checked());

  fixture.keyboard.finish_frame();
  fixture.shortcuts_allowed = true;
  fixture.advance();
  (void)fixture.paint();
  assert(fixture.host.requests.empty());
  assert(fixture.keyboard.dispatch({input::keys::enter, false}));
  fixture.advance();
  (void)fixture.paint();
  assert(fixture.host.requests.empty());

  fixture.keyboard.finish_frame();
  assert(fixture.keyboard.dispatch({input::keys::enter, true}));
  fixture.advance();
  (void)fixture.paint();
  assert((fixture.host.requests ==
          std::vector<std::vector<std::byte>>{
              {std::byte{93}, std::byte{1}}}));

  fixture.keyboard.finish_frame();
  fixture.shortcuts_allowed = false;
  fixture.advance();
  (void)fixture.paint();
  fixture.click(kReadyTarget);
  assert(fixture.host.requests.size() == 2);
  assert((fixture.host.requests.back() ==
          std::vector<std::byte>{std::byte{93}, std::byte{0}}));
}

void stale_pointer_with_global_key() {
  Fixture fixture;
  fixture.scene.set_state(state(0));
  (void)fixture.paint();
  fixture.advance();
  (void)fixture.paint();
  const auto point = fixture.center(kReadyTarget);
  const input::InputGeneration stale{fixture.registry.generation().value - 1};
  assert(fixture.registry.dispatch_pointer({point, true, true}, stale));
  assert(fixture.registry.dispatch_pointer({point, false, false, true}, stale));
  fixture.registry.clear_registrations();
  (void)fixture.paint();
  assert(fixture.host.requests.empty());
  fixture.registry.clear_registrations();
  assert(fixture.keyboard.dispatch({input::keys::enter, true}));
  (void)fixture.paint();
  assert((fixture.host.requests ==
          std::vector<std::vector<std::byte>>{
              {std::byte{93}, std::byte{1}}}));
}

void completed_touch_activation_contract() {
  const input::Keyboard keyboard;
  ui::ButtonControl control;
  control.target.pointer.generation = {7};
  control.target.pointer.active_touches = 1;
  assert(!ui::home_ready_activation(keyboard, false, control, {7}));
  control.target.pointer.active_touches = 0;
  control.target.pointer.released_touches = 1;
  assert(ui::home_ready_activation(keyboard, false, control, {7}));
  assert(!ui::home_ready_activation(keyboard, false, control, {8}));
}

void stale_and_rejected_actions() {
  for (const bool fresh : {false, true}) {
    Fixture fixture;
    auto value = state(2);
    value.profile_fresh = fresh;
    fixture.scene.set_state(value);
    (void)fixture.paint();
    assert(fixture.scene.biome_button_count() == 2);
    assert(fixture.registry.registration_count() == (fresh ? 3u : 1u));
    fixture.advance();
    (void)fixture.paint();
    if (fresh) {
      fixture.host.accept = false;
      fixture.click(kBiomeTarget + 1);
      assert(fixture.host.requests.size() == 1);
      assert((fixture.host.requests.back() ==
              std::vector<std::byte>{std::byte{75}, std::byte{1}}));
    }
  }
  Fixture fixture;
  auto value = state(0);
  value.owner_present = false;
  fixture.scene.set_state(value);
  (void)fixture.paint();
  fixture.advance();
  (void)fixture.paint();
  fixture.click(kReadyTarget);
  assert(fixture.host.requests.empty());
  assert(!fixture.scene.toggle_checked());

  value.owner_present = true;
  fixture.scene.set_state(value);
  fixture.host.accept = false;
  fixture.advance();
  (void)fixture.paint();
  fixture.click(kReadyTarget);
  assert(fixture.host.requests.size() == 1);
  assert(!fixture.scene.toggle_checked());
}

}  // namespace

int main() {
  labels_and_owned_state();
  sparse_profile_gates();
  biome_backdrop();
  natural_pointer_requests();
  keyboard_requests();
  stale_pointer_with_global_key();
  completed_touch_activation_contract();
  stale_and_rejected_actions();
}
