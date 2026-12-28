#pragma once

#include "net/packet_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace florr::client::net {

struct TranslationEntity {
  enum class Kind { mob, petal };
  Kind kind{};
  std::uint32_t type{};
  std::uint8_t rarity{};
};

using TranslationArgument =
    std::variant<std::int32_t, std::uint32_t, double, std::string, TranslationEntity>;

enum class LocalizedArgumentError {
  none,
  malformed_packet,
  unsupported_tag,
  too_many_arguments,
  message_too_large,
};

// Recovery-side resource limits, not inferred limits of the frozen client.
inline constexpr std::uint32_t maximum_localized_arguments = 256;
inline constexpr std::size_t maximum_localized_argument_bytes = 64 * 1024;

struct LocalizedArgumentsResult {
  std::vector<TranslationArgument> arguments;
  LocalizedArgumentError error{};

  [[nodiscard]] bool ok() const noexcept {
    return error == LocalizedArgumentError::none;
  }
};

// Decodes the argument vector, not its preceding translation key. A failed
// decode returns no partial arguments; the reader remains at the failure point.
[[nodiscard]] LocalizedArgumentsResult decode_localized_arguments(
    PacketReader& reader);

}  // namespace florr::client::net
