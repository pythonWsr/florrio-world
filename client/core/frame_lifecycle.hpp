#pragma once

#include <cstdint>

namespace florr::client::core {

struct FrameTiming {
  double sample_ms{};
  double elapsed_ms{};
  float render_elapsed_ms{};
};

FrameTiming frame_timing(double sample_ms, double previous_sample_ms) noexcept;

using FrameCallback = void (*)(void*, const FrameTiming&) noexcept;

struct FrameHooks {
  void* context{};
  FrameCallback update_surface{};
  FrameCallback dispatch_input{};
  FrameCallback render{};
  FrameCallback flush{};
  FrameCallback finish_input{};
};

struct MainLoopInstaller {
  void* context{};
  void (*install)(void*) noexcept{};
};

enum class FrameStatus : std::uint8_t {
  completed,
  uninitialized,
  missing_hook,
  reentrant,
  already_scheduled,
};

class FrameLifecycle {
 public:
  bool seed(double previous_sample_ms) noexcept;
  FrameStatus frame(double sample_ms, const FrameHooks& hooks) noexcept;
  FrameStatus start(double previous_sample_ms, double first_sample_ms,
                    const FrameHooks& hooks,
                    const MainLoopInstaller& installer) noexcept;

  bool initialized() const noexcept { return initialized_; }
  bool scheduled() const noexcept { return scheduled_; }
  bool in_frame() const noexcept { return in_frame_; }
  double previous_sample_ms() const noexcept { return previous_sample_ms_; }

 private:
  double previous_sample_ms_{};
  bool initialized_{};
  bool in_frame_{};
  bool scheduled_{};
};

}  // namespace florr::client::core
