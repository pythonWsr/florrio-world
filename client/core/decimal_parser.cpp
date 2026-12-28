#include "core/decimal_parser.hpp"

#include <charconv>
#include <system_error>

namespace florr::client::core {

ParsedDecimal32 parse_signed_decimal32(std::string_view input) noexcept {
  if (input.empty()) return {};
  std::int32_t value{};
  const auto converted =
      std::from_chars(input.data(), input.data() + input.size(), value, 10);
  const auto end = static_cast<std::size_t>(converted.ptr - input.data());
  if (converted.ec == std::errc::invalid_argument)
    return {0, DecimalParseError::InvalidArgument, 0};
  if (converted.ec == std::errc::result_out_of_range)
    return {end, DecimalParseError::ResultOutOfRange, 0};
  return {end, DecimalParseError::None, value};
}

}  // namespace florr::client::core
