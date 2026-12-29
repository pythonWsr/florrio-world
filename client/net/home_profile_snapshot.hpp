#pragma once

#include "home_profile.hpp"
#include "packet_writer.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace florr::client::net {

inline constexpr std::string_view home_profile_cache_build =
    "52618caec8c835bda88ce34c17aa6214ef3f7f84";

// Conservative capacity for the canonical payload, including string NULs.
// The returned bound does not include the separate integrity trailer.
std::optional<std::size_t> home_profile_cache_payload_capacity(
    const HomeProfile& profile) noexcept;

// Serializes the cache's canonical profile through its sparse-list terminator.
// The input is a normalized value returned by read_home_profile.
// Tags excluded by the original cache writer stay excluded. This is not a
// complete cached_account_data value: integrity and text encoding are separate.
bool write_home_profile_cache_payload(PacketWriter& writer,
                                     const HomeProfile& profile) noexcept;

}  // namespace florr::client::net
