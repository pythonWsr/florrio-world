#pragma once

#include <cstdint>
#include <variant>

namespace florr::client::core {

enum class TaggedValueTag : std::uint32_t {
  byte = 1,
  integer = 6,
};

struct TaggedByte {
  std::uint8_t value{};
};

struct TaggedInteger {
  std::int64_t value{};
};

// The integer alternatives normalize their input width and signedness. A byte
// keeps its distinct tag and does not imply normalization to bool.
using TaggedValue = std::variant<TaggedByte, TaggedInteger>;

TaggedValueTag tagged_value_tag(const TaggedValue& value) noexcept;
TaggedValue make_integer_value(std::uint32_t value) noexcept;  // f5465
TaggedValue make_integer_value(std::uint16_t value) noexcept;  // f5466
TaggedValue make_integer_value(std::uint8_t value) noexcept;   // f5467
TaggedValue make_integer_value(std::int32_t value) noexcept;   // f5468
TaggedValue make_integer_value(std::int16_t value) noexcept;   // f5469
TaggedValue make_integer_value(std::int8_t value) noexcept;    // f5470
TaggedValue make_byte_value(std::uint8_t value) noexcept;      // f5471

}  // namespace florr::client::core
