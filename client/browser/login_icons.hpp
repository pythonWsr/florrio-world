#pragma once

#include "browser/title_scene.hpp"
#include "render/vector_icon_renderer.hpp"
#include "ui/login_icon_paths.hpp"

#include <array>
#include <cstdint>

namespace florr::client::browser {

class LoginIconRenderer {
 public:
  LoginIconRenderer() noexcept;

  // The frame is the centered icon frame supplied by TitleScene.
  bool draw_icon(render::CanvasCommands& commands, std::uint32_t surface,
                 TitleLoginAction action,
                 const input::Affine& frame) noexcept;

  void release(render::CanvasCommands& commands) noexcept;
  void invalidate_surface(std::uint32_t surface) noexcept;
  // Pair with CanvasCommands::reset and a cleared host resource pool.
  void reset() noexcept;

 private:
  struct PathHandle {
    std::uint32_t id{};
    bool emitted{};
  };

  void draw_path(render::CanvasCommands& commands, std::uint32_t surface,
                 ui::LoginIconPath resource, const input::Affine& transform,
                 PathHandle& path) noexcept;

  render::VectorIconRenderer passkey_;
  std::array<PathHandle, 4> paths_{};
};

}  // namespace florr::client::browser
