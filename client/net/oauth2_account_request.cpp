#include "net/oauth2_account_request.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <limits>

namespace florr::client::net {

std::optional<std::size_t> oauth2_account_request_size(
    OAuth2AccountRequest request) noexcept {
  std::size_t size = 9;
  for (const auto value :
       {request.provider, request.credential, request.additional_credential}) {
    const auto end = value.find('\0');
    const auto length = end == std::string_view::npos ? value.size() : end;
    if (length >= std::numeric_limits<std::size_t>::max() - size)
      return std::nullopt;
    size += length + 1;
  }
  return size;
}

bool write_oauth2_account_request(PacketWriter& writer,
                                  OAuth2AccountRequest request) noexcept {
  std::array<std::byte, 8> scalar{};
  const auto bits = std::bit_cast<std::uint64_t>(request.retained_value);
  for (std::size_t index = 0; index < scalar.size(); ++index)
    scalar[index] = static_cast<std::byte>((bits >> (index * 8)) & 255u);
  return writer.write_byte(92) && writer.write_cstring(request.provider) &&
         writer.write_cstring(request.credential) &&
         writer.write_cstring(request.additional_credential) &&
         writer.write_bytes(scalar);
}

}  // namespace florr::client::net
