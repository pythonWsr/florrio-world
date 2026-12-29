#include "ui/home_title_stage.hpp"

#include <bit>
#include <cassert>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

namespace {

namespace ui = florr::client::ui;

std::string_view name(ui::HomeTitleStage stage) {
  switch (stage) {
    case ui::HomeTitleStage::login_choices: return "login_choices";
    case ui::HomeTitleStage::connecting: return "connecting";
    case ui::HomeTitleStage::logging_in: return "logging_in";
    case ui::HomeTitleStage::nickname: return "nickname";
    case ui::HomeTitleStage::nickname_pending: return "nickname_pending";
    case ui::HomeTitleStage::loading: return "loading";
    case ui::HomeTitleStage::passkey_required: return "passkey_required";
    case ui::HomeTitleStage::ready: return "ready";
  }
  assert(false);
  return {};
}

double unhex_double(std::string_view value) {
  std::uint64_t bits{};
  const auto result = std::from_chars(value.data(), value.data() + value.size(), bits, 16);
  assert(result.ec == std::errc{} && result.ptr == value.data() + value.size());
  return std::bit_cast<double>(bits);
}

void observe() {
  ui::HomeTitleStageInput input;
  bool nickname_empty{}, override_requirement{}, pending{};
  std::uint32_t level{};
  ui::HomeTitlePasskeyPolicy passkey;
  std::string now_bits, submitted_bits;
  unsigned view_flags{};
  while (std::cin >> input.identity_intent >> input.first_view_present
         >> input.profile_fresh >> input.account_present >> nickname_empty
         >> level >> override_requirement >> passkey.browser_supports_passkeys
         >> passkey.prompt_skipped >> passkey.profile_suppresses_prompt
         >> pending >> now_bits >> submitted_bits >> view_flags) {
    input.profile = ui::home_title_profile_facts(
        nickname_empty, level, override_requirement, passkey);
    input.nickname_submission = {pending, unhex_double(submitted_bits)};
    input.now_ms = unhex_double(now_bits);
    input.first_view_flags = static_cast<std::uint8_t>(view_flags);
    std::cout << name(ui::select_home_title_stage(input)) << '\n';
  }
}

void priority() {
  ui::HomeTitleStageInput input;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::login_choices);
  input.identity_intent = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::connecting);
  input.first_view_present = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::logging_in);
  input.account_present = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::logging_in);
  input.profile_fresh = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::loading);
  input.first_view_flags = 4;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::ready);
  input.profile.passkey_prompt_required = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::passkey_required);
  input.profile.nickname_required = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname);
  input.nickname_submission.pending = true;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname_pending);
  input.profile.nickname_empty = false;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::passkey_required);
}

void profile_requirements() {
  const ui::HomeTitlePasskeyPolicy supported{true, false, false};
  for (const auto level : {0u, 1u, 10u, 11u, 49u, 50u, 200u, 0x80000000u, 0xffffffffu}) {
    const auto facts = ui::home_title_profile_facts(true, level, false, supported);
    assert(facts.nickname_empty);
    assert(facts.nickname_required == (level >= 11));
    assert(facts.passkey_prompt_required == (level >= 50));
  }
  assert(ui::home_title_profile_facts(false, 0, true, {}).nickname_required);
  assert(!ui::home_title_profile_facts(false, 200, true, {}).passkey_prompt_required);
  assert(!ui::home_title_profile_facts(false, 200, false, {true, true, false})
              .passkey_prompt_required);
  assert(!ui::home_title_profile_facts(false, 200, false, {true, false, true})
              .passkey_prompt_required);
}

void time_and_view_flags() {
  ui::HomeTitleStageInput input;
  input.identity_intent = input.first_view_present = true;
  input.profile_fresh = input.account_present = true;
  input.profile.nickname_empty = input.profile.nickname_required = true;
  input.nickname_submission.pending = true;
  input.now_ms = std::nextafter(2000.0, 0.0);
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname_pending);
  input.now_ms = 2000;
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname);
  assert(input.nickname_submission.pending);
  input.now_ms = std::numeric_limits<double>::quiet_NaN();
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname);
  input.now_ms = -std::numeric_limits<double>::infinity();
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname_pending);
  input.nickname_submission.submitted_at_ms = -std::numeric_limits<double>::infinity();
  assert(ui::select_home_title_stage(input) == ui::HomeTitleStage::nickname);

  input.profile.nickname_empty = false;
  for (unsigned flags = 0; flags < 256; ++flags) {
    input.first_view_flags = static_cast<std::uint8_t>(flags);
    assert(ui::select_home_title_stage(input) ==
           (flags & 4 ? ui::HomeTitleStage::ready : ui::HomeTitleStage::loading));
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
  } else {
    priority();
    profile_requirements();
    time_and_view_flags();
  }
}
