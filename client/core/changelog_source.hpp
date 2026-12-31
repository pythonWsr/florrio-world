#pragma once

#include "core/changelog.hpp"
#include "core/local_storage.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace florr::client::core {

// Parsed views borrow either immutable resources or this owner's copied
// one-shot override. The owner must outlive all consumers of its document.
class ChangelogSource {
 public:
  ChangelogSource(LocalStorage& storage, std::string_view locale);
  ChangelogSource(const ChangelogSource&) = delete;
  ChangelogSource& operator=(const ChangelogSource&) = delete;
  ChangelogSource(ChangelogSource&&) = delete;
  ChangelogSource& operator=(ChangelogSource&&) = delete;

  const ChangelogDocument& document();
  bool initialized() const noexcept { return document_.has_value(); }

 private:
  LocalStorage& storage_;
  std::string locale_;
  std::optional<std::string> custom_source_;
  std::optional<ChangelogDocument> document_;
};

}  // namespace florr::client::core
