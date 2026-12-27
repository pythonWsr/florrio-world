#include "render/canvas_commands.hpp"

namespace florr::client::render {
namespace {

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
  const auto buffer = addresses_.buffer;
  clear_pending(buffer);
  const auto capacity = memory_.load<std::uint32_t>(buffer, 8);
  const auto size = memory_.load<std::uint32_t>(buffer, 4);
  const auto next = size + 1;
  const auto allocation = ensure(buffer, capacity, next, size);
  memory_.store<std::uint8_t>(allocation.write_base + size, 0, opcode);
  memory_.store<std::uint32_t>(buffer, 4, next);
  return next;
}

void CanvasCommands::emit(ContextCommand command, std::uint32_t context) const noexcept {
  record(static_cast<std::uint8_t>(command), context);
}

void CanvasCommands::emit(ScalarCommand command, std::uint32_t context,
                          float value) const noexcept {
  record(static_cast<std::uint8_t>(command), context, value);
}

void CanvasCommands::emit(PointCommand command, std::uint32_t context,
                          float x, float y) const noexcept {
  record(static_cast<std::uint8_t>(command), context, x, y);
}

void CanvasCommands::emit(FourScalarCommand command, std::uint32_t context,
                          std::array<float, 4> values) const noexcept {
  record(static_cast<std::uint8_t>(command), context,
         values[0], values[1], values[2], values[3]);
}

void CanvasCommands::emit(SixScalarCommand command, std::uint32_t context,
                          std::array<float, 6> values) const noexcept {
  record(static_cast<std::uint8_t>(command), context,
         values[0], values[1], values[2], values[3], values[4], values[5]);
}

void CanvasCommands::emit(ByteCommand command, std::uint32_t context,
                          std::uint32_t value) const noexcept {
  record(static_cast<std::uint8_t>(command), context, static_cast<std::uint8_t>(value));
}

void CanvasCommands::emit(WordCommand command, std::uint32_t context,
                          std::uint32_t value) const noexcept {
  record(static_cast<std::uint8_t>(command), context, value);
}

void CanvasCommands::emit(ColorCommand command, std::uint32_t context,
                          std::uint32_t red, std::uint32_t green,
                          std::uint32_t blue) const noexcept {
  record(static_cast<std::uint8_t>(command), context, static_cast<std::uint8_t>(red),
         static_cast<std::uint8_t>(green), static_cast<std::uint8_t>(blue));
}

void CanvasCommands::path_fill(std::uint32_t context, std::uint32_t path,
                               std::uint32_t rule) const noexcept {
  record(10, context, path, static_cast<std::uint8_t>(rule));
}

void CanvasCommands::arc(std::uint32_t context, float x, float y, float radius,
                         float start, float end, std::uint32_t anticlockwise) const noexcept {
  record(31, context, x, y, radius, start, end, static_cast<std::uint8_t>(anticlockwise));
}

void CanvasCommands::eight_scalars(std::uint32_t context,
                                   std::array<float, 8> values) const noexcept {
  record(30, context, values[0], values[1], values[2], values[3],
         values[4], values[5], values[6], values[7]);
}

void CanvasCommands::ellipse(std::uint32_t context, float x, float y, float radius_x,
                             float radius_y, float rotation) const noexcept {
  record(32, context, x, y, radius_x, radius_y, rotation,
         std::uint32_t{0}, std::uint32_t{1086918619}, std::uint8_t{0});
}

void CanvasCommands::three_words(std::uint32_t context, std::uint32_t first,
                                 std::uint32_t second) const noexcept {
  record(7, context, first, second);
}

void CanvasCommands::draw_image(std::uint32_t context, std::uint32_t image) const noexcept {
  record(34, context, image, std::uint32_t{0}, std::uint32_t{0});
}

void CanvasCommands::draw_image(std::uint32_t context, std::uint32_t image,
                                std::array<float, 4> destination) const noexcept {
  record(35, context, image, destination[0], destination[1], destination[2], destination[3]);
}

void CanvasCommands::draw_image(
    std::uint32_t context, std::uint32_t image,
    std::array<float, 8> source_and_destination) const noexcept {
  record(36, context, image, source_and_destination[0], source_and_destination[1],
         source_and_destination[2], source_and_destination[3], source_and_destination[4],
         source_and_destination[5], source_and_destination[6], source_and_destination[7]);
}

void CanvasCommands::color_stop(std::uint32_t resource, float offset,
                                std::uint32_t red, std::uint32_t green,
                                std::uint32_t blue, std::uint32_t alpha) const noexcept {
  record(59, resource, offset, static_cast<std::uint8_t>(red),
         static_cast<std::uint8_t>(green), static_cast<std::uint8_t>(blue),
         static_cast<std::uint8_t>(alpha));
}

void CanvasCommands::text(TextCommand command, std::uint32_t context, std::uint64_t text,
                          float x, float y) const noexcept {
  record(static_cast<std::uint8_t>(command), context, x, y);
  append_text(addresses_.buffer, static_cast<std::uint32_t>(text),
              static_cast<std::uint32_t>(text >> 32));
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

void CanvasCommands::return_id(std::uint32_t free_list, std::uint32_t id) const noexcept {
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
    std::uint32_t flags, std::uint32_t option,
    std::uint32_t width, std::uint32_t height) const noexcept {
  const auto id = take_id(addresses_.surface_next, addresses_.surface_free);
  record(0, id, width, height, static_cast<std::uint8_t>(option ? flags | 2 : flags));
  return id;
}

std::uint32_t CanvasCommands::create_resource57(
    std::uint32_t source, float value) const noexcept {
  const auto id = take_id(addresses_.resource57_next, addresses_.resource57_free);
  record(57, id, source, std::uint32_t{0}, std::uint32_t{0},
         std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0}, value);
  return id;
}

void CanvasCommands::release_surface(std::uint32_t surface) const noexcept {
  record(1, surface);
  return_id(addresses_.surface_free, surface);
}

void CanvasCommands::release_resource57(std::uint32_t resource) const noexcept {
  record(60, resource);
  return_id(addresses_.resource57_free, resource);
}

void CanvasCommands::release_resource62(std::uint32_t resource) const noexcept {
  record(62, resource);
  return_id(addresses_.resource62_free, resource);
}

void CanvasCommands::release_resource72(std::uint32_t resource) const noexcept {
  record(72, resource);
  return_id(addresses_.resource72_free, resource);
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
