#pragma once

#include "render/canvas_commands.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace florr::client::render {

enum class VectorIconPathVerb : std::uint8_t {
  move,
  line,
  quadratic,
  cubic,
  close,
};

struct VectorIconPathCommand {
  VectorIconPathVerb verb{};
  std::array<float, 6> coordinates{};
};

struct VectorIconPathData {
  std::span<const VectorIconPathCommand> commands{};
  FillRule fill_rule{FillRule::even_odd};
};

void append_vector_icon_path(
    CanvasCommands& commands, std::uint32_t path,
    std::span<const VectorIconPathCommand> geometry) noexcept;

}  // namespace florr::client::render
