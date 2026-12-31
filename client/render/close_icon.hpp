#pragma once

#include "input/rectangle.hpp"
#include "render/canvas_commands.hpp"

#include <optional>

namespace florr::client::render {

class CloseIcon {
 public:
  CloseIcon() = default;
  CloseIcon(const CloseIcon&) = delete;
  CloseIcon& operator=(const CloseIcon&) = delete;
  CloseIcon(CloseIcon&&) = delete;
  CloseIcon& operator=(CloseIcon&&) = delete;

  void draw(CanvasCommands& commands, std::uint32_t surface,
            input::Affine transform, float side) noexcept;
  void release(CanvasCommands& commands) noexcept;

 private:
  std::optional<std::uint32_t> path_;
};

}  // namespace florr::client::render
