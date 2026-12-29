#include "render/vector_icon_path.hpp"

namespace florr::client::render {

void append_vector_icon_path(
    CanvasCommands& commands, std::uint32_t path,
    std::span<const VectorIconPathCommand> geometry) noexcept {
  for (const auto& command : geometry) {
    const auto& points = command.coordinates;
    switch (command.verb) {
      case VectorIconPathVerb::move:
        commands.path_move_to(path, points[0], points[1]);
        break;
      case VectorIconPathVerb::line:
        commands.path_line_to(path, points[0], points[1]);
        break;
      case VectorIconPathVerb::quadratic:
        commands.path_quadratic_to(
            path, {points[0], points[1], points[2], points[3]});
        break;
      case VectorIconPathVerb::cubic:
        commands.path_bezier_to(path, points);
        break;
      case VectorIconPathVerb::close:
        commands.path_close(path);
        break;
    }
  }
}

}  // namespace florr::client::render
