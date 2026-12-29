#pragma once

#include <cstdint>

namespace florr::client::ui {

enum class HomeTitleStage : std::uint8_t {
  login_choices,
  connecting,
  logging_in,
  nickname,
  nickname_pending,
  loading,
  passkey_required,
  ready,
};

struct HomeTitleProfileFacts {
  bool nickname_empty{true};
  bool nickname_required{};
  bool passkey_prompt_required{};
};

struct HomeTitlePasskeyPolicy {
  bool browser_supports_passkeys{};
  bool prompt_skipped{};
  bool profile_suppresses_prompt{};
};

// The override represents either proven nickname-requirement consumer role;
// it does not infer broader meanings for the source profile entitlements.
HomeTitleProfileFacts home_title_profile_facts(
    bool nickname_empty, std::uint32_t displayed_level,
    bool nickname_requirement_override,
    HomeTitlePasskeyPolicy passkey) noexcept;

struct HomeTitleNicknameSubmission {
  bool pending{};
  double submitted_at_ms{};
};

struct HomeTitleStageInput {
  bool identity_intent{};
  bool first_view_present{};
  bool profile_fresh{};
  bool account_present{};
  HomeTitleProfileFacts profile{};
  HomeTitleNicknameSubmission nickname_submission{};
  double now_ms{};
  std::uint8_t first_view_flags{};
};

// Input facts are an owned snapshot after resolving the selected identity and
// first view. Lazy owner initialization belongs to their respective owners.
HomeTitleStage select_home_title_stage(
    const HomeTitleStageInput& input) noexcept;

}  // namespace florr::client::ui
