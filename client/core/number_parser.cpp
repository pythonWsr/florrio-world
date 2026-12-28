#include "core/number_parser.hpp"

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <string>

namespace florr::client::core {

static_assert(sizeof(long double) == 16,
              "client number parsing requires Emscripten binary128 long double");
static_assert(std::numeric_limits<long double>::digits == 113,
              "client number parsing requires binary128 precision");
static_assert(std::numeric_limits<long double>::is_iec559,
              "client number parsing requires IEEE-754 long double");

double narrow_extended(long double value) noexcept {
  return static_cast<double>(value);
}

NumberParseResult parse_number(std::string_view input) noexcept {
  // strtod takes a NUL-terminated string. Keeping the copy here, at the
  // typed boundary, preserves embedded NULs in the supplied bounded view while
  // keeping all compatibility memory handling out of the semantic core.
  const std::string terminated(input);
  char* end = nullptr;
  const auto previous_errno = errno;
  errno = 0;
  const auto value = std::strtod(terminated.c_str(), &end);
  const auto parse_errno = errno;
  errno = previous_errno;

  const auto consumed =
      static_cast<std::size_t>(end - terminated.c_str());
  return {value, consumed, consumed != 0, parse_errno == ERANGE};
}

}  // namespace florr::client::core
