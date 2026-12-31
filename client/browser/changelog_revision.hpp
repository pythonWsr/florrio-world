#pragma once

#include "core/changelog.hpp"

#include <string>

namespace florr::client::browser {

// Uses the pinned wasm32 libc++ string hash; native-size hashes are not the
// original storage format.
std::string changelog_revision(const core::ChangelogEntry& entry);
std::string changelog_revision(const core::ChangelogDocument& document);

}  // namespace florr::client::browser
