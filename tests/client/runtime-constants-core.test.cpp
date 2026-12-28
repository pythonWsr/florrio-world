#include "core/runtime_constants.hpp"
#include "core/tutorial_progress.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <type_traits>

using namespace florr::client::core;

static_assert(std::is_same_v<decltype(constant_3371(0)), std::string_view>);
static_assert(std::is_same_v<decltype(constant_7138(0)), std::string_view>);
static_assert(!std::is_convertible_v<TutorialStage, std::uint32_t>);

int main() {
  using namespace std::literals;
  const std::array values{
      "SkTrimPE"sv, "init"sv, "start"sv, "ach0"sv, "ach1"sv, "ach2"sv,
      "ach3"sv, "ach5"sv, "ach6"sv, "ach7"sv, "complete"sv, "ach8"sv,
  };
  using Getter = std::string_view (*)(std::uint32_t) noexcept;
  const std::array<Getter, values.size()> getters{
      constant_3371, constant_7138, constant_7142, constant_7144,
      constant_7146, constant_7148, constant_7150, constant_7152,
      constant_7154, constant_7156, constant_7167, constant_7177,
  };

  for (std::size_t i = 0; i < values.size(); ++i) {
    assert(getters[i](0) == values[i]);
    assert(getters[i](std::numeric_limits<std::uint32_t>::max()) == values[i]);
    for (std::size_t j = 0; j < i; ++j) {
      assert(values[i] != values[j]);
    }
  }

  const std::array stages{
      TutorialStage::init, TutorialStage::start, TutorialStage::achievement_0,
      TutorialStage::achievement_1, TutorialStage::achievement_2,
      TutorialStage::achievement_3, TutorialStage::achievement_5,
      TutorialStage::achievement_6, TutorialStage::achievement_7,
      TutorialStage::complete, TutorialStage::achievement_8,
  };
  assert(tutorial_storage_key() == "florrio_tutorial");
  assert(!tutorial_stage_from_key(constant_3371(0)));
  for (std::size_t i = 0; i < stages.size(); ++i) {
    const auto key = values[i + 1];
    assert(tutorial_stage_key(stages[i]) == key);
    assert(tutorial_stage_from_key(key) == stages[i]);
    const auto resumed = restore_tutorial(key);
    if (stages[i] == TutorialStage::complete) {
      assert(resumed.stage == TutorialStage::init);
      assert(!resumed.active);
    } else {
      assert(resumed.stage == stages[i]);
      assert(resumed.active);
    }
    assert(!resumed.skip_completed_achievements);
    assert(!resumed.advance_requested);
    assert(tutorial_saved_key(resumed) == key);
  }

  const auto missing = restore_tutorial(std::nullopt);
  assert(missing.stage == TutorialStage::init && missing.active);
  assert(missing.skip_completed_achievements && !missing.advance_requested);
  assert(tutorial_saved_key(missing) == "init");
  const std::array invalid{
      ""sv, "ach4"sv, "ach9"sv, "ach00"sv, "ACH0"sv, " start"sv,
      "start "sv, "start\n"sv, "complete!"sv, "ach0\0extra"sv,
  };
  for (const auto key : invalid) {
    assert(!tutorial_stage_from_key(key));
    const auto resumed = restore_tutorial(key);
    assert(resumed.stage == TutorialStage::init && resumed.active);
    assert(!resumed.skip_completed_achievements && !resumed.advance_requested);
  }

  const auto invalid_stage = static_cast<TutorialStage>(255);
  assert(tutorial_stage_key(invalid_stage).empty());
  assert(tutorial_saved_key({invalid_stage, true}).empty());
  assert(tutorial_saved_key({invalid_stage, false}) == "complete");
  const auto bounded = "start.trailing"sv.substr(0, 5);
  assert(tutorial_stage_from_key(bounded) == TutorialStage::start);

  const std::array achievement_stages{
      TutorialStage::achievement_0, TutorialStage::achievement_1,
      TutorialStage::achievement_2, TutorialStage::achievement_3,
      TutorialStage::achievement_5, TutorialStage::achievement_6,
      TutorialStage::achievement_7, TutorialStage::achievement_8,
      TutorialStage::complete,
  };
  for (std::size_t i = 0; i + 1 < achievement_stages.size(); ++i) {
    for (const bool ready : {false, true}) {
      for (const auto completion : {std::uint8_t{0}, std::uint8_t{99},
                                    std::uint8_t{100}, std::uint8_t{255}}) {
        for (const bool skip_completed : {false, true}) {
          for (const bool requested : {false, true}) {
            TutorialProgress progress{achievement_stages[i], true,
                                      skip_completed, requested};
            const bool automatic = skip_completed && ready && completion >= 100;
            const bool expected = automatic || requested;
            assert(advance_tutorial_achievement(progress, {ready, completion}) ==
                   expected);
            assert(progress.active);
            if (expected) {
              assert(progress.stage == achievement_stages[i + 1]);
              assert(!progress.advance_requested);
              assert(progress.skip_completed_achievements ==
                     (automatic || progress.stage == TutorialStage::achievement_7));
            } else {
              assert(progress.stage == achievement_stages[i]);
              assert(!progress.skip_completed_achievements);
            }
          }
        }
      }
    }
  }

  auto chain = restore_tutorial("ach0"sv);
  chain.skip_completed_achievements = true;
  for (std::size_t i = 1; i < achievement_stages.size(); ++i) {
    assert(advance_tutorial_achievement(chain, {true, 100}));
    assert(chain.stage == achievement_stages[i]);
    assert(chain.skip_completed_achievements);
  }
  assert(finish_tutorial(chain, false));
  assert(!chain.active && tutorial_saved_key(chain) == "complete");
  assert(!finish_tutorial(chain, true));
  assert(!advance_tutorial_achievement(chain, {true, 100}));

  auto clicked = restore_tutorial("ach6"sv);
  clicked.advance_requested = true;
  assert(advance_tutorial_achievement(clicked, {false, 0}));
  assert(clicked.stage == TutorialStage::achievement_7);
  assert(clicked.skip_completed_achievements);
  assert(!advance_tutorial_achievement(clicked, {true, 99}));
  assert(!clicked.skip_completed_achievements);
  clicked.advance_requested = true;
  assert(advance_tutorial_achievement(clicked, {false, 0}));
  assert(clicked.stage == TutorialStage::achievement_8);
  clicked.advance_requested = true;
  assert(advance_tutorial_achievement(clicked, {false, 0}));
  assert(clicked.stage == TutorialStage::complete);
  assert(!finish_tutorial(clicked, false));
  assert(clicked.active);
  assert(finish_tutorial(clicked, true));

  for (const auto stage :
       {TutorialStage::init, TutorialStage::start, invalid_stage}) {
    TutorialProgress untouched{stage, true, true, true};
    assert(!advance_tutorial_achievement(untouched, {true, 255}));
    assert(!finish_tutorial(untouched, true));
    assert(untouched.stage == stage && untouched.active &&
           untouched.skip_completed_achievements && untouched.advance_requested);
  }
  TutorialProgress inactive{TutorialStage::achievement_0, false, true, true};
  assert(!advance_tutorial_achievement(inactive, {true, 255}));
  assert(inactive.stage == TutorialStage::achievement_0 && !inactive.active &&
         inactive.skip_completed_achievements && inactive.advance_requested);
}
