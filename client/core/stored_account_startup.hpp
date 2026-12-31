#pragma once

#include "core/stored_account.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::core {

inline constexpr std::string_view legacy_account_key =
    "oauth2_token_DO_NOT_SHARE";

struct StoredAccountRecord {
  StoredAccountFields fields;
  std::uint32_t opaque_trailing_value{};
  std::uint32_t consumed{};
  bool complete{};
};

StoredAccountRecord parse_stored_account_record(
    std::span<const std::byte> decoded);

// The whole original admission boundary remains external and required.
// Neither the parser nor startup loader supplies a verification algorithm.
struct StoredAccountVerification {
  void* context{};
  bool (*verify)(void*, const StoredAccount&,
                 std::span<const std::byte> decoded){};
};

class StoredAccountStartup {
 public:
  explicit StoredAccountStartup(StoredAccountVerification verification);
  void initialize(StoredAccountOwner& owner, LocalStorage& storage) const;

 private:
  StoredAccountVerification verification_;
};

}  // namespace florr::client::core
