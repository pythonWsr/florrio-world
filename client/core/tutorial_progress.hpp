#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace florr::client::core {

enum class TutorialStage : std::uint8_t {
  init,
  start,
  achievement_0,
  achievement_1,
  achievement_2,
  achievement_3,
  achievement_5,
  achievement_6,
  achievement_7,
  achievement_8,
  complete,
};

struct TutorialProgress {
  TutorialStage stage{TutorialStage::init};
  bool active{true};
  bool skip_completed_achievements{};
  bool advance_requested{};
};

struct TutorialAchievementProgress {
  bool account_ready{};
  std::uint8_t completion{};
};

std::string_view tutorial_storage_key() noexcept;
std::string_view tutorial_stage_key(TutorialStage stage) noexcept;
std::optional<TutorialStage> tutorial_stage_from_key(std::string_view key) noexcept;

// The persisted-name selection from f451, not stage objects or their UI.
TutorialProgress restore_tutorial(
    std::optional<std::string_view> saved_key) noexcept;
std::string_view tutorial_saved_key(const TutorialProgress& progress) noexcept;

// Account progress belongs to the current achievement. The request is latched
// by the original stage UI; input hit testing and start-stage gates are separate.
bool advance_tutorial_achievement(TutorialProgress& progress,
                                  TutorialAchievementProgress achievement) noexcept;
bool finish_tutorial(TutorialProgress& progress, bool confirmed) noexcept;

}  // namespace florr::client::core
