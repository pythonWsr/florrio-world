#include "ui/biome_choice_grid.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

float capped_width(float width, float cap) noexcept {
  return cap > width ? width : cap;
}

float alignment_offset(float available, float size,
                       BiomeChoiceAlignment alignment) noexcept {
  switch (alignment) {
    case BiomeChoiceAlignment::center:
      return available * 0.5f - size * 0.5f;
    case BiomeChoiceAlignment::end:
      return available - size;
    default:
      return 0.0f;
  }
}

bool visible_cell(input::Point origin, BiomeChoiceExtent extent,
                  const std::optional<BiomeChoiceClip>& clip) noexcept {
  return !clip ||
         !(clip->left > origin.x + extent.width ||
           clip->left + clip->width < origin.x ||
           clip->top > origin.y + extent.height ||
           clip->top + clip->height < origin.y);
}

BiomeChoiceExtent padded_extent(BiomeChoiceExtent extent, float cap) noexcept {
  return {capped_width(extent.width, cap) + 10.0f,
          extent.height + 10.0f};
}

BiomeChoiceExtent group_extent(BiomeChoiceExtent extent) noexcept {
  return {extent.width > 0.0f ? extent.width : 0.0f,
          extent.height + 0.0f + 20.0f};
}

}  // namespace

bool BiomeChoiceOptions::append(std::uint32_t option) noexcept {
  if (count_ == values_.size()) return false;
  values_[count_++] = option;
  return true;
}

std::span<const std::uint32_t> BiomeChoiceOptions::values() const noexcept {
  return {values_.data(), count_};
}

BiomeChoiceOptions BiomeChoiceOptions::title_choices() noexcept {
  BiomeChoiceOptions result;
  for (std::uint32_t option = 0; option < 5; ++option)
    result.append(option);
  return result;
}

bool BiomeChoiceGate::operator()(std::uint32_t option) const noexcept {
  return allows && allows(context, option);
}

BiomeChoiceSizeRange measure_biome_choice_cell(
    BiomeChoiceConstraints constraints, float shared_button_width,
    bool allowed) noexcept {
  if (!allowed) return {};
  const bool constrained_width = shared_button_width < 0.0f;
  const float minimum_width =
      (constrained_width ? nonnegative(constraints.minimum.width + -10.0f)
                         : shared_button_width) +
      10.0f;
  const float maximum_width =
      (constrained_width ? nonnegative(constraints.maximum.width + -10.0f)
                         : shared_button_width) +
      10.0f;
  return {{minimum_width, 34.0f},
          {minimum_width, 34.0f},
          {maximum_width, 34.0f}};
}

const BiomeChoiceGridMetrics& BiomeChoiceGridCache::measure(
    const BiomeChoiceOptions& options, BiomeChoiceConstraints constraints,
    float shared_button_width, BiomeChoiceGate gate) noexcept {
  if (valid_) return metrics_;
  metrics_ = {};
  const auto choices = options.values();
  metrics_.cell_count = choices.size();
  auto remaining = constraints;
  std::size_t first = 0;
  while (first < choices.size()) {
    float row_width = 0.0f;
    float row_height = 0.0f;
    std::size_t end = first;
    while (end < choices.size()) {
      auto& cell = metrics_.cells[end];
      cell.constraints = remaining;
      cell.size = measure_biome_choice_cell(
          remaining, shared_button_width, gate(choices[end]));
      const float child_width = cell.size.minimum.width;
      const float candidate =
          row_width + (end == first ? child_width : child_width + 0.0f);
      if (end != first && candidate > constraints.minimum.width) break;
      const float child_height = cell.size.minimum.height;
      row_height = row_height < child_height ? child_height : row_height;
      row_width = candidate;
      ++end;
    }
    metrics_.rows[metrics_.row_count++] = {
        first, end, {row_width, row_height}};
    auto& total = metrics_.size.minimum;
    total.height = row_height + total.height;
    total.width = row_width > total.width ? row_width : total.width;
    if (end != choices.size()) {
      remaining.minimum.height =
          nonnegative(remaining.minimum.height - row_height);
      remaining.maximum.height =
          nonnegative(remaining.maximum.height - row_height);
    }
    first = end;
  }
  metrics_.size.preferred = metrics_.size.minimum;
  metrics_.size.maximum = metrics_.size.minimum;
  valid_ = true;
  return metrics_;
}

void BiomeChoiceGridCache::invalidate() noexcept { valid_ = false; }
bool BiomeChoiceGridCache::valid() const noexcept { return valid_; }
const BiomeChoiceGridMetrics& BiomeChoiceGridCache::metrics() const noexcept {
  return metrics_;
}

const BiomeChoiceGroupMetrics& BiomeChoiceGroupCache::measure(
    BiomeChoiceGridCache& grid, const BiomeChoiceOptions& options,
    BiomeChoiceConstraints constraints, float shared_button_width,
    BiomeChoiceGate gate) noexcept {
  if (valid_) return metrics_;
  const float cap = (shared_button_width + 10.0f) * 3.0f;
  metrics_.grid_constraints = {
      {capped_width(nonnegative(constraints.minimum.width + -10.0f), cap),
       nonnegative(constraints.minimum.height + -10.0f)},
      {capped_width(nonnegative(constraints.maximum.width + -10.0f), cap),
       nonnegative(constraints.maximum.height + -10.0f)}};
  const auto& measured =
      grid.measure(options, metrics_.grid_constraints, shared_button_width, gate);
  auto& padded = metrics_.padded_grid;
  padded.constraints = constraints;
  padded.size = {padded_extent(measured.size.minimum, cap),
                 padded_extent(measured.size.preferred, cap),
                 padded_extent(measured.size.maximum, cap)};
  auto& spacer = metrics_.spacer;
  spacer.constraints = constraints;
  spacer.constraints.minimum.height =
      nonnegative(constraints.minimum.height - padded.size.minimum.height);
  spacer.constraints.maximum.height =
      nonnegative(constraints.maximum.height - padded.size.maximum.height);
  spacer.size = {{0.0f, 20.0f}, {0.0f, 20.0f}, {0.0f, 20.0f}};
  metrics_.size = {group_extent(padded.size.minimum),
                   group_extent(padded.size.preferred),
                   group_extent(padded.size.maximum)};
  valid_ = true;
  return metrics_;
}

void BiomeChoiceGroupCache::invalidate() noexcept { valid_ = false; }
bool BiomeChoiceGroupCache::valid() const noexcept { return valid_; }
const BiomeChoiceGroupMetrics& BiomeChoiceGroupCache::metrics() const noexcept {
  return metrics_;
}

BiomeChoiceGridPlacement arrange_biome_choice_grid(
    const BiomeChoiceGridMetrics& metrics,
    const BiomeChoiceGridPlacementInput& input) noexcept {
  BiomeChoiceGridPlacement result;
  result.cell_count = metrics.cell_count;
  float y = 0.0f;
  for (std::size_t row_index = 0; row_index < metrics.row_count; ++row_index) {
    const auto& row = metrics.rows[row_index];
    const float row_x = alignment_offset(metrics.size.minimum.width,
                                         row.extent.width, input.horizontal);
    float x = 0.0f;
    for (std::size_t index = row.first; index < row.end; ++index) {
      const auto& cell = metrics.cells[index];
      const auto extent = cell.size.minimum;
      const float vertical =
          input.vertical == BiomeChoiceAlignment::center
              ? (row.extent.height - extent.height) * 0.5f
              : input.vertical == BiomeChoiceAlignment::end
                    ? row.extent.height - extent.height
                    : 0.0f;
      const float local_x = row_x + x;
      const float local_y = y + vertical;
      const input::Point cull_origin{local_x + input.origin.x,
                                     y + input.origin.y};
      const BiomeChoiceExtent cull_extent{
          extent.width < cell.constraints.minimum.width
              ? extent.width
              : cell.constraints.minimum.width,
          extent.height < cell.constraints.minimum.height
              ? extent.height
              : cell.constraints.minimum.height};
      result.cells[index] = {
          {local_x + input.origin.x, local_y + input.origin.y},
          extent,
          cull_origin,
          cull_extent,
          visible_cell(cull_origin, cull_extent, input.clip)};
      x = x + extent.width + 0.0f;
    }
    y = y + row.extent.height;
  }
  return result;
}

BiomeChoiceButtonPlacement arrange_biome_choice_button(
    const BiomeChoiceGridCell& cell, input::Point cell_origin,
    float shared_button_width) noexcept {
  return {{cell_origin.x + 5.0f, cell_origin.y + 5.0f},
          {shared_button_width < 0.0f
               ? nonnegative(cell.constraints.minimum.width + -10.0f)
               : shared_button_width,
           24.0f}};
}

}  // namespace florr::client::ui
