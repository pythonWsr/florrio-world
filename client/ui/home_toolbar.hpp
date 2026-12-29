#pragma once

#include "input/registry.hpp"
#include "ui/navigation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace florr::client::ui {

enum class ToolbarGroup : std::uint8_t {
  group_zero = 0,
  group_one = 1,
};

enum class ToolbarCategory : std::uint8_t {
  unrestricted = 0,
  profile = 1,
  account = 2,
};

using ToolbarPredicate = bool (*)(void* context) noexcept;
using ToolbarAction = void (*)(void* context) noexcept;
using ToolbarTitleProvider =
    std::string_view (*)(void* context) noexcept;
using ToolbarColorProvider =
    std::array<std::uint8_t, 3> (*)(void* context) noexcept;
using ToolbarIconRenderer =
    void (*)(void* context, std::uint32_t canvas, float alpha,
             float attention_phase) noexcept;
using ToolbarCountProvider =
    std::optional<std::uint32_t> (*)(void* context) noexcept;

struct HomeToolbarDescriptor {
  std::uint8_t slot{};
  PageId page{};
  ToolbarGroup group{ToolbarGroup::group_zero};
  ToolbarCategory category{ToolbarCategory::unrestricted};
  std::string_view title_key{};
  std::string_view action_url{};
  bool dynamic_title{};
  std::uint32_t shortcut{};
  bool shortcut_enabled{};
  void* context{};
  ToolbarTitleProvider title{};
  ToolbarColorProvider color{};
  ToolbarIconRenderer icon{};
  ToolbarPredicate visibility{};
  ToolbarPredicate eligibility{};
  ToolbarPredicate attention{};
  ToolbarPredicate pulse{};
  ToolbarAction activate{};
  ToolbarCountProvider count{};
  bool enabled{true};
};

struct ToolbarAnimationState {
  float alpha{};
  float attention_phase{};
};

struct ToolbarFadeInput {
  bool outer_gate{};
  bool live_gate{};
  bool category_gate{};
  std::optional<bool> item_gate{};
  double delta_ms{};
};

struct ToolbarActivation {
  input::InputGeneration generation{};
  bool primary_released{};
  // The caller resolves root focus/current-page gates before passing a key.
  bool shortcut_pressed{};
};

// The per-item +160 transition in f3969. The caller supplies the already
// resolved gates; no candidate code depends on the original object layout.
bool update_home_toolbar_alpha(ToolbarAnimationState& state,
                               const ToolbarFadeInput& input) noexcept;

// Metadata is static and data-driven; callbacks are intentionally nullable so
// a host can attach its localized title/icon/action providers later.
std::span<const HomeToolbarDescriptor> home_toolbar_descriptors() noexcept;

std::optional<std::size_t> home_toolbar_slot_for_shortcut(
    std::uint32_t native_code) noexcept;

class HomeToolbarModel {
 public:
  HomeToolbarModel() noexcept;

  void reset() noexcept;
  std::span<HomeToolbarDescriptor> descriptors() noexcept;
  std::span<const HomeToolbarDescriptor> descriptors() const noexcept;
  std::span<const ToolbarAnimationState> animations() const noexcept;
  float alpha(std::size_t slot) const noexcept;

  bool update_alpha(std::size_t slot, const ToolbarFadeInput& input) noexcept;
  bool activate(std::size_t slot, PageSelection& selection,
                input::InputGeneration current_generation,
                const ToolbarActivation& activation) noexcept;
  bool activate_shortcut(std::uint32_t native_code,
                         PageSelection& selection) noexcept;

 private:
  std::array<HomeToolbarDescriptor, 12> descriptors_{};
  std::array<ToolbarAnimationState, 12> animations_{};
};

}  // namespace florr::client::ui
