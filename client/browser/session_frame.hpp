#pragma once

#include "net/home_transport.hpp"
#include "net/home_world.hpp"
#include "ui/home_authorization_gates.hpp"

#include <cstdint>
#include <optional>

namespace florr::client::browser {

struct SessionSceneLatches {
  bool transition_latch{};
  bool warp_active{};
  bool owner_flag{};
  bool primary_latch{};
  bool fallback_latch{};
};

struct SessionSceneFacts {
  bool view_collection_nonempty{};
  bool first_view_present{};
  bool followed_entity_present{};
  bool scene_flags_present{};
  bool scene_flag{};
};

[[nodiscard]] SessionSceneFacts session_scene_facts(
    const net::HomeWorld& world) noexcept;
[[nodiscard]] ui::HomeSceneGateInput session_scene_gate(
    const SessionSceneLatches& latches, const SessionSceneFacts& facts) noexcept;

// Runs during root UI, after the session's world frame. It deliberately does
// not execute the later automatic-action command branch.
void advance_session_scene_latches(SessionSceneLatches& latches,
                                   const SessionSceneFacts& facts) noexcept;

// This is the transition arithmetic and surface-selection boundary, not the
// complete session lifecycle or a restored world renderer.
[[nodiscard]] float advance_session_scene_progress(float progress,
                                                   double delta_ms,
                                                   bool target) noexcept;
[[nodiscard]] float advance_session_socket_progress(float progress,
                                                    double delta_ms,
                                                    bool socket_open) noexcept;
[[nodiscard]] bool session_scene_uses_offscreen(float progress) noexcept;
[[nodiscard]] bool session_scene_transition_target(
    bool socket_open, const ui::HomeSceneGateInput& input) noexcept;

struct SessionFrameState {
  std::uint32_t generation{};
  bool socket_open{};
  bool first_view_present{};
  std::optional<std::uint32_t> first_view_handle{};
  std::optional<std::uint32_t> followed_entity{};
  ui::HomeSceneGateInput scene_gate;
  bool transition_target{};
  float scene_progress{};
  float socket_progress{};
  bool render_to_offscreen{true};
};

class SessionFrameOwner {
 public:
  void reset(std::uint32_t generation = 0) noexcept;

  // Updates owned references and the original linear scene transition. A
  // followed handle is retained only while its current generation is present.
  void observe(std::uint32_t generation, const net::HomeWorld& world,
               net::HomeConnectionPhase phase,
               const SessionSceneLatches& latches,
               double delta_ms) noexcept;

  [[nodiscard]] const SessionFrameState& state() const noexcept {
    return state_;
  }

 private:
  SessionFrameState state_{};
};

class SessionFrameEffects {
 public:
  virtual ~SessionFrameEffects() = default;
  virtual void consume_world() = 0;
  virtual void flush_transport() = 0;
  virtual void world_frame() = 0;
  virtual void root_ui() = 0;
};

// The caller observes transition inputs before dispatching this frame. New
// snapshots consumed here affect the next main-frame transition observation.
void dispatch_session_frame(SessionFrameEffects& effects);

}  // namespace florr::client::browser
