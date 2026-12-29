#include "net/passkey_request.hpp"

#include <limits>
#include <string_view>

namespace florr::client::net {
namespace {

std::size_t varuint_size(std::uint32_t value) noexcept {
  std::size_t size = 1;
  while (value >= 128) {
    value >>= 7;
    ++size;
  }
  return size;
}

std::size_t cstring_size(std::string_view value) noexcept {
  const auto end = value.find('\0');
  return (end == std::string_view::npos ? value.size() : end) + 1;
}

bool add_size(std::size_t& total, std::size_t size) noexcept {
  if (size > std::numeric_limits<std::uint32_t>::max() - total) return false;
  total += size;
  return true;
}

bool add_blob_size(std::size_t& total,
                   std::span<const std::byte> bytes) noexcept {
  return bytes.size() <= std::numeric_limits<std::uint32_t>::max() &&
         add_size(total, varuint_size(static_cast<std::uint32_t>(bytes.size()))) &&
         add_size(total, bytes.size());
}

std::uint32_t zigzag(std::int32_t value) noexcept {
  return (static_cast<std::uint32_t>(value) << 1) ^
         (value < 0 ? std::numeric_limits<std::uint32_t>::max() : 0u);
}

std::optional<std::size_t> registration_payload_size(
    const PasskeyRegistration& registration) noexcept {
  std::size_t size = 0;
  if (!add_blob_size(size, registration.credential_id) ||
      !add_size(size, varuint_size(zigzag(registration.algorithm))) ||
      !add_blob_size(size, registration.public_key) ||
      !add_size(size, cstring_size(registration.client_data))) {
    return std::nullopt;
  }
  return size;
}

std::optional<std::size_t> assertion_payload_size(
    const PasskeyAssertion& assertion) noexcept {
  std::size_t size = 0;
  if (!add_size(size, cstring_size(assertion.client_data)) ||
      !add_blob_size(size, assertion.authenticator_data) ||
      !add_blob_size(size, assertion.signature) ||
      !add_size(size, cstring_size(assertion.user_handle)) ||
      !add_blob_size(size, assertion.credential_id)) {
    return std::nullopt;
  }
  return size;
}

std::optional<std::size_t> envelope_size(
    std::optional<std::size_t> payload_size) noexcept {
  if (!payload_size) return std::nullopt;
  const auto overhead =
      1 + varuint_size(static_cast<std::uint32_t>(*payload_size));
  if (overhead > std::numeric_limits<std::size_t>::max() - *payload_size) {
    return std::nullopt;
  }
  return overhead + *payload_size;
}

bool write_blob(PacketWriter& writer,
                std::span<const std::byte> bytes) noexcept {
  return writer.write_varuint32(static_cast<std::uint32_t>(bytes.size())) &&
         writer.write_bytes(bytes);
}

}  // namespace

std::optional<std::size_t> passkey_registration_size(
    const PasskeyRegistration& registration) noexcept {
  return envelope_size(registration_payload_size(registration));
}

std::optional<std::size_t> passkey_assertion_size(
    const PasskeyAssertion& assertion) noexcept {
  return envelope_size(assertion_payload_size(assertion));
}

bool write_passkey_registration(
    PacketWriter& writer, const PasskeyRegistration& registration) noexcept {
  const auto payload_size = registration_payload_size(registration);
  return payload_size && writer.write_byte(1) &&
         writer.write_varuint32(static_cast<std::uint32_t>(*payload_size)) &&
         write_blob(writer, registration.credential_id) &&
         writer.write_varuint32(zigzag(registration.algorithm)) &&
         write_blob(writer, registration.public_key) &&
         writer.write_cstring(registration.client_data);
}

bool write_passkey_assertion(
    PacketWriter& writer, const PasskeyAssertion& assertion) noexcept {
  const auto payload_size = assertion_payload_size(assertion);
  return payload_size && writer.write_byte(57) &&
         writer.write_varuint32(static_cast<std::uint32_t>(*payload_size)) &&
         writer.write_cstring(assertion.client_data) &&
         write_blob(writer, assertion.authenticator_data) &&
         write_blob(writer, assertion.signature) &&
         writer.write_cstring(assertion.user_handle) &&
         write_blob(writer, assertion.credential_id);
}

bool write_passkey_challenge_request(PacketWriter& writer) noexcept {
  return writer.write_byte(46);
}

std::optional<std::vector<std::byte>> read_passkey_challenge(
    PacketReader& reader) {
  const auto size = reader.read_varuint32();
  const auto bytes = reader.read_bytes(size);
  if (reader.failed()) return std::nullopt;
  return std::vector<std::byte>{bytes.begin(), bytes.end()};
}

}  // namespace florr::client::net
