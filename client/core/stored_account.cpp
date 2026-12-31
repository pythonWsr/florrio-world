#include "core/stored_account.hpp"

#include <cmath>
#include <utility>

namespace florr::client::core {
namespace {

std::string cstring_copy(std::string_view value) {
  return std::string(value.substr(0, value.find('\0')));
}

}  // namespace

double normalize_stored_account_scalar(double value) noexcept {
  return std::isnormal(value) ? value : 0.0;
}

StoredAccountOwner::StoredAccountOwner(
    LocalStorage& storage, StoredAccountCapabilities capabilities)
    : storage_(storage), capabilities_(capabilities) {
  if (!capabilities_.initialize || !capabilities_.encode_persisted ||
      !capabilities_.make_resource)
    __builtin_trap();
}

StoredAccount StoredAccountOwner::make_account(StoredAccountFields fields) {
  fields.auxiliary = cstring_copy(fields.auxiliary);
  fields.resource_source = cstring_copy(fields.resource_source);
  StoredAccount result{std::move(fields), {}};
  if (!result.fields.resource_source.empty())
    result.resource = capabilities_.make_resource(
        capabilities_.context, result.fields.resource_source);
  return result;
}

void StoredAccountOwner::install_initialized(
    std::optional<StoredAccountFields> fields) {
  if (fields)
    account_.emplace(make_account(std::move(*fields)));
  else
    account_.reset();
}

void StoredAccountOwner::ensure_initialized() {
  if (initialized_) return;
  capabilities_.initialize(capabilities_.context, *this, storage_);
  initialized_ = true;
}

void StoredAccountOwner::replace_ingress(const StoredAccountFields& incoming) {
  auto auxiliary = cstring_copy(incoming.auxiliary);
  auto source = cstring_copy(incoming.resource_source);
  if (!account_) {
    auto fields = incoming;
    fields.auxiliary = std::move(auxiliary);
    fields.resource_source = std::move(source);
    account_.emplace(make_account(std::move(fields)));
    return;
  }

  auto& current = *account_;
  if (current.fields.resource_source != source) {
    current.resource.reset();
    if (!source.empty())
      current.resource =
          capabilities_.make_resource(capabilities_.context, source);
  }
  current.fields.provider = incoming.provider;
  current.fields.credential = incoming.credential;
  current.fields.additional_credential = incoming.additional_credential;
  current.fields.retained_value = incoming.retained_value;
  current.fields.auxiliary = std::move(auxiliary);
  current.fields.resource_source = std::move(source);
}

void StoredAccountOwner::apply_ingress(
    const StoredAccountFields& fields, bool skip_effects,
    StoredAccountLoginCleanup cleanup) {
  if (skip_effects) return;
  if (!cleanup.clear_sign_in_selection || !cleanup.clear_pending_login)
    __builtin_trap();
  ensure_initialized();
  replace_ingress(fields);
  if (fields.provider == "passkey") {
    storage_.remove(stored_account_key);
  } else {
    const auto encoded = capabilities_.encode_persisted(
        capabilities_.context, account_->fields);
    storage_.write(stored_account_key, encoded);
  }
  cleanup.clear_sign_in_selection(cleanup.context);
  cleanup.clear_pending_login(cleanup.context);
}

}  // namespace florr::client::core
