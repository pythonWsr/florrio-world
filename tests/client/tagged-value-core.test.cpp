#include "core/tagged_value.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace {

using namespace florr::client::core;

void integer_inputs_normalize_width_and_sign() {
  static_assert(std::is_same_v<decltype(TaggedInteger::value), std::int64_t>);
  const auto expect = [](TaggedValue value, std::int64_t expected) {
    assert(tagged_value_tag(value) == TaggedValueTag::integer);
    assert(std::get<TaggedInteger>(value).value == expected);
  };
  expect(make_integer_value(std::uint32_t{0xffffffffu}), 4294967295ll);
  expect(make_integer_value(std::uint16_t{0xffffu}), 65535);
  expect(make_integer_value(std::uint8_t{0xffu}), 255);
  expect(make_integer_value(std::int32_t{-1}), -1);
  expect(make_integer_value(std::numeric_limits<std::int32_t>::min()),
         -2147483648ll);
  expect(make_integer_value(std::int16_t{-32768}), -32768);
  expect(make_integer_value(std::int8_t{-128}), -128);
  expect(make_integer_value(std::int8_t{127}), 127);
  expect(make_integer_value(std::uint32_t{0}), 0);
}

void byte_values_keep_their_distinct_tag_and_full_byte() {
  static_assert(std::is_same_v<decltype(TaggedByte::value), std::uint8_t>);
  const auto byte = make_byte_value(0xfeu);
  const auto integer = make_integer_value(std::uint8_t{0xfeu});
  assert(tagged_value_tag(byte) == TaggedValueTag::byte);
  assert(std::get<TaggedByte>(byte).value == 0xfeu);
  assert(std::get<TaggedInteger>(integer).value == 0xfe);
  assert(std::get_if<TaggedInteger>(&byte) == nullptr);
  assert(std::get_if<TaggedByte>(&integer) == nullptr);
}

void values_own_their_payload() {
  auto source = make_integer_value(std::int16_t{-7});
  auto copy = source;
  std::get<TaggedInteger>(source).value = 8;
  assert(std::get<TaggedInteger>(copy).value == -7);
  copy = make_byte_value(5);
  assert(std::get<TaggedInteger>(source).value == 8);
  assert(std::get<TaggedByte>(copy).value == 5);
}

}  // namespace

int main() {
  integer_inputs_normalize_width_and_sign();
  byte_values_keep_their_distinct_tag_and_full_byte();
  values_own_their_payload();
}
