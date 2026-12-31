#pragma once

#include "packet_reader.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace florr::client::net {

// This is only the version-12 prefix, not the complete native account data.
struct HomeProfilePrefix {
  std::string public_handle;
};

// The version-12 account fields decoded before the inventory counters.
// This is still only the native profile header, not the complete account blob.
struct HomeProfileHeader {
  std::string public_handle;
  std::string support_pin;
  std::string nickname;
  std::optional<std::uint64_t> ban_until;
  bool flag_after_ban{};
  std::int64_t first_signed_counter{};
  std::int64_t experience{};
};

// The fixed version-12 fields before the sparse extension list. Neutral names
// retain fields whose native UI meaning has not yet been established.
struct HomeProfileFixedFields {
  HomeProfileHeader header;
  std::array<std::uint32_t, 1190> inventory_counters{};
  std::array<std::uint8_t, 142> progress_bytes{};
  std::array<bool, 4> packed_flags{};
  std::int64_t signed_counter_after_progress{};

  bool discord_linked() const noexcept { return packed_flags[1]; }
  bool apple_linked() const noexcept { return packed_flags[2]; }
  bool passkey_linked() const noexcept { return packed_flags[3]; }
  bool overrides_nickname_level_threshold() const noexcept {
    return discord_linked() || apple_linked();
  }
  bool suppresses_passkey_prompt() const noexcept { return passkey_linked(); }
};

struct HomeProfileGallery {
  std::array<std::uint8_t, 85> mask{};
  std::array<std::uint64_t, 680> counts{};
};

struct HomeProfileDescriptorUnion {
  enum class Alternative { none, first, second };
  Alternative alternative{};
  TypeRarity descriptor{};
};

struct HomeProfileDescriptorCounters {
  std::uint32_t counter{};
  std::array<HomeProfileDescriptorUnion, 4> descriptors{};
};

struct HomeProfileShopOffer {
  TypeRarity descriptor{};
  std::uint8_t quantity{};
};

struct HomeProfileShop {
  std::array<HomeProfileShopOffer, 10> offers{};
};

struct HomeProfileTag14Value {
  std::uint64_t unsigned_counter{};
  std::uint32_t unsigned_value{};
};

// This is an owned wire boundary, not the original 967-byte settings object.
// Its structured settings semantics remain independent of the profile parser.
struct HomeProfileSettingsPayload {
  std::vector<std::byte> bytes;
};

struct HomeProfileTag16Value {
  double finite_value{};
  std::int64_t signed_counter{};
};

// Neutral tag names do not infer native UI meanings from the server's writer.
struct HomeProfileExtensions {
  std::array<std::uint8_t, 14> tag1_bitset{};
  HomeProfileGallery gallery;
  std::optional<bool> tag3_flag;
  HomeProfileDescriptorCounters tag5;
  std::uint16_t tag6{};
  std::uint32_t tag7{};
  std::optional<double> tag8;
  std::optional<double> tag9;
  std::optional<HomeProfileShop> shop;
  std::optional<double> tag11;
  std::uint32_t tag12{};
  std::optional<double> tag13;
  std::optional<HomeProfileTag14Value> tag14;
  std::optional<HomeProfileSettingsPayload> settings_payload;
  std::optional<HomeProfileTag16Value> tag16;
};

struct HomeProfile {
  HomeProfileFixedFields fixed;
  HomeProfileExtensions extensions;
};

// Consumes the version and first NUL-terminated string, leaving the rest unread.
// The result owns the handle. PacketReader retains independent diagnostics.
std::optional<HomeProfilePrefix> read_home_profile_prefix(PacketReader& reader);

// Consumes the version-12 native profile header and stops immediately before
// the first inventory counter. The result owns all three strings.
std::optional<HomeProfileHeader> read_home_profile_header(PacketReader& reader);

// Consumes the header and fixed fields, stopping before the first extension
// tag. Later failed reads preserve the installed header and native fallbacks.
std::optional<HomeProfileFixedFields> read_home_profile_fixed_fields(
    PacketReader& reader);

// Consumes the fixed fields and sparse extension list with native fallbacks.
// A present result does not imply authorization or profile readiness.
std::optional<HomeProfile> read_home_profile(PacketReader& reader);

}  // namespace florr::client::net
