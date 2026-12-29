#include "input/keyboard.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>

using namespace florr::client::input;

namespace {

void translation() {
  assert(native_key({67}) == keys::c);
  assert(native_key({88}) == keys::x);
  assert(native_key({90}) == keys::z);
  assert(native_key({13}) == keys::enter);
  assert(native_key({27}) == keys::escape);
  assert((keys::keypad_enter == NativeKey{88}));
  assert((keys::return2 == NativeKey{158}));
  assert(native_key({18}) == keys::left_alt);
  assert(native_key({18, KeyLocation::right}) == keys::right_alt);
  assert(native_key({16, KeyLocation::right}) == keys::right_shift);
  assert(native_key({17, KeyLocation::right}) == NativeKey{228});
  assert(native_key({91, KeyLocation::right}) == NativeKey{231});
  assert(native_key({67, KeyLocation::right}) == keys::c);
  assert(native_key({0, KeyLocation::standard, "SoftLeft"}) == NativeKey{271});
  assert(native_key({0, KeyLocation::standard, "SoftRight"}) == NativeKey{270});
  assert(!native_key({0, KeyLocation::standard, "softLeft"}));
  assert(!native_key({0, KeyLocation::standard, "SoftLeftExtra"}));
  assert(!native_key({223}));
  assert(!native_key({std::numeric_limits<std::uint32_t>::max()}));
  assert(!native_key({1}));
  assert(native_key({222}) == NativeKey{52});
  assert(native_key({65, static_cast<KeyLocation>(0xffffffffu)}) == NativeKey{4});

  for (std::uint32_t digit = 1; digit <= 9; ++digit) {
    constexpr std::array<std::uint32_t, 9> dom_digits{
        98, 89, 90, 91, 92, 93, 94, 95, 96};
    constexpr std::array<std::uint32_t, 9> keypad_digits{
        89, 90, 91, 92, 93, 94, 95, 96, 97};
    assert(native_key({48 + digit, KeyLocation::keypad}) ==
           NativeKey{dom_digits[digit - 1]});
    assert(native_key({96 + digit, KeyLocation::keypad}) ==
           NativeKey{keypad_digits[digit - 1]});
  }
  assert(native_key({48, KeyLocation::keypad}) == NativeKey{88});
  assert(native_key({96, KeyLocation::keypad}) == NativeKey{98});
  assert(native_key({13, KeyLocation::keypad}) == NativeKey{99});
  assert(native_key({33, KeyLocation::keypad}) == NativeKey{96});
  assert(native_key({34, KeyLocation::keypad}) == NativeKey{90});
  assert(native_key({35, KeyLocation::keypad}) == NativeKey{98});
  assert(native_key({36, KeyLocation::keypad}) == NativeKey{94});
  assert(native_key({37, KeyLocation::keypad}) == NativeKey{91});
  assert(native_key({38, KeyLocation::keypad}) == NativeKey{95});
  assert(native_key({39, KeyLocation::keypad}) == NativeKey{93});
  assert(native_key({40, KeyLocation::keypad}) == NativeKey{89});
}

void edges() {
  Keyboard keyboard;
  assert((keyboard.state(keys::c) == KeyState{}));
  assert(!keyboard.dispatch({keys::c, false}));
  assert(keyboard.dispatch(BrowserKey{67}, true));
  assert((keyboard.state(keys::c) == KeyState{true, true, false}));
  assert(!keyboard.dispatch(BrowserKey{67}, true));
  keyboard.finish_frame();
  assert((keyboard.state(keys::c) == KeyState{true, false, false}));
  assert(!keyboard.dispatch(BrowserKey{67}, true));
  assert(keyboard.dispatch(BrowserKey{67}, false));
  assert((keyboard.state(keys::c) == KeyState{false, false, true}));
  assert(!keyboard.dispatch(BrowserKey{67}, false));
  assert(keyboard.dispatch(BrowserKey{67}, true));
  assert((keyboard.state(keys::c) == KeyState{true, true, true}));
  keyboard.finish_frame();
  assert((keyboard.state(keys::c) == KeyState{true, false, false}));
  keyboard.reset();
  assert((keyboard.state(keys::c) == KeyState{}));
  assert(!keyboard.dispatch(BrowserKey{0}, true));
  assert(!keyboard.dispatch({NativeKey{512}, true}));
  assert(!keyboard.dispatch({NativeKey{0xffffffffu}, true}));
  assert((keyboard.state(NativeKey{0xffffffffu}) == KeyState{}));
}

void shift_and_alt() {
  Keyboard keyboard;
  assert(keyboard.dispatch(BrowserKey{16, KeyLocation::right}, true));
  assert(keyboard.state(keys::left_shift).held);
  assert(!keyboard.state(keys::right_shift).held);
  assert(!keyboard.dispatch(BrowserKey{16, KeyLocation::left}, true));
  assert(keyboard.dispatch(BrowserKey{16, KeyLocation::left}, false));
  assert(keyboard.state(keys::left_shift).released);
  assert(!keyboard.dispatch(BrowserKey{16, KeyLocation::right}, false));
  assert(!keyboard.alt_held());
  assert(keyboard.dispatch(BrowserKey{18, KeyLocation::left}, true));
  assert(keyboard.dispatch(BrowserKey{18, KeyLocation::right}, true));
  assert(keyboard.alt_held());
  assert(keyboard.dispatch(BrowserKey{18, KeyLocation::left}, false));
  assert(keyboard.alt_held());
  assert(keyboard.dispatch(BrowserKey{18, KeyLocation::right}, false));
  assert(!keyboard.alt_held());
}

void blur_and_frame_boundary() {
  Keyboard keyboard;
  assert(keyboard.dispatch({keys::escape, true}));
  assert(keyboard.dispatch({keys::x, true}));
  assert(keyboard.dispatch({keys::x, false}));
  keyboard.release_all();
  assert((keyboard.state(keys::escape) == KeyState{false, true, true}));
  assert((keyboard.state(keys::x) == KeyState{false, true, true}));
  assert((keyboard.state(keys::z) == KeyState{}));
  keyboard.release_all();
  assert((keyboard.state(keys::escape) == KeyState{false, true, true}));
  keyboard.finish_frame();
  assert((keyboard.state(keys::escape) == KeyState{}));
  assert((keyboard.state(keys::x) == KeyState{}));
  for (std::uint32_t code = 0; code < Keyboard::key_count; ++code)
    keyboard.dispatch({NativeKey{code}, true});
  keyboard.release_all();
  for (std::uint32_t code = 0; code < Keyboard::key_count; ++code) {
    const auto state = keyboard.state(NativeKey{code});
    assert(!state.held);
    assert(state.pressed == (code != keys::right_shift.value));
    assert(state.released == (code != keys::right_shift.value));
  }
  keyboard.reset();
  for (std::uint32_t code = 0; code < Keyboard::key_count; ++code)
    assert((keyboard.state(NativeKey{code}) == KeyState{}));
}

void ready_key_edges() {
  Keyboard keyboard;
  for (const auto key : {keys::enter, keys::keypad_enter, keys::return2}) {
    assert(keyboard.dispatch({key, true}));
    assert((keyboard.state(key) == KeyState{true, true, false}));
    keyboard.finish_frame();
    assert((keyboard.state(key) == KeyState{true, false, false}));
    assert(!keyboard.dispatch({key, true}));
    assert(keyboard.dispatch({key, false}));
    assert((keyboard.state(key) == KeyState{false, false, true}));
  }
}

}  // namespace

int main() {
  translation();
  edges();
  shift_and_alt();
  blur_and_frame_boundary();
  ready_key_edges();
}
