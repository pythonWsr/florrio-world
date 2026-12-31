#pragma once

#include <cstdint>

namespace florr::client::input {

struct GameplayInputSample {
  std::uint32_t buttons{};
  float angle{};
  float distance{};
  std::uint8_t rotation_control{};
  float zoom{};
};

[[nodiscard]] std::uint8_t gameplay_rotation_control(float setting) noexcept;

struct GameplayInputPublication {
  GameplayInputSample previous{};
  double last_publication_ms{};
  bool sent_once{};
  bool pending{};

  [[nodiscard]] bool due(const GameplayInputSample& sample, double now_ms,
                         bool force = false) const noexcept;
  // Commit only after the caller has accepted the command into its queue.
  void record(const GameplayInputSample& sample, double now_ms) noexcept;
};

}  // namespace florr::client::input
