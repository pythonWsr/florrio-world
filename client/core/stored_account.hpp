#pragma once

#include "core/local_storage.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace florr::client::core {

inline constexpr std::string_view stored_account_key =
    "oauth2_data_DO_NOT_SHARE";

struct StoredAccountFields {
  std::string provider;
  std::string credential;
  std::string additional_credential;
  double retained_value{};
  std::string auxiliary;
  std::string resource_source;
};

class StoredAccountResource {
 public:
  virtual ~StoredAccountResource() = default;
};

struct StoredAccount {
  StoredAccountFields fields;
  std::unique_ptr<StoredAccountResource> resource;
};

class StoredAccountOwner;

// These are required capabilities, not fallback implementations. The original
// stored-record admission and persistence producer remain unrecovered.
struct StoredAccountCapabilities {
  void* context{};
  void (*initialize)(void*, StoredAccountOwner&, LocalStorage&){};
  std::string (*encode_persisted)(void*, const StoredAccountFields&){};
  std::unique_ptr<StoredAccountResource> (*make_resource)(
      void*, std::string_view source){};
};

struct StoredAccountLoginCleanup {
  void* context{};
  void (*clear_sign_in_selection)(void*) noexcept{};
  void (*clear_pending_login)(void*) noexcept{};
};

class StoredAccountOwner {
 public:
  StoredAccountOwner(LocalStorage& storage,
                     StoredAccountCapabilities capabilities);
  StoredAccountOwner(const StoredAccountOwner&) = delete;
  StoredAccountOwner& operator=(const StoredAccountOwner&) = delete;

  void ensure_initialized();
  // The initializer owns admission, including any clearing/removal decisions.
  // This operation alone does not mark lazy initialization complete.
  void install_initialized(std::optional<StoredAccountFields> fields);
  void apply_ingress(const StoredAccountFields& fields, bool skip_effects,
                     StoredAccountLoginCleanup cleanup);

  [[nodiscard]] bool initialized() const noexcept { return initialized_; }
  [[nodiscard]] const std::optional<StoredAccount>& account() const noexcept {
    return account_;
  }

 private:
  StoredAccount make_account(StoredAccountFields fields);
  void replace_ingress(const StoredAccountFields& fields);

  LocalStorage& storage_;
  StoredAccountCapabilities capabilities_;
  bool initialized_{};
  std::optional<StoredAccount> account_;
};

double normalize_stored_account_scalar(double value) noexcept;

}  // namespace florr::client::core
