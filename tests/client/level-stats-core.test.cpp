#include "core/level_stats.hpp"

#include <cassert>
#include <cmath>

namespace {

using florr::client::core::level_base_health;
using florr::client::core::level_body_damage;
using florr::client::core::level_growth;
using florr::client::core::level_health_with_talent;

void expect_near(double actual, double expected, double tolerance) {
  assert(std::isfinite(actual));
  assert(std::abs(actual - expected) <= tolerance);
}

void growth_caps_and_treats_zero_as_level_one() {
  assert(level_growth(0) == 1.0);
  assert(level_growth(1) == 1.0);
  expect_near(level_growth(2), 1.0781508707763119, 1.0e-15);
  expect_near(level_growth(55), 58.16946261689424, 1.0e-13);
  assert(level_growth(200) == level_growth(55));
}

void training_growth_uses_the_separate_base() {
  const auto expected = std::pow(std::pow(3.6, 0x1.c0e070381c0ep-7), 1.0);
  expect_near(level_growth(2, true), expected, 1.0e-15);
  assert(level_growth(2, true) < level_growth(2));
}

void base_stats_follow_recovered_formulas() {
  assert(level_base_health(0) == 200);
  assert(level_base_health(1) == 200);
  assert(level_base_health(2) == 216);
  assert(level_base_health(55) == 11634);
  assert(level_base_health(200) == 11634);
  expect_near(level_body_damage(2), 26.953771769407798, 1.0e-14);
  expect_near(level_body_damage(55), 1454.236565422356, 1.0e-12);
  assert(level_base_health(2, true) <
         level_base_health(2));
}

void talent_health_rounds_the_percent_multiplier() {
  assert(level_health_with_talent(1, 0) == 200);
  assert(level_health_with_talent(1, 1) == 260);
  assert(level_health_with_talent(1, 2) == 338);
  assert(level_health_with_talent(2, 0) == level_base_health(2));
  assert(level_health_with_talent(2, 1) == 280);
  assert(level_health_with_talent(55, 0) == level_base_health(55));
}

}  // namespace

int main() {
  growth_caps_and_treats_zero_as_level_one();
  training_growth_uses_the_separate_base();
  base_stats_follow_recovered_formulas();
  talent_health_rounds_the_percent_multiplier();
}
