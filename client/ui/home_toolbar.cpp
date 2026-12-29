#include "ui/home_toolbar.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {
namespace {

using Descriptor = HomeToolbarDescriptor;

constexpr std::array<Descriptor, 12> kDescriptors{{
    {0, 5, ToolbarGroup::group_one, ToolbarCategory::unrestricted,
     "UI/Craft/Title", {}, true, 6, true},
    {1, 7, ToolbarGroup::group_one, ToolbarCategory::unrestricted,
     "UI/Talent/Title", {}, false, 27, true},
    {2, 4, ToolbarGroup::group_one, ToolbarCategory::unrestricted,
     "UI/Inventory/Title", {}, false, 29, true},
    {3, 1, ToolbarGroup::group_zero, ToolbarCategory::unrestricted,
     "UI/Settings/Title"},
    {4, 2, ToolbarGroup::group_zero, ToolbarCategory::account,
     "UI/Login/Title"},
    {5, 10, ToolbarGroup::group_zero, ToolbarCategory::profile,
     "UI/Achievements/Title"},
    {6, 9, ToolbarGroup::group_zero, ToolbarCategory::profile,
     "UI/Guild/Title"},
    {7, 6, ToolbarGroup::group_zero, ToolbarCategory::profile,
     "UI/MobGallery/Title"},
    {8, 8, ToolbarGroup::group_zero, ToolbarCategory::profile,
     "UI/Shop/Title"},
    {9, 3, ToolbarGroup::group_zero, ToolbarCategory::account,
     "UI/Changelog/Title"},
    {10, home_page, ToolbarGroup::group_zero, ToolbarCategory::account,
     "UI/Social/Discord", "https://discord.com/invite/TRMtDSE"},
    {11, home_page, ToolbarGroup::group_zero, ToolbarCategory::account,
     "UI/Social/QQ", "https://qm.qq.com/q/5dMiUwLocg"},
}};

constexpr double kFadeRate = 0x1.b6b7d3a7ff01ep-7;

bool callback_passes(ToolbarPredicate callback, void* context) noexcept {
  return !callback || callback(context);
}

std::optional<std::size_t> shortcut_slot(
    std::span<const Descriptor> descriptors,
    std::uint32_t native_code) noexcept {
  for (std::size_t slot = 0; slot < descriptors.size(); ++slot) {
    const auto& descriptor = descriptors[slot];
    if (descriptor.shortcut_enabled && descriptor.shortcut == native_code) {
      return slot;
    }
  }
  return std::nullopt;
}

}  // namespace

bool update_home_toolbar_alpha(ToolbarAnimationState& state,
                               const ToolbarFadeInput& input) noexcept {
  if (!input.outer_gate) return false;
  const bool target =
      input.live_gate && input.category_gate &&
      (!input.item_gate || *input.item_gate);
  const double current = static_cast<double>(state.alpha);
  const double raw = std::expm1(input.delta_ms * -kFadeRate);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = current + (static_cast<double>(target) - current) * weight;
  if (weight > 0.0 && next == current) {
    next = std::nextafter(current, static_cast<double>(target));
  }
  state.alpha = static_cast<float>(next);
  return true;
}

std::span<const HomeToolbarDescriptor> home_toolbar_descriptors() noexcept {
  return kDescriptors;
}

std::optional<std::size_t> home_toolbar_slot_for_shortcut(
    std::uint32_t native_code) noexcept {
  return shortcut_slot(kDescriptors, native_code);
}

HomeToolbarModel::HomeToolbarModel() noexcept { reset(); }

void HomeToolbarModel::reset() noexcept {
  descriptors_ = kDescriptors;
  animations_.fill({});
}

std::span<HomeToolbarDescriptor> HomeToolbarModel::descriptors() noexcept {
  return descriptors_;
}

std::span<const HomeToolbarDescriptor>
HomeToolbarModel::descriptors() const noexcept {
  return descriptors_;
}

std::span<const ToolbarAnimationState>
HomeToolbarModel::animations() const noexcept {
  return animations_;
}

float HomeToolbarModel::alpha(std::size_t slot) const noexcept {
  if (slot >= animations_.size()) return 0.0f;
  return animations_[slot].alpha;
}

bool HomeToolbarModel::update_alpha(std::size_t slot,
                                    const ToolbarFadeInput& input) noexcept {
  if (slot >= animations_.size() || !descriptors_[slot].enabled) return false;
  return update_home_toolbar_alpha(animations_[slot], input);
}

bool HomeToolbarModel::activate(std::size_t slot, PageSelection& selection,
                                input::InputGeneration current_generation,
                                const ToolbarActivation& activation) noexcept {
  if (slot >= descriptors_.size()) return false;
  const auto& descriptor = descriptors_[slot];
  const bool pointer_activation =
      activation.generation == current_generation && activation.primary_released;
  const bool shortcut_activation =
      descriptor.shortcut_enabled && activation.shortcut_pressed;
  if (!pointer_activation && !shortcut_activation) {
    return false;
  }
  if (descriptor.group == ToolbarGroup::group_one &&
      !callback_passes(descriptor.visibility, descriptor.context)) {
    return false;
  }
  if (!callback_passes(descriptor.eligibility, descriptor.context)) return false;
  activate_toolbar_page(selection, descriptor.page);
  if (descriptor.activate) descriptor.activate(descriptor.context);
  return true;
}

bool HomeToolbarModel::activate_shortcut(std::uint32_t native_code,
                                         PageSelection& selection) noexcept {
  if (native_code == 41) {
    toggle_settings_page(selection);
    return true;
  }
  const auto slot = shortcut_slot(descriptors_, native_code);
  if (!slot) return false;
  return activate(*slot, selection, {}, {{}, false, true});
}

}  // namespace florr::client::ui
