#include "browser/login_icons.hpp"

namespace florr::client::browser {
namespace {

input::Affine scaled(const input::Affine& matrix, float scale) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  return {zero_x + a * scale + c * 0.0f,
          zero_y + b * scale + d * 0.0f,
          zero_x + a * 0.0f + c * scale,
          zero_y + b * 0.0f + d * scale,
          x + a * 0.0f + c * 0.0f,
          y + b * 0.0f + d * 0.0f};
}

input::Affine translated(const input::Affine& matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f;
  const float zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f,
          zero_y + b + d * 0.0f,
          zero_x + a * 0.0f + c,
          zero_y + b * 0.0f + d,
          left + (a * x + c * y),
          top + (b * x + d * y)};
}

}  // namespace

LoginIconRenderer::LoginIconRenderer() noexcept
    : passkey_(ui::login_icon_path(ui::LoginIconPath::passkey)) {}

void LoginIconRenderer::draw_path(render::CanvasCommands& commands,
                                  std::uint32_t surface,
                                  ui::LoginIconPath resource,
                                  const input::Affine& transform,
                                  PathHandle& path) noexcept {
  const auto geometry = ui::login_icon_path(resource);
  if (!path.emitted) {
    path.id = commands.create_path();
    render::append_vector_icon_path(commands, path.id, geometry.commands);
    path.emitted = true;
  }
  commands.set_transform(surface, transform);
  commands.fill_path(surface, path.id, geometry.fill_rule);
}

bool LoginIconRenderer::draw_icon(render::CanvasCommands& commands,
                                  std::uint32_t surface,
                                  TitleLoginAction action,
                                  const input::Affine& frame) noexcept {
  if (action == TitleLoginAction::none) return false;
  commands.save(surface);
  commands.set_fill_color(surface, 255, 255, 255);
  switch (action) {
    case TitleLoginAction::guest: {
      commands.save(surface);
      commands.set_line_join(surface, render::LineJoin::round);
      commands.set_fill_color(surface, 23, 169, 33);
      const auto transform = scaled(frame, 0.4f);
      draw_path(commands, surface, ui::LoginIconPath::guest_fill, transform,
                paths_[0]);
      draw_path(commands, surface, ui::LoginIconPath::guest_outline, transform,
                paths_[1]);
      commands.begin_path(surface);
      commands.restore(surface);
      break;
    }
    case TitleLoginAction::passkey: {
      render::VectorIconDrawContext context{
          .surface = surface,
          .local = translated(scaled(frame, 1.0f / 512.0f), -256.0f, -256.0f),
          .matrix_dirty = true};
      passkey_.draw(commands, context);
      break;
    }
    case TitleLoginAction::discord:
      draw_path(commands, surface, ui::LoginIconPath::discord,
                translated(scaled(frame, 0x1.cd8568p-7f), -35.5f, -27.5f),
                paths_[2]);
      break;
    case TitleLoginAction::apple:
      draw_path(commands, surface, ui::LoginIconPath::apple,
                translated(scaled(scaled(frame, 0.5f), 0.002f), -421.0f,
                           -500.0f),
                paths_[3]);
      break;
    case TitleLoginAction::none:
      break;
  }
  commands.begin_path(surface);
  commands.restore(surface);
  return true;
}

void LoginIconRenderer::release(render::CanvasCommands& commands) noexcept {
  passkey_.release(commands);
  for (auto& path : paths_) {
    if (path.emitted) commands.release_path(path.id);
    path = {};
  }
}

void LoginIconRenderer::invalidate_surface(std::uint32_t surface) noexcept {
  passkey_.invalidate_surface(surface);
}

void LoginIconRenderer::reset() noexcept {
  passkey_.reset();
  paths_ = {};
}

}  // namespace florr::client::browser
