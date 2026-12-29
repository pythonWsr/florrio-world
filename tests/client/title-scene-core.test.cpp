#include "browser/title_scene.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace florr::client;

constexpr std::string_view kGuestLineOne =
    "If you already have a guest account in this device,";
constexpr std::string_view kGuestLineTwo =
    "signing in will link that account and keep your progress.";

struct Host {
  browser::TitleLoginAction action{};
  std::vector<std::string> measured;
  std::vector<input::Affine> icons;
  std::vector<ui::CheckboxConstraints> ready_constraints;
  std::vector<input::Affine> ready_transforms;
  std::array<std::vector<ui::CheckboxConstraints>, 2> prompt_constraints;
  std::array<std::vector<input::Affine>, 2> prompt_transforms;
  std::vector<unsigned> prompt_order;
};

double width(void* context, std::string_view text, float size) noexcept {
  static_cast<Host*>(context)->measured.emplace_back(text);
  if (text == "\xc2\xa9 2026 M28 Games") return 108.08387756347656;
  if (text == "florr.io") return 256.719970703125;
  if (text == "Play as guest") return 113.00392150878906;
  if (text == "Sign in with Passkey") return 171.41387939453125;
  if (text == "Sign in with Discord") return 167.97589111328125;
  if (text == "Sign in with Apple") return 154.56587219238281;
  if (text == kGuestLineOne) return 372.99176025390625;
  if (text == kGuestLineTwo) return 419.647705078125;
  if (text == "Linked") return 60.0;
  if (text == "Add a Passkey") return 120.0;
  if (text == "wide linked label") return 500.0;
  if (text == "wide add label") return 600.0;
  if (text == "Connecting...") return 295.055908203125;
  return static_cast<double>(text.size()) * size * 0.25;
}

render::FontBounds bounds(void*, float size) noexcept {
  if (size == 80.0f) return {-75.0f, 15.0f};
  if (size == 18.0f) return {-16.0f, 2.0f};
  if (size == 16.0f) return {-14.0f, 2.0f};
  if (size == 12.0f) return {-11.0f, 2.0f};
  if (size == 48.0f) return {-45.0f, 9.0f};
  return render::fallback_font_bounds(size);
}

void icon(void* context, render::CanvasCommands&, std::size_t,
          input::Affine transform, float alpha) noexcept {
  assert(alpha == 1.0f);
  static_cast<Host*>(context)->icons.push_back(transform);
}

void login(void* context, browser::TitleLoginAction action) noexcept {
  static_cast<Host*>(context)->action = action;
}

struct CanvasState {
  input::Affine transform{1, 0, 0, 1, 0, 0};
  std::array<std::uint8_t, 3> color{};
  float font{};
  float outline{};
};

struct TextDraw {
  CanvasState state;
  input::Point position;
  std::string text;
};

struct RectangleDraw {
  CanvasState state;
  std::array<float, 8> shape;
};

struct Decoded {
  std::vector<TextDraw> text;
  std::vector<RectangleDraw> rectangles;
};

struct Reader {
  std::span<const std::byte> bytes;

  template <class T>
  T take() {
    assert(bytes.size() >= sizeof(T));
    T value;
    std::memcpy(&value, bytes.data(), sizeof(T));
    bytes = bytes.subspan(sizeof(T));
    return value;
  }

  std::string text() {
    std::string result;
    for (;;) {
      const char character = take<char>();
      if (character == '\0') return result;
      result.push_back(character);
    }
  }
};

Decoded decode(const render::CanvasCommands& commands) {
  Reader reader{commands.command_bytes()};
  CanvasState state;
  std::vector<CanvasState> saved;
  std::array<float, 8> rectangle{};
  Decoded result;
  while (!reader.bytes.empty()) {
    const auto opcode = reader.take<std::uint8_t>();
    reader.take<std::uint32_t>();
    switch (opcode) {
      case 3: saved.push_back(state); break;
      case 4:
        assert(!saved.empty());
        state = saved.back();
        saved.pop_back();
        break;
      case 6:
        for (auto& value : state.transform) value = reader.take<float>();
        break;
      case 8: result.rectangles.push_back({state, rectangle}); break;
      case 14: break;
      case 21:
        for (auto& channel : state.color)
          channel = reader.take<std::uint8_t>();
        break;
      case 22:
        for (std::size_t index = 0; index < 3; ++index)
          assert(reader.take<std::uint8_t>() == 0);
        break;
      case 30:
        for (auto& value : rectangle) value = reader.take<float>();
        break;
      case 33: state.outline = reader.take<float>(); break;
      case 40:
      case 41: {
        const input::Point position{reader.take<float>(), reader.take<float>()};
        auto text = reader.text();
        if (opcode == 40)
          result.text.push_back({state, position, std::move(text)});
        break;
      }
      case 42: state.font = reader.take<float>(); break;
      case 43:
      case 44:
      case 45: assert(reader.take<std::uint8_t>() == 1); break;
      default: assert(false && "Unexpected title-scene command");
    }
  }
  assert(saved.empty());
  return result;
}

bool near(float actual, float expected) {
  return std::abs(actual - expected) <= 0.0001f;
}

void start(browser::TitleScene& scene, Host& host, bool passkey) {
  browser::TitleSceneState state;
  state.passkey_capability = passkey;
  scene.set_state(state);
  scene.set_providers({&host, width, bounds, icon, login});
  scene.resize({1280, 720});
}

void original_geometry_and_initial_choices() {
  browser::TitleScene scene(7);
  Host host;
  start(scene, host, true);
  static render::CanvasCommands commands;
  commands.clear();
  input::InputRegistry registry;
  scene.render(commands, registry, 16.0);
  assert(scene.ready());
  assert(scene.title_font_size() == 80.0f);
  assert(scene.visible_button_count() == 4);
  assert(near(scene.login_width(), 419.647705078125f));
  assert(near(scene.login_height(), 244.8f));
  assert(registry.registration_count() == 4);
  assert(scene.passkey_layout_progress() == 1.0f);
  assert(scene.passkey_visual_progress() == 1.0f);
  const auto decoded = decode(commands);
  assert(decoded.text.size() == 8);
  assert(decoded.rectangles.size() == 8);
  assert(decoded.text[0].text == "\xc2\xa9 2026 M28 Games");
  assert(decoded.text[1].text == "florr.io");
  assert(decoded.text[6].text == kGuestLineOne);
  assert(decoded.text[7].text == kGuestLineTwo);
  const std::array<float, 8> fonts{12, 80, 18, 18, 18, 18, 16, 16};
  for (std::size_t index = 0; index < fonts.size(); ++index) {
    const auto& draw = decoded.text[index];
    assert(draw.state.font == fonts[index]);
    assert(draw.state.outline == fonts[index] * 0.12f);
    assert((draw.state.color == std::array<std::uint8_t, 3>{255, 255, 255}));
  }
  assert(near(decoded.text[0].state.transform[4], 600.920654296875f));
  assert(near(decoded.text[0].state.transform[5], 699.2999877929688f));
  assert(near(decoded.text[0].position.y, 12.899999618530273f));
  assert(near(decoded.text[1].state.transform[4], 536.9979858398438f));
  assert(near(decoded.text[1].state.transform[5], 207.27000427246094f));
  assert(decoded.text[1].position.y == 86.0f);
  const std::array<float, 4> button_tops{
      303.1700134277344f, 348.6700134277344f,
      380.1700134277344f, 411.6700134277344f};
  const std::array<ui::ButtonColor, 8> colors{
      ui::ButtonColor{23, 169, 33}, {29, 209, 41},
      {207, 187, 80}, {255, 231, 99},
      {71, 82, 196}, {88, 101, 242}, {0, 0, 0}, {0, 0, 0}};
  for (std::size_t index = 0; index < decoded.rectangles.size(); ++index) {
    const auto& draw = decoded.rectangles[index];
    assert(draw.state.color == colors[index]);
    assert(near(draw.state.transform[5], button_tops[index / 2]));
    const bool outer = index % 2 == 0;
    assert(draw.shape[0] == (outer ? -1.5f : 1.5f));
    assert(draw.shape[1] == (outer ? -1.5f : 1.5f));
    assert(near(draw.shape[2], outer ? 242.41387939453125f
                                   : 236.41387939453125f));
    assert(draw.shape[3] == (outer ? 38.0f : 32.0f));
    for (std::size_t radius = 4; radius < 8; ++radius)
      assert(draw.shape[radius] == (outer ? 6.0f : 3.0f));
  }
  assert(near(decoded.text[6].state.transform[4], 507.5028381347656f));
  assert(near(decoded.text[6].state.transform[5], 439.6700134277344f));
  assert(near(decoded.text[7].state.transform[4], 491.1732482910156f));
  assert(near(decoded.text[7].state.transform[5], 455.3500061035156f));
  assert(host.icons.size() == 4);
  assert(near(host.icons[0][0], 14.7f));
  assert(near(host.icons[0][5], button_tops[0] + 17.5f * 0.7f));

  registry.dispatch_frame({{640.0f, 315.0f}, true, true});
  commands.clear();
  scene.render(commands, registry, 16.0);
  registry.dispatch_frame({{640.0f, 315.0f}, false, false, true});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(host.action == browser::TitleLoginAction::guest);
  assert(scene.take_action() == browser::TitleLoginAction::guest);
  assert(scene.take_action() == browser::TitleLoginAction::none);
}

void measurements_are_required_and_all_six_labels_contribute() {
  browser::TitleScene scene;
  input::InputRegistry registry;
  static render::CanvasCommands commands;
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(!scene.ready());
  assert(commands.command_bytes().empty());
  assert(registry.registration_count() == 0);
  Host host;
  start(scene, host, false);
  browser::TitleSceneState state;
  state.linked_text = "wide linked label";
  state.link_passkey_text = "wide add label";
  scene.set_state(state);
  scene.render(commands, registry, 16.0);
  assert(scene.visible_button_count() == 3);
  assert(scene.login_width() == 678.0f);
  assert(near(scene.login_height(), 199.8f));
  assert(registry.registration_count() == 3);
}

void mobile_title_and_two_stage_passkey_transition() {
  browser::TitleScene scene;
  Host host;
  start(scene, host, false);
  browser::TitleSceneState state;
  state.mobile_user_agent = true;
  scene.set_state(state);
  scene.resize({390, 844}, ui::UiDevice::phone);
  static render::CanvasCommands commands;
  commands.clear();
  input::InputRegistry registry;
  scene.render(commands, registry, 16.0);
  assert(scene.title_font_size() == 60.0f);
  assert(scene.visible_button_count() == 3);
  assert(scene.passkey_layout_progress() == 0.0f);
  assert(scene.passkey_visual_progress() == 0.0f);
  state.passkey_capability = true;
  scene.set_state(state);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(near(scene.passkey_layout_progress(),
              static_cast<float>(-std::expm1(-16.0 * 0x1.6e26234af5fe9p-4))));
  assert(scene.passkey_visual_progress() == 0.0f);
  assert(scene.visible_button_count() == 3);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 1000000.0);
  assert(scene.passkey_layout_progress() == 1.0f);
  assert(scene.passkey_visual_progress() == 0.0f);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.passkey_layout_progress() == 1.0f);
  assert(near(scene.passkey_visual_progress(),
              static_cast<float>(-std::expm1(-16.0 * 0x1.c260105f69a1cp-5))));
  assert(scene.visible_button_count() == 4);
  state.passkey_capability = false;
  scene.set_state(state);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 1000000.0);
  assert(scene.passkey_visual_progress() == 0.0f);
  assert(scene.passkey_layout_progress() == 1.0f);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.passkey_visual_progress() == 0.0f);
  assert(scene.passkey_layout_progress() < 1.0f);
  assert(scene.visible_button_count() == 3);
}

void post_guest_connecting_is_not_a_login_or_profile_state() {
  browser::TitleScene scene(7);
  Host host;
  start(scene, host, true);
  input::InputRegistry registry;
  static render::CanvasCommands commands;
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.visible_button_count() == 4);
  assert(registry.registration_count() == 4);

  browser::TitleSceneState state;
  state.identity.guest_selected = true;
  state.passkey_capability = true;
  state.stage = ui::HomeTitleStage::connecting;
  state.connecting_text = "Connecting...";
  scene.set_state(state);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.visible_button_count() == 4);
  assert(registry.registration_count() == 0);
  assert(near(scene.login_width(), 419.647705078125f));
  assert(near(scene.login_height(), 244.8f));
  assert(scene.take_action() == browser::TitleLoginAction::none);
  assert(scene.login_layout_progress() == 1.0f);
  assert(near(scene.login_visual_progress(), static_cast<float>(
      std::exp(-16.0 * 0x1.c260105f69a1cp-5))));
  assert(near(scene.connecting_layout_progress(), static_cast<float>(
      -std::expm1(-16.0 * 0x1.6e26234af5fe9p-4))));
  assert(scene.connecting_visual_progress() == 0.0f);
  const auto first = decode(commands);
  assert(first.text.size() == 8);
  assert(near(first.text[1].state.transform[5], 189.37704467773438f));
  assert(near(first.text[2].state.transform[0], 0.2904528081417084f));

  for (std::size_t step = 2; step <= 18; ++step) {
    registry.dispatch_frame({});
    commands.clear();
    scene.render(commands, registry, 16.0);
    assert(registry.registration_count() == 0);
    const auto frame = decode(commands);
    if (step == 7) {
      assert(frame.text.size() == 8);
      assert(scene.connecting_visual_progress() == 0.0f);
    } else if (step == 8) {
      assert(frame.text.size() == 9);
      assert(frame.text.back().text == "Connecting...");
      assert(near(frame.text.back().state.transform[0], 0.40954717993736267f));
      assert(near(frame.text.back().state.transform[5], 457.2691955566406f));
    } else if (step == 11) {
      assert(scene.visible_button_count() == 0);
      assert(frame.text.size() == 3);
      assert(near(frame.text[1].state.transform[5], 183.75f));
      assert(near(frame.text[2].state.transform[5], 448.2071533203125f));
    } else if (step == 12) {
      assert(near(frame.text[1].state.transform[5], 254.25682067871094f));
      assert(near(frame.text[2].state.transform[5], 377.2924499511719f));
    }
  }
  assert(scene.visible_button_count() == 0);
  assert(scene.login_width() == 0.0f);
  assert(scene.login_height() == 0.0f);
  const auto decoded = decode(commands);
  assert(decoded.text.size() == 3);
  assert(decoded.rectangles.empty());
  assert(decoded.text[0].text == "\xc2\xa9 2026 M28 Games");
  assert(decoded.text[1].text == "florr.io");
  assert(decoded.text[2].text == "Connecting...");
  assert(decoded.text[2].state.font == 48.0f);
  assert(near(decoded.text[1].state.transform[5], 276.42999267578125f));
  assert(near(decoded.text[2].state.transform[4], 529.180419921875f));
  assert(near(decoded.text[2].state.transform[5], 354.829986572265625f));
  assert(near(decoded.text[2].position.x, 158.5279541015625f));
  assert(near(decoded.text[2].position.y, 51.59999847412109f));

  // Pending nickname submission has no independent status-text row.
  state.stage = ui::HomeTitleStage::nickname_pending;
  browser::TitleScene hidden_scene(7);
  hidden_scene.set_state(state);
  hidden_scene.set_providers({&host, width, bounds, icon, login});
  hidden_scene.resize({1280, 720});
  input::InputRegistry hidden_registry;
  commands.clear();
  hidden_scene.render(commands, hidden_registry, 16.0);
  const auto hidden = decode(commands);
  assert(hidden.text.size() == 2);
  assert(hidden.text[1].text == "florr.io");
}

void initial_connecting_snaps_both_row_progress_values() {
  browser::TitleScene scene;
  Host host;
  browser::TitleSceneState state;
  state.stage = ui::HomeTitleStage::connecting;
  scene.set_state(state);
  scene.set_providers({&host, width, bounds, icon, login});
  scene.resize({1280, 720});
  input::InputRegistry registry;
  static render::CanvasCommands commands;
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.login_layout_progress() == 0.0f);
  assert(scene.login_visual_progress() == 0.0f);
  assert(scene.connecting_layout_progress() == 1.0f);
  assert(scene.connecting_visual_progress() == 1.0f);
  assert(scene.visible_button_count() == 0);
  assert(registry.registration_count() == 0);
  const auto decoded = decode(commands);
  assert(decoded.text.size() == 3);
  assert(decoded.text[2].text == "Connecting...");
  assert(near(decoded.text[1].state.transform[5], 276.42999267578125f));
  assert(near(decoded.text[2].state.transform[5], 354.829986572265625f));
}

void initial_status_rows_share_original_geometry() {
  const std::array stages{
      ui::HomeTitleStage::connecting, ui::HomeTitleStage::logging_in,
      ui::HomeTitleStage::loading};
  const std::array<std::string_view, 3> labels{
      "Connecting...", "Logging in...", "Loading..."};
  for (std::size_t index = 0; index < stages.size(); ++index) {
    browser::TitleScene scene;
    Host host;
    browser::TitleSceneState state;
    state.stage = stages[index];
    scene.set_state(state);
    scene.set_providers({&host, width, bounds, icon, login});
    scene.resize({1280, 720});
    input::InputRegistry registry;
    static render::CanvasCommands commands;
    commands.clear();
    scene.render(commands, registry, 16.0);
    const auto decoded = decode(commands);
    assert(decoded.text.size() == 3);
    assert(decoded.text[2].text == labels[index]);
    assert(decoded.text[2].state.font == 48.0f);
    assert(near(decoded.text[1].state.transform[5], 276.42999267578125f));
    assert(near(decoded.text[2].state.transform[5], 354.829986572265625f));
    assert(decoded.rectangles.empty());
    assert(registry.registration_count() == 0);
  }
}

void status_rows_expand_layout_before_visual_and_keep_stack_order() {
  browser::TitleScene scene;
  Host host;
  browser::TitleSceneState state;
  state.stage = ui::HomeTitleStage::connecting;
  state.logging_in_text = "Authorizing";
  state.loading_text = "Preparing";
  scene.set_state(state);
  scene.set_providers({&host, width, bounds, icon, login});
  scene.resize({1280, 720});
  input::InputRegistry registry;
  static render::CanvasCommands commands;
  commands.clear();
  scene.render(commands, registry, 16.0);

  state.stage = ui::HomeTitleStage::logging_in;
  scene.set_state(state);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.connecting_layout_progress() == 1.0f);
  assert(near(scene.connecting_visual_progress(), static_cast<float>(
      std::exp(-16.0 * 0x1.c260105f69a1cp-5))));
  assert(near(scene.logging_in_layout_progress(), static_cast<float>(
      -std::expm1(-16.0 * 0x1.6e26234af5fe9p-4))));
  assert(scene.logging_in_visual_progress() == 0.0f);
  assert(scene.loading_layout_progress() == 0.0f);
  assert(decode(commands).text.back().text == "Connecting...");
  bool both_status_rows_drawn = false;
  for (unsigned step = 0; step < 24; ++step) {
    registry.dispatch_frame({});
    commands.clear();
    scene.render(commands, registry, 16.0);
    const auto decoded = decode(commands);
    if (decoded.text.size() == 4) {
      both_status_rows_drawn = true;
      assert(decoded.text[2].text == "Connecting...");
      assert(decoded.text[3].text == "Authorizing");
      assert(decoded.text[2].state.transform[5] <
             decoded.text[3].state.transform[5]);
    }
  }
  assert(both_status_rows_drawn);
  assert(decode(commands).text.size() == 3);
  assert(decode(commands).text.back().text == "Authorizing");
  assert(scene.logging_in_layout_progress() == 1.0f);

  state.stage = ui::HomeTitleStage::loading;
  scene.set_state(state);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.logging_in_layout_progress() == 1.0f);
  assert(near(scene.loading_layout_progress(), static_cast<float>(
      -std::expm1(-16.0 * 0x1.6e26234af5fe9p-4))));
  assert(scene.loading_visual_progress() == 0.0f);
  for (unsigned step = 0; step < 24; ++step) {
    registry.dispatch_frame({});
    commands.clear();
    scene.render(commands, registry, 16.0);
  }
  const auto settled = decode(commands);
  assert(settled.text.size() == 3);
  assert(settled.text.back().text == "Preparing");
  assert(near(settled.text[1].state.transform[5], 276.42999267578125f));
  assert(near(settled.text[2].state.transform[5], 354.829986572265625f));
  assert(registry.registration_count() == 0);
  assert(scene.take_action() == browser::TitleLoginAction::none);
}

void ready_provider_retains_prompt_timing_and_natural_center() {
  browser::TitleScene scene;
  Host host;
  browser::TitleSceneState state;
  state.stage = ui::HomeTitleStage::ready;
  scene.set_state(state);
  browser::TitleSceneProviders providers{&host, width, bounds, icon, login};
  providers.measure_ready =
      [](void* context, ui::CheckboxConstraints constraints) noexcept {
        static_cast<Host*>(context)->ready_constraints.push_back(constraints);
        constexpr ui::CheckboxExtent size{300.0f, 200.0f};
        return ui::CheckboxSizeRange{size, size, size};
      };
  providers.draw_ready =
      [](void* context, render::CanvasCommands&, input::InputRegistry&,
         std::uint32_t surface, input::Affine transform) noexcept {
        assert(surface == 0);
        static_cast<Host*>(context)->ready_transforms.push_back(transform);
      };
  scene.set_providers(providers);
  scene.resize({1280, 720});
  input::InputRegistry registry;
  static render::CanvasCommands commands;
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.ready_layout_progress() == 1.0f);
  assert(scene.ready_visual_progress() == 1.0f);
  assert(host.ready_constraints.size() == 1);
  const auto& limits = host.ready_constraints.back();
  assert(limits.minimum.width == 1829.0f);
  assert(limits.minimum.height == 917.0f);
  assert(limits.minimum == limits.maximum);
  assert(host.ready_transforms.size() == 1);
  const auto stable = host.ready_transforms.back();
  assert(near(stable[0], 0.7f));
  assert(near(stable[4], 535.14996337890625f));
  const float top = (1029.0f - 112.0f - 200.0f - 60.0f) * 0.5f;
  assert(near(stable[5], (top + 112.0f) * 0.7f));

  scene.set_selection({}, ui::HomeTitleStage::connecting);
  registry.dispatch_frame({});
  commands.clear();
  scene.render(commands, registry, 16.0);
  assert(scene.ready_layout_progress() == 1.0f);
  assert(near(scene.ready_visual_progress(), static_cast<float>(
      std::exp(-16.0 * 0x1.5ea03163d2cb2p-6))));
  assert(host.ready_transforms.size() == 2);
  const auto closing = host.ready_transforms.back();
  const float visual = scene.ready_visual_progress();
  assert(near(closing[0], 0.7f * visual));
  assert(near(closing[4], stable[4] + 0.7f * 150.0f * (1.0f - visual)));
  const auto& closing_limits = host.ready_constraints.back();
  assert(near(closing_limits.minimum.height,
              1029.0f - 112.0f -
                  scene.connecting_layout_progress() * 67.2f));
  assert(near(closing_limits.maximum.height,
              1029.0f - 112.0f - 67.2f));
}

void prompt_rows_preserve_constraints_order_and_submission_gap() {
  browser::TitleScene scene;
  Host host;
  browser::TitleSceneState state;
  state.stage = ui::HomeTitleStage::nickname;
  scene.set_state(state);
  browser::TitleSceneProviders providers{&host, width, bounds, icon, login};
  providers.measure_nickname =
      [](void* context, ui::CheckboxConstraints constraints) noexcept {
        static_cast<Host*>(context)->prompt_constraints[0].push_back(constraints);
        return ui::CheckboxSizeRange{{350, 160}, {360, 170}, {370, 180}};
      };
  providers.draw_nickname =
      [](void* context, render::CanvasCommands&, input::InputRegistry&,
         std::uint32_t, input::Affine transform) noexcept {
        auto& host = *static_cast<Host*>(context);
        host.prompt_transforms[0].push_back(transform);
        host.prompt_order.push_back(0);
      };
  providers.measure_passkey_prompt =
      [](void* context, ui::CheckboxConstraints constraints) noexcept {
        static_cast<Host*>(context)->prompt_constraints[1].push_back(constraints);
        return ui::CheckboxSizeRange{{420, 240}, {430, 250}, {440, 260}};
      };
  providers.draw_passkey_prompt =
      [](void* context, render::CanvasCommands&, input::InputRegistry&,
         std::uint32_t, input::Affine transform) noexcept {
        auto& host = *static_cast<Host*>(context);
        host.prompt_transforms[1].push_back(transform);
        host.prompt_order.push_back(1);
      };
  providers.measure_ready =
      [](void* context, ui::CheckboxConstraints constraints) noexcept {
        static_cast<Host*>(context)->ready_constraints.push_back(constraints);
        return ui::CheckboxSizeRange{{300, 200}, {300, 200}, {300, 200}};
      };
  providers.draw_ready =
      [](void* context, render::CanvasCommands&, input::InputRegistry&,
         std::uint32_t, input::Affine transform) noexcept {
        auto& host = *static_cast<Host*>(context);
        host.ready_transforms.push_back(transform);
        host.prompt_order.push_back(2);
      };
  scene.set_providers(providers);
  scene.resize({1280, 720});
  input::InputRegistry registry;
  static render::CanvasCommands commands;
  commands.clear();
  scene.render(commands, registry, 16);
  assert(scene.nickname_layout_progress() == 1);
  assert(scene.nickname_visual_progress() == 1);
  assert(scene.passkey_prompt_layout_progress() == 0);
  assert(host.prompt_order == std::vector<unsigned>{0});
  assert(host.prompt_constraints[0].back().minimum.height == 917);
  const auto nickname = host.prompt_transforms[0].back();
  const float top = 1029.0f * 0.5f - (112.0f + 160.0f + 60.0f) * 0.5f;
  assert(near(nickname[4], 0.7f * (1829.0f * 0.5f - 175.0f)));
  assert(near(nickname[5], 0.7f * (top + 112.0f)));

  scene.set_selection({}, ui::HomeTitleStage::passkey_required);
  commands.clear();
  host.prompt_order.clear();
  scene.render(commands, registry, 16);
  assert(host.prompt_order == std::vector<unsigned>{0});
  const auto limits = host.prompt_constraints[1].back();
  assert(limits.minimum.height == 757);
  assert(limits.maximum.height == 917);
  assert(scene.nickname_layout_progress() == 1);
  assert(near(scene.nickname_visual_progress(), static_cast<float>(
      std::exp(-16.0 * 0x1.5ea03163d2cb2p-6))));
  for (int frame = 0; frame < 100; ++frame) {
    commands.clear();
    scene.render(commands, registry, 16);
  }
  assert(scene.passkey_prompt_visual_progress() > 0.9999f);
  assert(host.prompt_transforms[1].size() > 0);
  scene.set_selection({}, ui::HomeTitleStage::ready);
  commands.clear();
  scene.render(commands, registry, 16);
  const auto ready_limits = host.ready_constraints.back();
  assert(near(ready_limits.minimum.height,
              917.0f - scene.passkey_prompt_layout_progress() * 240.0f));
  assert(ready_limits.maximum.height == 917);

  browser::TitleScene pending;
  state.stage = ui::HomeTitleStage::nickname_pending;
  pending.set_state(state);
  pending.set_providers(providers);
  pending.resize({1280, 720});
  host.prompt_order.clear();
  commands.clear();
  pending.render(commands, registry, 16);
  assert(host.prompt_order.empty());
  assert(pending.nickname_layout_progress() == 0);
  assert(pending.loading_layout_progress() == 0);
  assert(pending.passkey_prompt_layout_progress() == 0);
  assert(pending.ready_layout_progress() == 0);
}

}  // namespace

int main() {
  original_geometry_and_initial_choices();
  measurements_are_required_and_all_six_labels_contribute();
  mobile_title_and_two_stage_passkey_transition();
  post_guest_connecting_is_not_a_login_or_profile_state();
  initial_connecting_snaps_both_row_progress_values();
  initial_status_rows_share_original_geometry();
  status_rows_expand_layout_before_visual_and_keep_stack_order();
  ready_provider_retains_prompt_timing_and_natural_center();
  prompt_rows_preserve_constraints_order_and_submission_gap();
}
