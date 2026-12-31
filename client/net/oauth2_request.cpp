#include "net/oauth2_request.hpp"

#include <limits>

namespace florr::client::net {

std::optional<std::size_t> oauth2_login_request_size(
    OAuth2LoginRequest request) noexcept {
  std::size_t size = 1;
  for (const auto value : {request.provider, request.code, request.additional,
                           request.redirect_uri}) {
    const auto end = value.find('\0');
    const auto length = end == std::string_view::npos ? value.size() : end;
    if (length >= std::numeric_limits<std::size_t>::max() - size)
      return std::nullopt;
    size += length + 1;
  }
  return size;
}

bool write_oauth2_login_request(PacketWriter& writer,
                                OAuth2LoginRequest request) noexcept {
  return writer.write_byte(24) && writer.write_cstring(request.provider) &&
         writer.write_cstring(request.code) &&
         writer.write_cstring(request.additional) &&
         writer.write_cstring(request.redirect_uri);
}

}  // namespace florr::client::net
