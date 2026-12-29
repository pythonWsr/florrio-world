#pragma once

#include "ui/checkbox.hpp"

#include <optional>

namespace florr::client::ui {

struct HomeReadyPrimaryInput {
  CheckboxConstraints constraints{};
  // The native nickname label always uses font size 32.
  CheckboxTextMetrics nickname{};
  CheckboxExtent toggle{};
};

struct HomeReadyPrimaryMetrics {
  CheckboxSizeRange size{};
  CheckboxExtent nickname{};
  CheckboxExtent toggle{};
  CheckboxConstraints spacer_constraints{};
  CheckboxConstraints nickname_constraints{};
  CheckboxConstraints gap_constraints{};
  CheckboxConstraints toggle_constraints{};
};

HomeReadyPrimaryMetrics measure_home_ready_primary(
    const HomeReadyPrimaryInput& input) noexcept;

struct HomeReadyChildMeasure {
  void* context{};
  std::optional<CheckboxSizeRange> (*measure)(
      void*, CheckboxConstraints) noexcept{};
};

struct HomeReadyLayoutInput {
  CheckboxConstraints constraints{};
  CheckboxTextMetrics nickname{};
  CheckboxExtent toggle{};
  HomeReadyChildMeasure biome{};
  HomeReadyChildMeasure locked{};
  HomeReadyChildMeasure guest{};
};

struct HomeReadyMeasuredChild {
  CheckboxConstraints constraints{};
  CheckboxSizeRange size{};
  bool present{};
};

struct HomeReadyLayoutMetrics {
  CheckboxSizeRange size{};
  CheckboxConstraints top_spacer_constraints{};
  CheckboxConstraints primary_constraints{};
  HomeReadyPrimaryMetrics primary{};
  CheckboxConstraints gap_constraints{};
  HomeReadyMeasuredChild biome{};
  HomeReadyMeasuredChild locked{};
  HomeReadyMeasuredChild guest{};
};

// Child callbacks run in order with the remaining min/max height constraints.
// Their optional results own visibility. The Guest result includes its 20px
// leading spacer; Ready's 50px and 30px spacers are owned here.
HomeReadyLayoutMetrics measure_home_ready_layout(
    const HomeReadyLayoutInput& input) noexcept;

CheckboxSizeRange measure_home_ready_locked_text(
    CheckboxTextMetrics text) noexcept;
CheckboxSizeRange measure_home_ready_guest_text(
    CheckboxTextMetrics text) noexcept;

struct HomeReadyPlacedChild {
  input::Point origin{};
  CheckboxExtent extent{};
};

struct HomeReadyLayoutPlacement {
  HomeReadyPlacedChild primary{};
  HomeReadyPlacedChild nickname{};
  HomeReadyPlacedChild toggle{};
  HomeReadyPlacedChild biome{};
  HomeReadyPlacedChild locked{};
  HomeReadyPlacedChild guest{};
};

// The original composite uses centered rows and a vertically centered primary
// row. Parent transforms, clip decisions and interaction ownership stay outside.
HomeReadyLayoutPlacement arrange_home_ready_layout(
    const HomeReadyLayoutMetrics& metrics,
    input::Point origin = {}) noexcept;

}  // namespace florr::client::ui
