#include "core/descriptor_helpers.hpp"

#include <cassert>
#include <cstdint>

namespace {

using namespace florr::client::core;

void scales_and_classifiers_are_typed() {
  const DescriptorFields primary{7, false};
  const DescriptorFields alternate{7, true};
  assert(descriptor_scale_value(primary) == 128.0);
  assert(descriptor_scale_value(alternate) == 5.4);
  assert(descriptor_scale_value(alternate, 1.2) == 6.48f);
  assert(descriptor_kind_is_below_seven({6, false}));
  assert(!descriptor_kind_is_below_seven({7, false}));
  assert(descriptor_state({0, false}) == 1);
  assert(descriptor_state({3, false}) == 3);
  assert(descriptor_state({5, false}) == 5);
  assert(descriptor_category({5, false}) == 5);
  assert(descriptor_category({9, false}) == 2);
}

void packed_header_classifiers_are_typed() {
  assert(descriptor_rarity_bucket({0x0002}) == 1);
  assert(descriptor_rarity_bucket({0x0200}) == 3);
  assert(descriptor_rarity_bucket({0x0100}) == 3);
  assert(descriptor_color_scale({19}) == 85.0f);
  assert(descriptor_color_scale({20}) == 85.0f);
  assert(descriptor_color_scale({21}) == 60.0f);
}

void marker_values_are_owned_and_explicit() {
  const auto eight = descriptor_marker();
  const auto ten = marker_10();
  const auto fourteen = marker_14();
  const auto fifty = marker_50();
  const auto absent = marker_10_if_present(false);
  const auto present = marker_10_if_present(true);
  assert(eight.value == 8.5f && eight.present);
  assert(ten.value == 10.0f && ten.present);
  assert(fourteen.value == 14.0f && fourteen.present);
  assert(fifty.value == 50.0f && fifty.present);
  assert(absent.value == 0.0f && !absent.present);
  assert(present.value == 10.0f && present.present);
}

}  // namespace

int main() {
  scales_and_classifiers_are_typed();
  packed_header_classifiers_are_typed();
  marker_values_are_owned_and_explicit();
}
