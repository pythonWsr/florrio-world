#include "host/decimal_parser_abi.hpp"

namespace florr::client::core {
namespace {

void write_result(LinearMemory memory, std::uint32_t result,
                  std::uint32_t end, DecimalParseError error) noexcept {
  memory.store<std::uint32_t>(result, 4, static_cast<std::uint32_t>(error));
  memory.store<std::uint32_t>(result, 0, end);
}

}  // namespace

void parse_signed_decimal32(LinearMemory memory, std::uint32_t result,
                            std::uint32_t first, std::uint32_t last,
                            std::uint32_t value, std::uint32_t) noexcept {
  if (last < first) {
    write_result(memory, result, first, DecimalParseError::InvalidArgument);
    return;
  }
  const auto bytes = memory.region(first, last - first);
  const auto parsed = parse_signed_decimal32(
      std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
  // f596 writes the value before publishing the result record on success.
  if (parsed.ok()) memory.store<std::int32_t>(value, 0, parsed.value);
  write_result(memory, result, first + static_cast<std::uint32_t>(parsed.end),
                 parsed.error);
}

}  // namespace florr::client::core
