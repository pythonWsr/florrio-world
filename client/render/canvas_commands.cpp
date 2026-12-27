#include "render/canvas_commands.hpp"

namespace florr::client::render {
namespace {

constexpr float full_turn = 0x1.921fb6p+2f;

std::uint32_t grown_capacity(std::uint32_t capacity, std::uint32_t required,
                            std::uint32_t initial) noexcept {
  auto next = capacity ? capacity << 1 : initial;
  std::uint32_t selected;
  do {
    selected = next;
    next <<= 1;
  } while (selected < required);
  return selected;
}

}  // namespace

void CanvasCommands::clear_pending(std::uint32_t buffer) const noexcept {
  if (memory_.load<std::uint32_t>(buffer)) {
    memory_.store<std::uint32_t>(buffer, 0, 0);
  }
}

CanvasCommands::Allocation CanvasCommands::ensure(
    std::uint32_t buffer, std::uint32_t capacity, std::uint32_t required,
    std::uint32_t preserved) const noexcept {
  if (capacity >= required) {
    const auto data = memory_.load<std::uint32_t>(buffer, 12);
    return {data, data};
  }
  const auto next = grown_capacity(capacity, required, 64);
  const auto previous = memory_.load<std::uint32_t>(buffer, 12);
  const auto allocation = calls_.allocate(calls_.user, next);
  const auto copied = calls_.copy(calls_.user, allocation, previous, preserved);
  calls_.release(calls_.user, previous);
  memory_.store<std::uint32_t>(buffer, 12, copied);
  memory_.store<std::uint32_t>(buffer, 8, next);
  return {allocation, copied};
}

std::uint32_t CanvasCommands::begin(std::uint8_t opcode) const noexcept {
  const auto buffer = addresses_.command_buffer;
  clear_pending(buffer);
  const auto capacity = memory_.load<std::uint32_t>(buffer, 8);
  const auto size = memory_.load<std::uint32_t>(buffer, 4);
  const auto next = size + 1;
  const auto allocation = ensure(buffer, capacity, next, size);
  memory_.store<std::uint8_t>(allocation.write_base + size, 0, opcode);
  memory_.store<std::uint32_t>(buffer, 4, next);
  return next;
}

void CanvasCommands::context(std::uint8_t opcode,
                             std::uint32_t context) const noexcept {
  record(opcode, context);
}

void CanvasCommands::scalar(std::uint8_t opcode, std::uint32_t context,
                            float value) const noexcept {
  record(opcode, context, value);
}

void CanvasCommands::point(std::uint8_t opcode, std::uint32_t context,
                           float x, float y) const noexcept {
  record(opcode, context, x, y);
}

void CanvasCommands::four_scalars(std::uint8_t opcode, std::uint32_t context,
                                  std::array<float, 4> values) const noexcept {
  record(opcode, context, values[0], values[1], values[2], values[3]);
}

void CanvasCommands::six_scalars(std::uint8_t opcode, std::uint32_t context,
                                 std::array<float, 6> values) const noexcept {
  record(opcode, context, values[0], values[1], values[2], values[3],
         values[4], values[5]);
}

void CanvasCommands::byte(std::uint8_t opcode, std::uint32_t context,
                          std::uint8_t value) const noexcept {
  record(opcode, context, value);
}

void CanvasCommands::word(std::uint8_t opcode, std::uint32_t context,
                          std::uint32_t value) const noexcept {
  record(opcode, context, value);
}

void CanvasCommands::color(std::uint8_t opcode, std::uint32_t context,
                           std::uint32_t red, std::uint32_t green,
                           std::uint32_t blue) const noexcept {
  record(opcode, context, static_cast<std::uint8_t>(red),
         static_cast<std::uint8_t>(green), static_cast<std::uint8_t>(blue));
}

void CanvasCommands::save(std::uint32_t context) const noexcept {
  this->context(3, context);
}

void CanvasCommands::restore(std::uint32_t context) const noexcept {
  this->context(4, context);
}

void CanvasCommands::reset_transform(std::uint32_t context) const noexcept {
  this->context(5, context);
}

void CanvasCommands::fill(std::uint32_t context) const noexcept {
  this->context(8, context);
}

void CanvasCommands::stroke(std::uint32_t context) const noexcept {
  this->context(9, context);
}

void CanvasCommands::clip(std::uint32_t context) const noexcept {
  this->context(12, context);
}

void CanvasCommands::begin_path(std::uint32_t context) const noexcept {
  this->context(14, context);
}

void CanvasCommands::close_path(std::uint32_t context) const noexcept {
  this->context(15, context);
}

void CanvasCommands::clear_canvas(std::uint32_t context) const noexcept {
  this->context(17, context);
}

void CanvasCommands::begin_layer(std::uint32_t context) const noexcept {
  this->context(73, context);
}

void CanvasCommands::end_layer(std::uint32_t context) const noexcept {
  this->context(74, context);
}

void CanvasCommands::set_transform(
    std::uint32_t context, std::array<float, 6> matrix) const noexcept {
  six_scalars(6, context, matrix);
}

void CanvasCommands::resize_canvas(std::uint32_t context, std::uint32_t width,
                                   std::uint32_t height) const noexcept {
  record(7, context, width, height);
}

void CanvasCommands::set_direction(std::uint32_t context,
                                   bool left_to_right) const noexcept {
  byte(2, context, static_cast<std::uint8_t>(left_to_right));
}

void CanvasCommands::set_global_alpha(std::uint32_t context,
                                      float alpha) const noexcept {
  scalar(25, context, alpha);
}

void CanvasCommands::set_line_width(std::uint32_t context,
                                    float width) const noexcept {
  scalar(33, context, width);
}

void CanvasCommands::set_font_size(std::uint32_t context,
                                   float pixels) const noexcept {
  scalar(42, context, pixels);
}

void CanvasCommands::set_text_align(std::uint32_t context,
                                    TextAlign align) const noexcept {
  byte(43, context, static_cast<std::uint8_t>(align));
}

void CanvasCommands::set_line_cap(std::uint32_t context,
                                  LineCap cap) const noexcept {
  byte(44, context, static_cast<std::uint8_t>(cap));
}

void CanvasCommands::set_line_join(std::uint32_t context,
                                   LineJoin join) const noexcept {
  byte(45, context, static_cast<std::uint8_t>(join));
}

void CanvasCommands::set_miter_limit(std::uint32_t context,
                                     float limit) const noexcept {
  scalar(46, context, limit);
}

void CanvasCommands::set_line_dash(std::uint32_t context, float first,
                                   float second) const noexcept {
  record(47, context, first, second);
}

void CanvasCommands::reset_line_dash(std::uint32_t context) const noexcept {
  this->context(48, context);
}

void CanvasCommands::set_line_dash_offset(std::uint32_t context,
                                          float offset) const noexcept {
  scalar(49, context, offset);
}

void CanvasCommands::set_composite_operation(
    std::uint32_t context, CompositeOperation operation) const noexcept {
  byte(50, context, static_cast<std::uint8_t>(operation));
}

void CanvasCommands::set_image_smoothing(std::uint32_t context,
                                         bool enabled) const noexcept {
  byte(52, context, static_cast<std::uint8_t>(enabled));
}

void CanvasCommands::set_fill_color(std::uint32_t context, std::uint32_t red,
                                    std::uint32_t green,
                                    std::uint32_t blue) const noexcept {
  color(21, context, red, green, blue);
}

void CanvasCommands::set_stroke_color(std::uint32_t context,
                                      std::uint32_t red, std::uint32_t green,
                                      std::uint32_t blue) const noexcept {
  color(22, context, red, green, blue);
}

void CanvasCommands::set_fill_gradient(std::uint32_t context,
                                       std::uint32_t gradient) const noexcept {
  word(23, context, gradient);
}

void CanvasCommands::set_stroke_gradient(
    std::uint32_t context, std::uint32_t gradient) const noexcept {
  word(24, context, gradient);
}

void CanvasCommands::move_to(std::uint32_t context, float x,
                             float y) const noexcept {
  point(26, context, x, y);
}

void CanvasCommands::line_to(std::uint32_t context, float x,
                             float y) const noexcept {
  point(27, context, x, y);
}

void CanvasCommands::quadratic_to(
    std::uint32_t context, std::array<float, 4> points) const noexcept {
  four_scalars(28, context, points);
}

void CanvasCommands::bezier_to(
    std::uint32_t context, std::array<float, 6> points) const noexcept {
  six_scalars(29, context, points);
}

void CanvasCommands::rect(std::uint32_t context,
                          std::array<float, 4> bounds) const noexcept {
  four_scalars(16, context, bounds);
}

void CanvasCommands::clear_rect(std::uint32_t context,
                                std::array<float, 4> bounds) const noexcept {
  four_scalars(18, context, bounds);
}

void CanvasCommands::fill_rect(std::uint32_t context,
                               std::array<float, 4> bounds) const noexcept {
  four_scalars(19, context, bounds);
}

void CanvasCommands::stroke_rect(std::uint32_t context,
                                 std::array<float, 4> bounds) const noexcept {
  four_scalars(20, context, bounds);
}

void CanvasCommands::rounded_rect(
    std::uint32_t context, std::array<float, 8> values) const noexcept {
  record(30, context, values[0], values[1], values[2], values[3],
         values[4], values[5], values[6], values[7]);
}

void CanvasCommands::arc(std::uint32_t context, float x, float y,
                         float radius, float start, float end,
                         bool anticlockwise) const noexcept {
  record(31, context, x, y, radius, start, end,
         static_cast<std::uint8_t>(anticlockwise));
}

void CanvasCommands::ellipse(std::uint32_t context, float x, float y,
                             float radius_x, float radius_y,
                             float rotation) const noexcept {
  record(32, context, x, y, radius_x, radius_y, rotation, 0.0f, full_turn,
         std::uint8_t{0});
}

void CanvasCommands::fill_path(std::uint32_t context, std::uint32_t path,
                               FillRule rule) const noexcept {
  record(10, context, path, static_cast<std::uint8_t>(rule));
}

void CanvasCommands::stroke_path(std::uint32_t context,
                                 std::uint32_t path) const noexcept {
  record(11, context, path);
}

void CanvasCommands::quadratic_to_path(
    std::uint32_t context, std::array<float, 4> points) const noexcept {
  four_scalars(68, context, points);
}

std::uint32_t CanvasCommands::create_path() const noexcept {
  const auto id = take_id(addresses_.next_path_id, addresses_.free_paths);
  record(61, id);
  return id;
}

void CanvasCommands::release_path(std::uint32_t path) const noexcept {
  record(62, path);
  return_id(addresses_.free_paths, path);
}

void CanvasCommands::path_move_to(std::uint32_t path, float x,
                                  float y) const noexcept {
  record(63, path, x, y);
}

void CanvasCommands::path_line_to(std::uint32_t path, float x,
                                  float y) const noexcept {
  record(64, path, x, y);
}

void CanvasCommands::path_rect(std::uint32_t path,
                               std::array<float, 4> bounds) const noexcept {
  four_scalars(65, path, bounds);
}

void CanvasCommands::path_arc(std::uint32_t path, float x, float y,
                              float radius, float start, float end,
                              bool anticlockwise) const noexcept {
  record(66, path, x, y, radius, start, end,
         static_cast<std::uint8_t>(anticlockwise));
}

void CanvasCommands::path_ellipse(std::uint32_t path, float x, float y,
                                  float radius_x, float radius_y,
                                  float rotation, float start, float end,
                                  bool anticlockwise) const noexcept {
  record(67, path, x, y, radius_x, radius_y, rotation, start, end,
         static_cast<std::uint8_t>(anticlockwise));
}

void CanvasCommands::path_quadratic_to(
    std::uint32_t path, std::array<float, 4> points) const noexcept {
  four_scalars(68, path, points);
}

void CanvasCommands::path_bezier_to(
    std::uint32_t path, std::array<float, 6> points) const noexcept {
  six_scalars(69, path, points);
}

void CanvasCommands::path_close(std::uint32_t path) const noexcept {
  record(70, path);
}

void CanvasCommands::draw_canvas(std::uint32_t context, std::uint32_t canvas,
                                 float x, float y) const noexcept {
  record(34, context, canvas, x, y);
}

void CanvasCommands::draw_canvas(std::uint32_t context, std::uint32_t canvas,
                                 std::array<float, 4> bounds) const noexcept {
  record(35, context, canvas, bounds[0], bounds[1], bounds[2], bounds[3]);
}

void CanvasCommands::draw_canvas(
    std::uint32_t context, std::uint32_t canvas,
    std::array<float, 8> source_and_destination) const noexcept {
  record(36, context, canvas, source_and_destination[0],
         source_and_destination[1], source_and_destination[2],
         source_and_destination[3], source_and_destination[4],
         source_and_destination[5], source_and_destination[6],
         source_and_destination[7]);
}

void CanvasCommands::draw_image(std::uint32_t context,
                                std::uint32_t image) const noexcept {
  record(37, context, image, 0.0f, 0.0f);
}

void CanvasCommands::draw_image(
    std::uint32_t context, std::uint32_t image,
    std::array<float, 4> destination) const noexcept {
  record(38, context, image, destination[0], destination[1], destination[2],
         destination[3]);
}

void CanvasCommands::draw_image(
    std::uint32_t context, std::uint32_t image,
    std::array<float, 8> source_and_destination) const noexcept {
  record(39, context, image, source_and_destination[0],
         source_and_destination[1], source_and_destination[2],
         source_and_destination[3], source_and_destination[4],
         source_and_destination[5], source_and_destination[6],
         source_and_destination[7]);
}

void CanvasCommands::release_image(std::uint32_t image) const noexcept {
  record(72, image);
  return_id(addresses_.free_images, image);
}

std::uint32_t CanvasCommands::create_linear_gradient(
    std::uint32_t context, float x0, float y0, float x1,
    float y1) const noexcept {
  const auto id = take_id(addresses_.next_gradient_id, addresses_.free_gradients);
  record(56, id, context, x0, y0, x1, y1);
  return id;
}

std::uint32_t CanvasCommands::create_radial_gradient(
    std::uint32_t context, float radius) const noexcept {
  return create_radial_gradient(context, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                radius);
}

std::uint32_t CanvasCommands::create_radial_gradient(
    std::uint32_t context, float x0, float y0, float radius0, float x1,
    float y1, float radius1) const noexcept {
  const auto id = take_id(addresses_.next_gradient_id, addresses_.free_gradients);
  record(57, id, context, x0, y0, radius0, x1, y1, radius1);
  return id;
}

std::uint32_t CanvasCommands::create_conic_gradient(
    std::uint32_t context, float start, float x, float y) const noexcept {
  const auto id = take_id(addresses_.next_gradient_id, addresses_.free_gradients);
  record(58, id, context, start, x, y);
  return id;
}

void CanvasCommands::add_gradient_color_stop(
    std::uint32_t gradient, float offset, std::uint32_t red,
    std::uint32_t green, std::uint32_t blue,
    std::uint32_t alpha) const noexcept {
  record(59, gradient, offset, static_cast<std::uint8_t>(red),
         static_cast<std::uint8_t>(green), static_cast<std::uint8_t>(blue),
         static_cast<std::uint8_t>(alpha));
}

void CanvasCommands::release_gradient(std::uint32_t gradient) const noexcept {
  record(60, gradient);
  return_id(addresses_.free_gradients, gradient);
}

void CanvasCommands::fill_text(std::uint32_t context, std::string_view text,
                               float x, float y) const noexcept {
  record(40, context, x, y);
  append_text_bytes(addresses_.command_buffer, text);
}

void CanvasCommands::stroke_text(std::uint32_t context, std::string_view text,
                                 float x, float y) const noexcept {
  record(41, context, x, y);
  append_text_bytes(addresses_.command_buffer, text);
}

std::uint32_t CanvasCommands::take_id(
    std::uint32_t counter, std::uint32_t free_list) const noexcept {
  const auto count = memory_.load<std::uint32_t>(free_list);
  if (count) {
    const auto data = memory_.load<std::uint32_t>(free_list, 8);
    const auto id = memory_.load<std::uint32_t>(data + (count << 2) - 4);
    memory_.store<std::uint32_t>(free_list, 0, count - 1);
    return id;
  }
  const auto id = memory_.load<std::uint32_t>(counter);
  memory_.store<std::uint32_t>(counter, 0, id + 1);
  return id;
}

void CanvasCommands::return_id(std::uint32_t free_list,
                               std::uint32_t id) const noexcept {
  const auto capacity = memory_.load<std::uint32_t>(free_list, 4);
  const auto count = memory_.load<std::uint32_t>(free_list);
  const auto required = count + 1;
  std::uint32_t data;
  if (capacity >= required) {
    data = memory_.load<std::uint32_t>(free_list, 8);
  } else {
    const auto next = grown_capacity(capacity, required, 16);
    const auto previous = memory_.load<std::uint32_t>(free_list, 8);
    data = calls_.allocate(calls_.user, next << 2);
    const auto copied = calls_.copy(calls_.user, data, previous, count << 2);
    calls_.release(calls_.user, previous);
    memory_.store<std::uint32_t>(free_list, 8, copied);
    memory_.store<std::uint32_t>(free_list, 4, next);
  }
  memory_.store<std::uint32_t>(data + (count << 2), 0, id);
  memory_.store<std::uint32_t>(free_list, 0, required);
}

std::uint32_t CanvasCommands::create_surface(
    std::uint32_t flags, std::uint32_t option, std::uint32_t width,
    std::uint32_t height) const noexcept {
  const auto id = take_id(addresses_.next_surface_id, addresses_.free_surfaces);
  record(0, id, width, height,
         static_cast<std::uint8_t>(option ? flags | 2 : flags));
  return id;
}

void CanvasCommands::release_surface(std::uint32_t surface) const noexcept {
  record(1, surface);
  return_id(addresses_.free_surfaces, surface);
}

void CanvasCommands::append_text_bytes(
    std::uint32_t buffer, std::string_view text) const noexcept {
  if (!text.empty() && text.size() >= 0xffffffffu) __builtin_trap();
  const auto count = static_cast<std::uint32_t>(text.size());
  clear_pending(buffer);
  const auto capacity = memory_.load<std::uint32_t>(buffer, 8);
  const auto size = memory_.load<std::uint32_t>(buffer, 4);
  const auto required = size + count;
  const auto allocation = ensure(buffer, capacity, required, size);
  for (std::uint32_t index = 0; index < count; ++index) {
    memory_.store<std::uint8_t>(
        allocation.write_base + size + index, 0,
        static_cast<std::uint8_t>(static_cast<unsigned char>(text[index])));
  }
  memory_.store<std::uint32_t>(buffer, 4, required);

  clear_pending(buffer);
  const auto trailing_capacity = memory_.load<std::uint32_t>(buffer, 8);
  const auto next = required + 1;
  const auto trailing = ensure(buffer, trailing_capacity, next, required);
  memory_.store<std::uint8_t>(trailing.write_base + required, 0, 0);
  memory_.store<std::uint32_t>(buffer, 4, next);
}

void CanvasCommands::append_text(std::uint32_t buffer, std::uint32_t source,
                                 std::uint32_t maximum_length) const noexcept {
  if (maximum_length) {
    const auto end = source + maximum_length;
    auto cursor = source;
    std::uint32_t count = 0;
    do {
      ++count;
      if (memory_.load<std::uint8_t>(cursor) == 0) {
        clear_pending(buffer);
        const auto capacity = memory_.load<std::uint32_t>(buffer, 8);
        const auto size = memory_.load<std::uint32_t>(buffer, 4);
        const auto required = size + count;
        const auto allocation = ensure(buffer, capacity, required, size);
        // This branch uses f365's return, unlike the ordinary append branch.
        calls_.copy(calls_.user, allocation.stored_base + size, source, count);
        memory_.store<std::uint32_t>(buffer, 4, required);
        return;
      }
      ++cursor;
    } while (cursor != end);
  }

  clear_pending(buffer);
  const auto capacity = memory_.load<std::uint32_t>(buffer, 8);
  const auto size = memory_.load<std::uint32_t>(buffer, 4);
  const auto required = size + maximum_length;
  const auto allocation = ensure(buffer, capacity, required, size);
  calls_.copy(calls_.user, allocation.write_base + size, source, maximum_length);
  memory_.store<std::uint32_t>(buffer, 4, required);

  clear_pending(buffer);
  const auto trailing_capacity = memory_.load<std::uint32_t>(buffer, 8);
  const auto next = required + 1;
  const auto trailing = ensure(buffer, trailing_capacity, next, required);
  memory_.store<std::uint8_t>(trailing.write_base + required, 0, 0);
  memory_.store<std::uint32_t>(buffer, 4, next);
}

}  // namespace florr::client::render
