#include "host/tagged_value_abi.hpp"

namespace florr::client::host {

void write_tagged_value(core::LinearMemory memory, std::uint32_t destination,
                        const core::TaggedValue& value) noexcept {
  if (const auto* byte = std::get_if<core::TaggedByte>(&value)) {
    memory.store<std::uint8_t>(destination, 8, byte->value);
  } else {
    memory.store<std::int64_t>(
        destination, 8, std::get<core::TaggedInteger>(value).value);
  }
  memory.store<std::uint32_t>(
      destination, 0, static_cast<std::uint32_t>(core::tagged_value_tag(value)));
}

}  // namespace florr::client::host

namespace florr::client::core {

void write_u32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_integer_value(memory.load<std::uint32_t>(source)));
}

void write_u16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_integer_value(memory.load<std::uint16_t>(source)));
}

void write_u8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_integer_value(memory.load<std::uint8_t>(source)));
}

void write_i32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_integer_value(memory.load<std::int32_t>(source)));
}

void write_i16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_integer_value(memory.load<std::int16_t>(source)));
}

void write_i8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_integer_value(memory.load<std::int8_t>(source)));
}

void write_byte_value(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t, std::uint32_t source) noexcept {
  host::write_tagged_value(
      memory, destination, make_byte_value(memory.load<std::uint8_t>(source)));
}

}  // namespace florr::client::core
