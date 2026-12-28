#pragma once

#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::host {

struct PlayerByteDraw {
  std::uint32_t transform{};
  std::uint8_t value{};

  bool operator==(const PlayerByteDraw&) const = default;
};

struct PlayerByteDrawSink {
  void* context{};
  void (*draw)(void*, PlayerByteDraw) noexcept{};

  void emit(PlayerByteDraw request) const noexcept {
    if (draw) draw(context, request);
  }
};

// Decodes the compatibility object graph at the host boundary. The renderer
// consumes draw requests and does not depend on this object layout.
void visit_player_byte_frame(core::LinearMemory memory,
                             std::uint32_t descriptor,
                             PlayerByteDrawSink sink) noexcept;

}  // namespace florr::client::host
