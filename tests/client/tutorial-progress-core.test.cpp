#include "core/tutorial_progress.hpp"

#include <cassert>
#include <cstdint>
#include <string_view>

using namespace florr::client::core;

int main() {
  using namespace std::literals;

  assert(tutorial_storage_key() == "florrio_tutorial"sv);
  auto missing = restore_tutorial(std::nullopt);
  assert(missing.stage == TutorialStage::init);
  assert(missing.active && missing.skip_completed_achievements);

  auto progress = restore_tutorial("ach0"sv);
  assert(progress.stage == TutorialStage::achievement_0);
  assert(progress.active && !progress.skip_completed_achievements);
  progress.advance_requested = true;
  assert(advance_tutorial_achievement(progress, {false, 0}));
  assert(progress.stage == TutorialStage::achievement_1);
  assert(!progress.advance_requested);

  progress = restore_tutorial("ach6"sv);
  progress.advance_requested = true;
  assert(advance_tutorial_achievement(progress, {false, 0}));
  assert(progress.stage == TutorialStage::achievement_7);
  assert(progress.skip_completed_achievements);
  assert(advance_tutorial_achievement(progress, {true, 100}));
  assert(progress.stage == TutorialStage::achievement_8);
  assert(advance_tutorial_achievement(progress, {true, 100}));
  assert(progress.stage == TutorialStage::complete);
  assert(finish_tutorial(progress, false));
  assert(!progress.active);
  assert(tutorial_saved_key(progress) == "complete"sv);

  const auto completed = restore_tutorial("complete"sv);
  assert(completed.stage == TutorialStage::init);
  assert(!completed.active);
  assert(tutorial_saved_key(completed) == "complete"sv);
}
