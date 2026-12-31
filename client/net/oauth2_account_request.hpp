#pragma once

#include "net/packet_writer.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace florr::client::net {

// The two credential strings and retained scalar remain opaque protocol data.
// Their provider-specific interpretation belongs to the account owner.
struct OAuth2AccountRequest {
  std::string_view provider;
  std::string_view credential;
  std::string_view additional_credential;
  double retained_value{};
};

std::optional<std::size_t> oauth2_account_request_size(
    OAuth2AccountRequest request) noexcept;
bool write_oauth2_account_request(PacketWriter& writer,
                                  OAuth2AccountRequest request) noexcept;

}  // namespace florr::client::net
