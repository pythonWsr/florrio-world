#include "ui/home_ready_layout.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace {

using namespace florr::client::ui;

void constraints(CheckboxConstraints actual, CheckboxExtent minimum,
                 CheckboxExtent maximum) {
  assert(actual.minimum == minimum);
  assert(actual.maximum == maximum);
}

void primary() {
  const auto measured = measure_home_ready_primary({
      .constraints = {{20.0f, 10.0f}, {640.0f, 720.0f}},
      .nickname = {100.0f, 99.0f, 0.12f},
      .toggle = {150.0f, 50.0f},
  });
  assert((measured.nickname == CheckboxExtent{114.0f, 44.8f}));
  assert((measured.toggle == CheckboxExtent{150.0f, 50.0f}));
  assert((measured.size.minimum == CheckboxExtent{329.0f, 50.0f}));
  assert(measured.size.minimum == measured.size.preferred);
  assert(measured.size.minimum == measured.size.maximum);
  constraints(measured.spacer_constraints, {20.0f, 10.0f}, {640.0f, 720.0f});
  constraints(measured.nickname_constraints, {0.0f, 10.0f}, {590.0f, 720.0f});
  constraints(measured.gap_constraints, {0.0f, 10.0f}, {476.0f, 720.0f});
  constraints(measured.toggle_constraints, {0.0f, 10.0f}, {461.0f, 720.0f});

  const auto tall_text = measure_home_ready_primary({
      .nickname = {100.0f, -500.0f, 0.0f},
      .toggle = {50.0f, 10.0f},
  });
  assert(tall_text.size.minimum.height == 44.8f);
  assert(tall_text.nickname.height == measured.nickname.height);
}

struct Children {
  std::array<CheckboxSizeRange, 3> sizes{{
      {{400.0f, 90.0f}, {410.0f, 92.0f}, {420.0f, 94.0f}},
      {{250.0f, 20.0f}, {260.0f, 22.0f}, {270.0f, 24.0f}},
      {{500.0f, 42.0f}, {520.0f, 44.0f}, {540.0f, 46.0f}},
  }};
  std::array<CheckboxConstraints, 3> observed{};
  unsigned calls{};
  unsigned presence{7};

  HomeReadyChildMeasure next() {
    return {this, [](void* context, CheckboxConstraints value) noexcept
        -> std::optional<CheckboxSizeRange> {
      auto& children = *static_cast<Children*>(context);
      const auto index = children.calls++;
      assert(index < children.sizes.size());
      children.observed[index] = value;
      return children.presence & (1u << index)
          ? std::optional(children.sizes[index]) : std::nullopt;
    }};
  }
};

HomeReadyLayoutMetrics layout(Children& children) {
  return measure_home_ready_layout({
      .constraints = {{20.0f, 10.0f}, {640.0f, 720.0f}},
      .nickname = {100.0f, 16.0f, 0.12f},
      .toggle = {150.0f, 50.0f},
      .biome = children.next(),
      .locked = children.next(),
      .guest = children.next(),
  });
}

void composite() {
  Children children;
  const auto measured = layout(children);
  assert(children.calls == 3);
  assert(measured.biome.present && measured.locked.present &&
         measured.guest.present);
  constraints(measured.top_spacer_constraints, {20.0f, 10.0f}, {640.0f, 720.0f});
  constraints(measured.primary_constraints, {20.0f, 0.0f}, {640.0f, 670.0f});
  constraints(measured.gap_constraints, {20.0f, 0.0f}, {640.0f, 620.0f});
  constraints(children.observed[0], {20.0f, 0.0f}, {640.0f, 590.0f});
  constraints(children.observed[1], {20.0f, 0.0f}, {640.0f, 496.0f});
  constraints(children.observed[2], {20.0f, 0.0f}, {640.0f, 472.0f});
  assert((measured.size.minimum == CheckboxExtent{500.0f, 282.0f}));
  assert((measured.size.preferred == CheckboxExtent{520.0f, 288.0f}));
  assert((measured.size.maximum == CheckboxExtent{540.0f, 294.0f}));

  const auto placed = arrange_home_ready_layout(measured, {10.0f, 20.0f});
  assert(placed.primary.origin.x == 95.5f);
  assert(placed.primary.origin.y == 70.0f);
  assert(placed.nickname.origin.x == 145.5f);
  assert(placed.nickname.origin.y ==
         70.0f + 50.0f * 0.5f - 44.8f * 0.5f);
  assert(placed.toggle.origin.x == 274.5f);
  assert(placed.toggle.origin.y == 70.0f);
  assert(placed.biome.origin.x == 60.0f && placed.biome.origin.y == 150.0f);
  assert(placed.locked.origin.x == 135.0f && placed.locked.origin.y == 240.0f);
  assert(placed.guest.origin.x == 10.0f && placed.guest.origin.y == 260.0f);
}

void hidden_children() {
  for (unsigned presence = 0; presence < 8; ++presence) {
    Children children;
    children.presence = presence;
    const auto measured = layout(children);
    assert(children.calls == 3);
    assert(measured.biome.present == static_cast<bool>(presence & 1));
    assert(measured.locked.present == static_cast<bool>(presence & 2));
    assert(measured.guest.present == static_cast<bool>(presence & 4));
    if (!(presence & 1)) assert(measured.biome.size.minimum == CheckboxExtent{});
    if (!(presence & 2)) assert(measured.locked.size.minimum == CheckboxExtent{});
    if (!(presence & 4)) assert(measured.guest.size.minimum == CheckboxExtent{});
    const float after_biome = 590.0f - (presence & 1 ? 94.0f : 0.0f);
    const float after_locked = after_biome - (presence & 2 ? 24.0f : 0.0f);
    assert(children.observed[1].maximum.height == after_biome);
    assert(children.observed[2].maximum.height == after_locked);
  }
  const auto absent = measure_home_ready_layout({
      .nickname = {100.0f, 32.0f, 0.12f},
      .toggle = {150.0f, 50.0f},
  });
  assert((absent.size.minimum == CheckboxExtent{329.0f, 130.0f}));
  assert(!absent.biome.present && !absent.locked.present && !absent.guest.present);
}

void notices() {
  const CheckboxTextMetrics text{100.0f, 16.0f, 0.12f};
  const auto locked = measure_home_ready_locked_text(text);
  assert((locked.minimum == CheckboxExtent{106.0f, 22.4f}));
  assert(locked.minimum == locked.preferred && locked.minimum == locked.maximum);
  const auto guest = measure_home_ready_guest_text(text);
  assert(guest.minimum.width == 106.0f);
  assert(guest.minimum.height == 20.0f + 22.4f);
  assert(guest.minimum == guest.preferred && guest.minimum == guest.maximum);
  assert(measure_home_ready_locked_text({-10.0f, 0.0f, 0.0f}).minimum.width ==
         0.0f);
  assert(measure_home_ready_guest_text({-10.0f, 0.0f, 0.0f}).minimum.height ==
         20.0f);
}

void boundaries() {
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto infinity = std::numeric_limits<float>::infinity();
  const auto measured = measure_home_ready_primary({
      .constraints = {{nan, -0.0f}, {infinity, -1.0f}},
      .nickname = {10.0f, nan, infinity},
      .toggle = {20.0f, nan},
  });
  assert(std::isnan(measured.nickname_constraints.minimum.width));
  assert(measured.nickname_constraints.maximum.width == infinity);
  assert(measured.size.minimum.height == 44.8f);
  assert(measured.nickname.width == 10.0f);
  assert(std::bit_cast<std::uint32_t>(
             measured.nickname_constraints.minimum.height) == 0x80000000u);

  Children children;
  for (auto& size : children.sizes) size = {{nan, nan}, {nan, nan}, {nan, nan}};
  const auto composite_nan = layout(children);
  assert(composite_nan.size.minimum.width == 329.0f);
  assert(std::isnan(composite_nan.size.minimum.height));
  assert(std::isnan(children.observed[1].maximum.height));
  assert(measure_home_ready_locked_text({nan, 16.0f, 0.0f}).minimum.width ==
         0.0f);
}

}  // namespace

int main() {
  primary();
  composite();
  hidden_children();
  notices();
  boundaries();
}
