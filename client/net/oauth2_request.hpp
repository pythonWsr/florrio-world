#pragma once

#include "net/packet_writer.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace florr::client::net {

struct OAuth2LoginRequest {
  std::string_view provider;
  std::string_view code;
  std::string_view redirect_uri;
  std::string_view additional;
};

std::optional<std::size_t> oauth2_login_request_size(
    OAuth2LoginRequest request) noexcept;

// An application command only. The existing reliable queue owns its sequence.
bool write_oauth2_login_request(PacketWriter& writer,
                                OAuth2LoginRequest request) noexcept;

}  // namespace florr::client::net
