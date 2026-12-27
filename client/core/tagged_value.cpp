#include "core/tagged_value.hpp"

namespace florr::client::core {
namespace {

void write_wide_payload(LinearMemory memory, std::uint32_t destination,
                        std::uint64_t payload, std::uint8_t tag) noexcept {
  memory.store<std::uint64_t>(destination, 8, payload);
  memory.store<std::uint32_t>(destination, 0, tag);
}

}  // namespace

void write_u32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  write_wide_payload(memory, destination,
                     static_cast<std::uint64_t>(memory.load<std::uint32_t>(source)),
                     6);
}

void write_u16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  write_wide_payload(memory, destination,
                     static_cast<std::uint64_t>(memory.load<std::uint16_t>(source)),
                     6);
}

void write_u8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t, std::uint32_t source) noexcept {
  write_wide_payload(memory, destination,
                     static_cast<std::uint64_t>(memory.load<std::uint8_t>(source)),
                     6);
}

void write_i32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  write_wide_payload(
      memory, destination,
      static_cast<std::uint64_t>(static_cast<std::int64_t>(
          memory.load<std::int32_t>(source))),
      6);
}

void write_i16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  write_wide_payload(
      memory, destination,
      static_cast<std::uint64_t>(static_cast<std::int64_t>(
          memory.load<std::int16_t>(source))),
      6);
}

void write_i8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t, std::uint32_t source) noexcept {
  write_wide_payload(
      memory, destination,
      static_cast<std::uint64_t>(static_cast<std::int64_t>(
          memory.load<std::int8_t>(source))),
      6);
}

void write_byte_value(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t, std::uint32_t source) noexcept {
  memory.store<std::uint8_t>(destination, 8, memory.load<std::uint8_t>(source));
  memory.store<std::uint32_t>(destination, 0, 1);
}

}  // namespace florr::client::core
