#pragma once

#include "input/rectangle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace florr::client::ui {

inline constexpr std::size_t biome_choice_grid_capacity = 16;

struct BiomeChoiceExtent {
  float width{};
  float height{};

  bool operator==(const BiomeChoiceExtent&) const = default;
};

struct BiomeChoiceConstraints {
  BiomeChoiceExtent minimum{};
  BiomeChoiceExtent maximum{};
};

struct BiomeChoiceSizeRange {
  BiomeChoiceExtent minimum{};
  BiomeChoiceExtent preferred{};
  BiomeChoiceExtent maximum{};
};

class BiomeChoiceOptions {
 public:
  bool append(std::uint32_t option) noexcept;
  std::span<const std::uint32_t> values() const noexcept;

  static BiomeChoiceOptions title_choices() noexcept;

 private:
  std::array<std::uint32_t, biome_choice_grid_capacity> values_{};
  std::size_t count_{};
};

struct BiomeChoiceGate {
  void* context{};
  bool (*allows)(void* context, std::uint32_t option) noexcept{};

  bool operator()(std::uint32_t option) const noexcept;
};

struct BiomeChoiceGridCell {
  BiomeChoiceConstraints constraints{};
  BiomeChoiceSizeRange size{};
};

struct BiomeChoiceGridRow {
  std::size_t first{};
  std::size_t end{};
  BiomeChoiceExtent extent{};
};

struct BiomeChoiceGridMetrics {
  BiomeChoiceSizeRange size{};
  std::array<BiomeChoiceGridCell, biome_choice_grid_capacity> cells{};
  std::size_t cell_count{};
  std::array<BiomeChoiceGridRow, biome_choice_grid_capacity> rows{};
  std::size_t row_count{};
};

BiomeChoiceSizeRange measure_biome_choice_cell(
    BiomeChoiceConstraints constraints, float shared_button_width,
    bool allowed) noexcept;

class BiomeChoiceGridCache {
 public:
  // This is an explicit-invalidated cache, not a constraint-keyed cache.
  const BiomeChoiceGridMetrics& measure(
      const BiomeChoiceOptions& options, BiomeChoiceConstraints constraints,
      float shared_button_width, BiomeChoiceGate gate) noexcept;
  void invalidate() noexcept;
  bool valid() const noexcept;
  const BiomeChoiceGridMetrics& metrics() const noexcept;

 private:
  BiomeChoiceGridMetrics metrics_{};
  bool valid_{};
};

struct BiomeChoiceGroupMetrics {
  BiomeChoiceSizeRange size{};
  BiomeChoiceConstraints grid_constraints{};
  BiomeChoiceGridCell padded_grid{};
  BiomeChoiceGridCell spacer{};
};

class BiomeChoiceGroupCache {
 public:
  const BiomeChoiceGroupMetrics& measure(
      BiomeChoiceGridCache& grid, const BiomeChoiceOptions& options,
      BiomeChoiceConstraints constraints, float shared_button_width,
      BiomeChoiceGate gate) noexcept;
  // The Ready owner invalidates both dependent caches.
  void invalidate() noexcept;
  bool valid() const noexcept;
  const BiomeChoiceGroupMetrics& metrics() const noexcept;

 private:
  BiomeChoiceGroupMetrics metrics_{};
  bool valid_{};
};

enum class BiomeChoiceAlignment : std::uint8_t {
  start,
  center,
  end,
};

struct BiomeChoiceClip {
  float left{};
  float top{};
  float width{};
  float height{};
};

struct BiomeChoiceGridPlacementInput {
  input::Point origin{};
  BiomeChoiceAlignment horizontal{BiomeChoiceAlignment::center};
  BiomeChoiceAlignment vertical{BiomeChoiceAlignment::center};
  std::optional<BiomeChoiceClip> clip{};
};

struct BiomeChoicePlacedCell {
  input::Point origin{};
  BiomeChoiceExtent extent{};
  input::Point cull_origin{};
  BiomeChoiceExtent cull_extent{};
  bool visible{};
};

struct BiomeChoiceGridPlacement {
  std::array<BiomeChoicePlacedCell, biome_choice_grid_capacity> cells{};
  std::size_t cell_count{};
};

// Culling and placement only. Drawing retains the original button renderer.
BiomeChoiceGridPlacement arrange_biome_choice_grid(
    const BiomeChoiceGridMetrics& metrics,
    const BiomeChoiceGridPlacementInput& input) noexcept;

struct BiomeChoiceButtonPlacement {
  input::Point origin{};
  BiomeChoiceExtent extent{};
};

BiomeChoiceButtonPlacement arrange_biome_choice_button(
    const BiomeChoiceGridCell& cell, input::Point cell_origin,
    float shared_button_width) noexcept;

}  // namespace florr::client::ui
