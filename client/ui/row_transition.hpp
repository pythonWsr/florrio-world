#pragma once

namespace florr::client::ui {

enum class RowTransitionTiming {
  title_status,
  title_prompt,
};

struct RowTransition {
  float layout{};
  float visual{};
  bool initialized{};

  void update(
      bool visible, double delta_ms,
      RowTransitionTiming timing = RowTransitionTiming::title_status) noexcept;
};

}  // namespace florr::client::ui
