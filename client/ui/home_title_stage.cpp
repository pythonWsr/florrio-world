#include "ui/home_title_stage.hpp"

namespace florr::client::ui {

HomeTitleProfileFacts home_title_profile_facts(
    bool nickname_empty, std::uint32_t displayed_level,
    bool nickname_requirement_override,
    HomeTitlePasskeyPolicy passkey) noexcept {
  return {
      .nickname_empty = nickname_empty,
      .nickname_required = nickname_requirement_override || displayed_level >= 11,
      .passkey_prompt_required = passkey.browser_supports_passkeys &&
          !passkey.prompt_skipped && displayed_level >= 50 &&
          !passkey.profile_suppresses_prompt,
  };
}

HomeTitleStage select_home_title_stage(
    const HomeTitleStageInput& input) noexcept {
  if (!input.identity_intent) return HomeTitleStage::login_choices;
  if (!input.first_view_present) return HomeTitleStage::connecting;
  if (!input.profile_fresh || !input.account_present) {
    return HomeTitleStage::logging_in;
  }
  if (input.profile.nickname_empty && input.profile.nickname_required) {
    if (input.nickname_submission.pending &&
        input.now_ms - input.nickname_submission.submitted_at_ms < 2000.0) {
      return HomeTitleStage::nickname_pending;
    }
    return HomeTitleStage::nickname;
  }
  if (input.profile.passkey_prompt_required) {
    return HomeTitleStage::passkey_required;
  }
  constexpr std::uint8_t ready_permitted = 4;
  return input.first_view_flags & ready_permitted ? HomeTitleStage::ready
                                                : HomeTitleStage::loading;
}

}  // namespace florr::client::ui
