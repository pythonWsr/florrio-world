#include "core/changelog_source.hpp"

namespace florr::client::core {

ChangelogSource::ChangelogSource(LocalStorage& storage, std::string_view locale)
    : storage_(storage), locale_(locale) {}

const ChangelogDocument& ChangelogSource::document() {
  if (document_) return *document_;
  const auto custom = storage_.read("florrio_custom_changelog");
  std::string_view source;
  if (custom) {
    custom_source_ = *custom;
    storage_.remove("florrio_custom_changelog");
    source = *custom_source_;
  } else {
    source = changelog_resource(locale_);
  }
  document_.emplace(parse_changelog(source));
  return *document_;
}

}  // namespace florr::client::core
