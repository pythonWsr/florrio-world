#pragma once

#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace florr::client::net {

struct PasskeyRegistration {
  std::vector<std::byte> credential_id;
  std::int32_t algorithm{};
  std::vector<std::byte> public_key;
  std::string client_data;
};

struct PasskeyAssertion {
  std::string client_data;
  std::vector<std::byte> authenticator_data;
  std::vector<std::byte> signature;
  std::string user_handle;
  std::vector<std::byte> credential_id;
};

// Sizes include the application command, not its reliable sequence.
std::optional<std::size_t> passkey_registration_size(
    const PasskeyRegistration& registration) noexcept;
std::optional<std::size_t> passkey_assertion_size(
    const PasskeyAssertion& assertion) noexcept;
bool write_passkey_registration(PacketWriter& writer,
                                const PasskeyRegistration& registration) noexcept;
bool write_passkey_assertion(PacketWriter& writer,
                             const PasskeyAssertion& assertion) noexcept;
bool write_passkey_challenge_request(PacketWriter& writer) noexcept;

// The dispatcher has already consumed the server command.
std::optional<std::vector<std::byte>> read_passkey_challenge(
    PacketReader& reader);

}  // namespace florr::client::net
