#if defined(CLIENT_BROWSER_RUNTIME)

#include "input/keyboard.hpp"

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <cstdint>

EM_JS(bool, keyboard_host_available, (), {
  return typeof window !== 'undefined' && typeof document !== 'undefined';
});

namespace {

using florr::client::input::BrowserKey;
using florr::client::input::Keyboard;
using florr::client::input::KeyLocation;
using florr::client::input::NativeKey;

Keyboard keyboard;
bool attached{};

bool keyboard_event(int type, const EmscriptenKeyboardEvent* event,
                    void*) noexcept {
  keyboard.dispatch(
      BrowserKey{event->keyCode, static_cast<KeyLocation>(event->location),
                 event->key},
      type == EMSCRIPTEN_EVENT_KEYDOWN);
  return false;
}

bool blur_event(int, const EmscriptenFocusEvent*, void*) noexcept {
  keyboard.release_all();
  return false;
}

bool visibility_event(int, const EmscriptenVisibilityChangeEvent* event,
                      void*) noexcept {
  if (event->hidden) keyboard.release_all();
  return false;
}

void remove_listeners() noexcept {
  emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                 false, nullptr);
  emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                               false, nullptr);
  emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                              false, nullptr);
  emscripten_set_visibilitychange_callback(nullptr, false, nullptr);
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void client_keyboard_reset() { keyboard.reset(); }

EMSCRIPTEN_KEEPALIVE void client_keyboard_finish_frame() {
  keyboard.finish_frame();
}

EMSCRIPTEN_KEEPALIVE void client_keyboard_release_all() {
  keyboard.release_all();
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_keyboard_held(std::uint32_t code) {
  return keyboard.state(NativeKey{code}).held;
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_keyboard_pressed(std::uint32_t code) {
  return keyboard.state(NativeKey{code}).pressed;
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_keyboard_released(std::uint32_t code) {
  return keyboard.state(NativeKey{code}).released;
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_keyboard_alt_held() {
  return keyboard.alt_held();
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_keyboard_dispatch(
    std::uint32_t code, std::uint32_t down) {
  return keyboard.dispatch({NativeKey{code}, down != 0});
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_keyboard_attached() {
  return attached;
}

EMSCRIPTEN_KEEPALIVE int client_keyboard_attach() {
  if (attached) return EMSCRIPTEN_RESULT_SUCCESS;
  if (!keyboard_host_available()) return EMSCRIPTEN_RESULT_NOT_SUPPORTED;
  int result = emscripten_set_keydown_callback(
      EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false, keyboard_event);
  if (result == EMSCRIPTEN_RESULT_SUCCESS) {
    result = emscripten_set_keyup_callback(
        EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false, keyboard_event);
  }
  if (result == EMSCRIPTEN_RESULT_SUCCESS) {
    result = emscripten_set_blur_callback(
        EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false, blur_event);
  }
  if (result == EMSCRIPTEN_RESULT_SUCCESS) {
    result = emscripten_set_visibilitychange_callback(
        nullptr, false, visibility_event);
  }
  if (result != EMSCRIPTEN_RESULT_SUCCESS) {
    remove_listeners();
    return result;
  }
  attached = true;
  return EMSCRIPTEN_RESULT_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE void client_keyboard_detach() {
  if (!attached) return;
  remove_listeners();
  attached = false;
  keyboard.release_all();
}

}  // extern "C"

#else

#include "input/keyboard.hpp"

#include <cstdint>

namespace {

florr::client::input::Keyboard keyboard;

}  // namespace

extern "C" {

#define CLIENT_KEYBOARD_EXPORT(name) __attribute__((export_name(name)))

CLIENT_KEYBOARD_EXPORT("client_keyboard_reset")
void client_keyboard_reset() {
  keyboard.reset();
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_finish_frame")
void client_keyboard_finish_frame() {
  keyboard.finish_frame();
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_release_all")
void client_keyboard_release_all() {
  keyboard.release_all();
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_held")
std::uint32_t client_keyboard_held(std::uint32_t code) {
  return keyboard.state({code}).held;
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_pressed")
std::uint32_t client_keyboard_pressed(std::uint32_t code) {
  return keyboard.state({code}).pressed;
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_released")
std::uint32_t client_keyboard_released(std::uint32_t code) {
  return keyboard.state({code}).released;
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_alt_held")
std::uint32_t client_keyboard_alt_held() {
  return keyboard.alt_held();
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_dispatch")
std::uint32_t client_keyboard_dispatch(std::uint32_t code, std::uint32_t down) {
  return keyboard.dispatch({{code}, down != 0});
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_attached")
std::uint32_t client_keyboard_attached() {
  return 0;
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_attach")
int client_keyboard_attach() {
  return -1;
}

CLIENT_KEYBOARD_EXPORT("client_keyboard_detach")
void client_keyboard_detach() {
  keyboard.release_all();
}

#undef CLIENT_KEYBOARD_EXPORT

}  // extern "C"

#endif
