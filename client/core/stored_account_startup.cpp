#include "core/stored_account_startup.hpp"

#include "core/base64_record.hpp"
#include "net/packet_reader.hpp"

#include <string>
#include <utility>

namespace florr::client::core {

StoredAccountRecord parse_stored_account_record(
    std::span<const std::byte> decoded) {
  net::PacketReader reader(decoded);
  StoredAccountRecord result;
  result.fields.provider = std::string(reader.read_cstring());
  result.fields.credential = std::string(reader.read_cstring());
  result.fields.additional_credential = std::string(reader.read_cstring());
  result.fields.auxiliary = std::string(reader.read_cstring());
  result.fields.retained_value =
      normalize_stored_account_scalar(reader.read_float64());
  result.fields.resource_source = std::string(reader.read_cstring());
  result.opaque_trailing_value = reader.read_fixed_u32();
  result.consumed = reader.cursor();
  result.complete = !reader.failed();
  return result;
}

StoredAccountStartup::StoredAccountStartup(
    StoredAccountVerification verification)
    : verification_(verification) {
  if (!verification_.verify) __builtin_trap();
}

void StoredAccountStartup::initialize(StoredAccountOwner& owner,
                                      LocalStorage& storage) const {
  owner.install_initialized(std::nullopt);
  storage.remove(legacy_account_key);
  const auto encoded = storage.read(stored_account_key);
  if (!encoded) return;

  const auto decoded = decode_base64_record(*encoded);
  auto record = parse_stored_account_record(decoded);
  owner.install_initialized(std::move(record.fields));
  if (!verification_.verify(verification_.context, *owner.account(), decoded)) {
    owner.install_initialized(std::nullopt);
    return;
  }
  if (owner.account()->fields.provider == "passkey") {
    owner.install_initialized(std::nullopt);
    storage.remove(stored_account_key);
  }
}

}  // namespace florr::client::core
