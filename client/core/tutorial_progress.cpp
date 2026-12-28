#include "core/tutorial_progress.hpp"

#include <algorithm>
#include <array>

namespace florr::client::core {
namespace {

struct StageKey {
  TutorialStage stage;
  std::string_view key;
};

constexpr std::array kStageKeys{
    StageKey{TutorialStage::init, "init"},
    StageKey{TutorialStage::start, "start"},
    StageKey{TutorialStage::achievement_0, "ach0"},
    StageKey{TutorialStage::achievement_1, "ach1"},
    StageKey{TutorialStage::achievement_2, "ach2"},
    StageKey{TutorialStage::achievement_3, "ach3"},
    StageKey{TutorialStage::achievement_5, "ach5"},
    StageKey{TutorialStage::achievement_6, "ach6"},
    StageKey{TutorialStage::achievement_7, "ach7"},
    StageKey{TutorialStage::achievement_8, "ach8"},
    StageKey{TutorialStage::complete, "complete"},
};

std::optional<TutorialStage> next_achievement_stage(TutorialStage stage) noexcept {
  switch (stage) {
    case TutorialStage::achievement_0: return TutorialStage::achievement_1;
    case TutorialStage::achievement_1: return TutorialStage::achievement_2;
    case TutorialStage::achievement_2: return TutorialStage::achievement_3;
    case TutorialStage::achievement_3: return TutorialStage::achievement_5;
    case TutorialStage::achievement_5: return TutorialStage::achievement_6;
    case TutorialStage::achievement_6: return TutorialStage::achievement_7;
    case TutorialStage::achievement_7: return TutorialStage::achievement_8;
    case TutorialStage::achievement_8: return TutorialStage::complete;
    default: return std::nullopt;
  }
}

}  // namespace

std::string_view tutorial_storage_key() noexcept {
  return "florrio_tutorial";
}

std::string_view tutorial_stage_key(TutorialStage stage) noexcept {
  const auto entry = std::find_if(kStageKeys.begin(), kStageKeys.end(),
                                 [stage](const StageKey& value) {
                                   return value.stage == stage;
                                 });
  return entry == kStageKeys.end() ? std::string_view{} : entry->key;
}

std::optional<TutorialStage> tutorial_stage_from_key(
    std::string_view key) noexcept {
  const auto entry = std::find_if(kStageKeys.begin(), kStageKeys.end(),
                                 [key](const StageKey& value) {
                                   return value.key == key;
                                 });
  if (entry == kStageKeys.end()) return std::nullopt;
  return entry->stage;
}

TutorialProgress restore_tutorial(
    std::optional<std::string_view> saved_key) noexcept {
  if (!saved_key) return {.skip_completed_achievements = true};
  const auto stage = tutorial_stage_from_key(*saved_key);
  if (!stage) return {};
  // f451 retains its initial object when the persisted marker is complete.
  if (*stage == TutorialStage::complete) return {TutorialStage::init, false};
  return {*stage, true};
}

std::string_view tutorial_saved_key(const TutorialProgress& progress) noexcept {
  return tutorial_stage_key(progress.active ? progress.stage
                                            : TutorialStage::complete);
}

bool advance_tutorial_achievement(
    TutorialProgress& progress,
    TutorialAchievementProgress achievement) noexcept {
  const auto next = next_achievement_stage(progress.stage);
  if (!progress.active || !next) return false;
  const bool automatic = progress.skip_completed_achievements &&
                         achievement.account_ready &&
                         achievement.completion >= 100;
  if (!automatic) progress.skip_completed_achievements = false;
  if (!automatic && !progress.advance_requested) return false;
  progress.stage = *next;
  progress.advance_requested = false;
  if (*next == TutorialStage::achievement_7) {
    progress.skip_completed_achievements = true;
  }
  return true;
}

bool finish_tutorial(TutorialProgress& progress, bool confirmed) noexcept {
  if (!progress.active || progress.stage != TutorialStage::complete ||
      (!confirmed && !progress.skip_completed_achievements)) {
    return false;
  }
  progress.active = false;
  return true;
}

}  // namespace florr::client::core
