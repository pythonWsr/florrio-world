#include "core/tagged_value.hpp"

namespace florr::client::core {

TaggedValueTag tagged_value_tag(const TaggedValue& value) noexcept {
  return std::holds_alternative<TaggedByte>(value) ? TaggedValueTag::byte
                                                  : TaggedValueTag::integer;
}

TaggedValue make_integer_value(std::uint32_t value) noexcept {
  return TaggedInteger{value};
}

TaggedValue make_integer_value(std::uint16_t value) noexcept {
  return TaggedInteger{value};
}

TaggedValue make_integer_value(std::uint8_t value) noexcept {
  return TaggedInteger{value};
}

TaggedValue make_integer_value(std::int32_t value) noexcept {
  return TaggedInteger{value};
}

TaggedValue make_integer_value(std::int16_t value) noexcept {
  return TaggedInteger{value};
}

TaggedValue make_integer_value(std::int8_t value) noexcept {
  return TaggedInteger{value};
}

TaggedValue make_byte_value(std::uint8_t value) noexcept {
  return TaggedByte{value};
}

}  // namespace florr::client::core
