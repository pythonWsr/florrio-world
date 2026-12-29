#include <SDL2/SDL.h>
#include <emscripten/bind.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace {

using emscripten::val;

struct WindowDeleter {
  void operator()(SDL_Window* window) const noexcept { SDL_DestroyWindow(window); }
};

struct ObservedEvent {
  std::string type;
  int code{};
  int key{};
  int x{};
  int y{};
  int repeat{};
  int button{};
  int state{};
  float precise_x{};
  float precise_y{};
  std::string text;
};

class LibraryBrowserProbe {
 public:
  LibraryBrowserProbe(int width, int height) {
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
      error_ = SDL_GetError();
      return;
    }
    initialized_ = true;
    window_.reset(SDL_CreateWindow(
        "SDL2 library fixture", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
        width, height,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI));
    if (!window_) {
      error_ = SDL_GetError();
      dispose();
      return;
    }
    SDL_StartTextInput();
  }

  ~LibraryBrowserProbe() { dispose(); }

  void poll() {
    if (!window_ || disposed_) return;
    ++frames_;
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
      ObservedEvent observed;
      switch (event.type) {
        case SDL_KEYDOWN:
        case SDL_KEYUP:
          observed.type = event.type == SDL_KEYDOWN ? "keydown" : "keyup";
          observed.code = event.key.keysym.scancode;
          observed.key = event.key.keysym.sym;
          observed.repeat = event.key.repeat;
          observed.state = event.key.state;
          break;
        case SDL_TEXTINPUT:
          observed.type = "text";
          observed.text = event.text.text;
          break;
        case SDL_MOUSEMOTION:
          observed.type = "motion";
          observed.x = event.motion.x;
          observed.y = event.motion.y;
          observed.state = event.motion.state;
          break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
          observed.type = event.type == SDL_MOUSEBUTTONDOWN ? "mousedown" : "mouseup";
          observed.x = event.button.x;
          observed.y = event.button.y;
          observed.button = event.button.button;
          observed.state = event.button.state;
          break;
        case SDL_MOUSEWHEEL:
          observed.type = "wheel";
          observed.x = event.wheel.x;
          observed.y = event.wheel.y;
          observed.precise_x = event.wheel.preciseX;
          observed.precise_y = event.wheel.preciseY;
          break;
        case SDL_WINDOWEVENT:
          observed.type = "window";
          observed.code = event.window.event;
          observed.x = event.window.data1;
          observed.y = event.window.data2;
          break;
        case SDL_FINGERDOWN:
        case SDL_FINGERUP:
        case SDL_FINGERMOTION:
          observed.type = event.type == SDL_FINGERDOWN ? "touchdown"
                          : event.type == SDL_FINGERUP ? "touchup"
                                                      : "touchmove";
          observed.precise_x = event.tfinger.x;
          observed.precise_y = event.tfinger.y;
          break;
        default:
          observed.type = "other";
          observed.code = static_cast<int>(event.type);
      }
      ++event_count_;
      if (events_.size() < 512) events_.push_back(std::move(observed));
      else ++dropped_;
    }
    render();
  }

  void clear() {
    events_.clear();
    dropped_ = 0;
  }

  void dispose() noexcept {
    if (disposed_) return;
    if (initialized_) {
      SDL_StopTextInput();
      window_.reset();
      SDL_Quit();
    }
    disposed_ = true;
  }

  val snapshot() const {
    auto result = val::object();
    result.set("initialized", initialized_);
    result.set("disposed", disposed_);
    result.set("frames", frames_);
    result.set("eventCount", event_count_);
    result.set("dropped", dropped_);
    result.set("wasInit", SDL_WasInit(0));
    result.set("error", error_);
    SDL_version version{};
    SDL_GetVersion(&version);
    result.set("version", std::to_string(version.major) + "." +
                              std::to_string(version.minor) + "." +
                              std::to_string(version.patch));
    int width = 0, height = 0, pixel_width = 0, pixel_height = 0;
    bool a_pressed = false, c_pressed = false;
    if (window_) {
      SDL_GetWindowSize(window_.get(), &width, &height);
      SDL_GetWindowSizeInPixels(window_.get(), &pixel_width, &pixel_height);
      const auto* keyboard = SDL_GetKeyboardState(nullptr);
      a_pressed = keyboard[SDL_SCANCODE_A] != 0;
      c_pressed = keyboard[SDL_SCANCODE_C] != 0;
    }
    result.set("width", width);
    result.set("height", height);
    result.set("pixelWidth", pixel_width);
    result.set("pixelHeight", pixel_height);
    result.set("aPressed", a_pressed);
    result.set("cPressed", c_pressed);
    auto events = val::array();
    for (const auto& event : events_) {
      auto item = val::object();
      item.set("type", event.type);
      item.set("code", event.code);
      item.set("key", event.key);
      item.set("x", event.x);
      item.set("y", event.y);
      item.set("repeat", event.repeat);
      item.set("button", event.button);
      item.set("state", event.state);
      item.set("preciseX", event.precise_x);
      item.set("preciseY", event.precise_y);
      item.set("text", event.text);
      events.call<void>("push", item);
    }
    result.set("events", events);
    return result;
  }

 private:
  void render() {
    auto* surface = SDL_GetWindowSurface(window_.get());
    if (!surface) {
      error_ = SDL_GetError();
      return;
    }
    SDL_FillRect(surface, nullptr, SDL_MapRGB(surface->format, 242, 246, 249));
    const int side = std::max(12, std::min(surface->w, surface->h) / 7);
    SDL_Rect first{side, side, side * 2, side * 2};
    SDL_Rect second{surface->w - side * 3, surface->h - side * 3,
                    side * 2, side * 2};
    SDL_Rect moving{static_cast<int>(frames_ % 120) * (surface->w - side) / 120,
                    surface->h / 2, side, side};
    SDL_FillRect(surface, &first, SDL_MapRGB(surface->format, 43, 160, 114));
    SDL_FillRect(surface, &second, SDL_MapRGB(surface->format, 224, 87, 102));
    SDL_FillRect(surface, &moving, SDL_MapRGB(surface->format, 48, 122, 191));
    if (SDL_UpdateWindowSurface(window_.get()) != 0) error_ = SDL_GetError();
  }

  std::unique_ptr<SDL_Window, WindowDeleter> window_;
  std::vector<ObservedEvent> events_;
  std::string error_;
  std::uint32_t frames_{};
  std::uint32_t event_count_{};
  std::uint32_t dropped_{};
  bool initialized_{};
  bool disposed_{};
};

}  // namespace

EMSCRIPTEN_BINDINGS(library_browser_probe) {
  emscripten::class_<LibraryBrowserProbe>("LibraryBrowserProbe")
      .constructor<int, int>()
      .function("poll", &LibraryBrowserProbe::poll)
      .function("clear", &LibraryBrowserProbe::clear)
      .function("snapshot", &LibraryBrowserProbe::snapshot)
      .function("dispose", &LibraryBrowserProbe::dispose);
}
