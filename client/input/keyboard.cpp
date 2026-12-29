#include "input/keyboard.hpp"

namespace florr::client::input {
namespace {

// The ordered DOM keyCode table read by f3039, expressed as scancode data.
constexpr std::array<std::uint16_t, 223> kDomKeys{
    0,   0,   0,   155, 0,   0,   117, 0,   42,  43,  0,   0,   93,  40,
    0,   0,   225, 224, 226, 72,  57,  0,   0,   0,   0,   0,   0,   41,
    0,   0,   0,   0,   44,  75,  78,  77,  74,  80,  82,  79,  81,  0,
    0,   0,   0,   73,  76,  0,   39,  30,  31,  32,  33,  34,  35,  36,
    37,  38,  0,   51,  100, 46,  0,   45,  0,   4,   5,   6,   7,   8,
    9,   10,  11,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,
    23,  24,  25,  26,  27,  28,  29,  227, 0,   101, 0,   0,   98,  89,
    90,  91,  92,  93,  94,  95,  96,  97,  85,  87,  0,   86,  99,  84,
    58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  104, 105,
    106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 0,   0,   0,   0,
    0,   0,   0,   0,   83,  71,  0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   53,  0,   0,   204, 0,   0,   0,   0,
    0,   0,   85,  48,  0,   45,  129, 128, 258, 259, 0,   261, 0,   262,
    129, 128, 0,   0,   51,  46,  54,  45,  55,  56,  53,  0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   47,  49,  48,  52};

std::uint32_t keypad_key(std::uint32_t key) noexcept {
  switch (key) {
    case 30:
      return 98;
    case 31:
      return 89;
    case 32:
      return 90;
    case 33:
      return 91;
    case 34:
      return 92;
    case 35:
      return 93;
    case 36:
      return 94;
    case 37:
      return 95;
    case 38:
      return 96;
    case 39:
      return 88;
    case 40:
      return 99;
    case 73:
      return 88;
    case 74:
      return 94;
    case 75:
      return 96;
    case 76:
      return 97;
    case 77:
      return 98;
    case 78:
      return 90;
    case 79:
      return 93;
    case 80:
      return 91;
    case 81:
      return 89;
    case 82:
      return 95;
    default:
      return key;
  }
}

NativeKey state_key(NativeKey key) noexcept {
  return key == keys::right_shift ? keys::left_shift : key;
}

}  // namespace

std::optional<NativeKey> native_key(const BrowserKey& event) noexcept {
  if (event.key_code >= kDomKeys.size()) return std::nullopt;
  std::uint32_t key = kDomKeys[event.key_code];
  if (event.key_code == 0) {
    if (event.key == "SoftRight") key = 270;
    else if (event.key == "SoftLeft") key = 271;
  }
  if (key == 0) return std::nullopt;
  if (event.location == KeyLocation::right && (key & ~3u) == 224) {
    key += 4;
  } else if (event.location == KeyLocation::keypad) {
    key = keypad_key(key);
  }
  return NativeKey{key};
}

bool Keyboard::dispatch(KeyEvent event) noexcept {
  const auto key = state_key(event.key);
  if (key.value >= states_.size()) return false;
  auto& state = states_[key.value];
  if (state.held == event.down) return false;
  state.held = event.down;
  if (event.down) state.pressed = true;
  else state.released = true;
  return true;
}

bool Keyboard::dispatch(const BrowserKey& event, bool down) noexcept {
  const auto key = native_key(event);
  return key && dispatch({*key, down});
}

KeyState Keyboard::state(NativeKey key) const noexcept {
  if (key.value >= states_.size()) return {};
  return states_[key.value];
}

bool Keyboard::alt_held() const noexcept {
  return state(keys::left_alt).held || state(keys::right_alt).held;
}

void Keyboard::finish_frame() noexcept {
  for (auto& state : states_) {
    state.pressed = false;
    state.released = false;
  }
}

void Keyboard::release_all() noexcept {
  for (auto& state : states_) {
    if (state.held) {
      state.held = false;
      state.released = true;
    }
  }
}

void Keyboard::reset() noexcept { states_.fill({}); }

}  // namespace florr::client::input
