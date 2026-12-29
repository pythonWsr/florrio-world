#include "store/guests.hpp"

#include "core/id.hpp"
#include "core/level_stats.hpp"
#include "core/npc_rules.hpp"
#include "store/account_queries.hpp"
#include "store/sqlite.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace florr::store {
namespace {
bool valid_admin_inventory(const std::vector<InventoryEntry>& inventory) {
  std::set<std::pair<std::uint32_t, int>> seen;
  for (const auto& item : inventory) {
    if (item.type < 1 || item.type > limits::maximum_petal_type || item.rarity < 0 ||
        item.rarity > limits::maximum_rarity || item.count < 0 ||
        item.count > std::numeric_limits<std::uint32_t>::max() ||
        !seen.emplace(item.type, item.rarity).second) {
      return false;
    }
  }
  return true;
}

}  // namespace
std::vector<AdminUser> Guests::admin_users() const {
  if (memory_) return {};
  std::lock_guard lock(mutex_);
  Statement query(
      db_,
      "SELECT g.token,COALESCE(p.name,''),g.created_at,COALESCE(w.map_id,''),"
      "COALESCE(c.id,''),COALESCE(c.name,''),COALESCE(c.tag,''),p.experience,p.version,g.is_admin,"
      "COALESCE(b.ban_until,0),COALESCE(b.version,0),p.stars "
      "FROM guests g JOIN profiles p ON p.account=g.token "
      "LEFT JOIN world_progress w ON w.account=g.token "
      "LEFT JOIN guild_members m ON m.account=g.token "
      "LEFT JOIN account_bans b ON b.account=g.token "
      "LEFT JOIN guilds c ON c.id=m.guild_id ORDER BY g.created_at DESC,g.token");
  std::vector<AdminUser> users;
  while (query.step() == SQLITE_ROW) {
    users.push_back({column_text(query.value, 0), column_text(query.value, 1),
                     column_text(query.value, 2), column_text(query.value, 3),
                     column_text(query.value, 4), column_text(query.value, 5),
                     column_text(query.value, 6), sqlite3_column_int64(query.value, 7),
                     static_cast<std::uint64_t>(sqlite3_column_int64(query.value, 8)),
                     sqlite3_column_int(query.value, 9) != 0,
                     sqlite3_column_int64(query.value, 10),
                     static_cast<std::uint64_t>(sqlite3_column_int64(query.value, 11)),
                     static_cast<std::uint32_t>(sqlite3_column_int64(query.value, 12))});
  }
  return users;
}

std::optional<std::int64_t> Guests::ban_until(const std::string& account, double now) const {
  if (memory_) return {};
  std::lock_guard lock(mutex_);
  Statement query(db_, "SELECT ban_until FROM account_bans WHERE account=?1 AND ban_until>?2", account, now);
  if (query.step() != SQLITE_ROW) return std::nullopt;
  return sqlite3_column_int64(query.value, 0);
}

AdminResult Guests::admin_ban_user(const std::string& actor, const std::string& account,
                                   std::uint64_t version,
                                   std::optional<std::int64_t> duration_seconds, double now) {
  if (memory_) return {false, "unavailable-in-rift"};
  if (!std::isfinite(now) || now < 0 || now >= 1e12 ||
      (duration_seconds && (*duration_seconds < 0 ||
                           *duration_seconds > std::numeric_limits<std::uint32_t>::max()))) {
    return {false, "invalid-ban-duration"};
  }
  std::lock_guard lock(mutex_);
  Transaction transaction(db_);
  if (!administrator(db_, actor)) return {false, "admin-required"};
  Statement profile(db_, "SELECT COALESCE(b.version,0) FROM profiles p "
                        "LEFT JOIN account_bans b ON b.account=p.account WHERE p.account=?1", account);
  if (profile.step() != SQLITE_ROW) return {false, "unknown-user"};
  if (version >= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
      static_cast<std::uint64_t>(sqlite3_column_int64(profile.value, 0)) != version) {
    return {false, "version-conflict"};
  }
  const auto until = !duration_seconds ? std::numeric_limits<std::int64_t>::max()
      : *duration_seconds == 0 ? 0 : static_cast<std::int64_t>(std::ceil(now)) + *duration_seconds;
  run(db_, "INSERT INTO account_bans(account,ban_until,version) VALUES(?1,?2,?3) "
           "ON CONFLICT(account) DO UPDATE SET ban_until=excluded.ban_until,version=excluded.version",
      account, until, static_cast<std::int64_t>(version + 1));
  transaction.commit();
  return {true, {}};
}

StarterGrant Guests::starter_grant() const {
  if (memory_) return {1, {{1, 0, 4}, {5, 0, 1}}};
  std::lock_guard lock(mutex_);
  StarterGrant result;
  Statement version(db_, "SELECT version FROM starter_grant_config WHERE id=1");
  version.step();
  result.version = static_cast<std::uint64_t>(sqlite3_column_int64(version.value, 0));
  Statement query(db_, "SELECT type,rarity,count FROM starter_grant ORDER BY type,rarity");
  while (query.step() == SQLITE_ROW) {
    result.inventory.push_back({static_cast<std::uint32_t>(sqlite3_column_int(query.value, 0)),
                                sqlite3_column_int(query.value, 1),
                                sqlite3_column_int64(query.value, 2)});
  }
  return result;
}

WorldSettings Guests::world_settings(bool include_lists) const {
  if (memory_) return {};
  std::lock_guard lock(mutex_);
  Statement query(db_, "SELECT version,allow_guests,squad_level_limit,initial_level,"
                       "forge_min_seconds,forge_max_seconds,area_per_mob,base_drop_multiplier "
                       "FROM world_settings WHERE id=1");
  if (query.step() != SQLITE_ROW) throw std::runtime_error("Missing world settings");
  WorldSettings result{static_cast<std::uint64_t>(sqlite3_column_int64(query.value, 0)),
                       sqlite3_column_int(query.value, 1) != 0,
                       static_cast<std::uint32_t>(sqlite3_column_int64(query.value, 2)),
                       static_cast<std::uint32_t>(sqlite3_column_int64(query.value, 3)),
                       {sqlite3_column_int64(query.value, 4), sqlite3_column_int64(query.value, 5)},
                       static_cast<std::uint32_t>(sqlite3_column_int64(query.value, 6)), {},
                       static_cast<std::uint32_t>(sqlite3_column_int64(query.value, 7))};
  if (include_lists) {
    Statement areas(db_, "SELECT map_id,area_per_mob FROM spawn_area_overrides");
    while (areas.step() == SQLITE_ROW) {
      result.area_per_mob_overrides.emplace(column_text(areas.value, 0),
          static_cast<std::uint32_t>(sqlite3_column_int64(areas.value, 1)));
    }
  }
  return result;
}

AdminResult Guests::admin_update_settings(
    const std::string& actor, std::uint64_t version, bool allow_guests,
    std::optional<std::int64_t> squad_level_limit, std::optional<std::int64_t> initial_level,
    std::optional<ForgeCooldown> forge_cooldown, std::optional<std::int64_t> area_per_mob,
    const std::optional<std::map<std::string, std::uint32_t>>& area_per_mob_overrides,
    std::optional<std::int64_t> base_drop_multiplier) {
  if (memory_) return {false, "unavailable-in-rift"};
  std::lock_guard lock(mutex_);
  Transaction transaction(db_);
  if (!administrator(db_, actor)) return {false, "admin-required"};
  if (base_drop_multiplier && (*base_drop_multiplier < 1 ||
                              *base_drop_multiplier > std::numeric_limits<std::uint32_t>::max()))
    return {false, "invalid-drop-multiplier"};
  if (squad_level_limit && (*squad_level_limit < 0 || *squad_level_limit >= 200))
    return {false, "invalid-squad-level-limit"};
  if (initial_level && (*initial_level < 0 || *initial_level > 200))
    return {false, "invalid-initial-level"};
  if (forge_cooldown &&
      (forge_cooldown->min_seconds < 0 || forge_cooldown->min_seconds > forge_cooldown->max_seconds ||
       forge_cooldown->max_seconds > std::numeric_limits<std::uint32_t>::max()))
    return {false, "invalid-forge-cooldown"};
  if ((area_per_mob && (*area_per_mob < 1 ||
                       *area_per_mob > std::numeric_limits<std::uint32_t>::max())) ||
      (area_per_mob_overrides &&
       (area_per_mob_overrides->size() > limits::maximum_area_overrides ||
        std::ranges::any_of(*area_per_mob_overrides, [](const auto& entry) {
          return entry.first.empty() || entry.first.size() > core::map_id_bytes || !entry.second;
        }))))
    return {false, "invalid-area-per-mob"};
  run(db_, "UPDATE world_settings SET allow_guests=?1,"
           "squad_level_limit=CASE WHEN ?3<0 THEN squad_level_limit ELSE ?3 END,"
           "initial_level=CASE WHEN ?4<0 THEN initial_level ELSE ?4 END,"
           "forge_min_seconds=CASE WHEN ?5<0 THEN forge_min_seconds ELSE ?5 END,"
           "forge_max_seconds=CASE WHEN ?6<0 THEN forge_max_seconds ELSE ?6 END,"
           "area_per_mob=CASE WHEN ?7<0 THEN area_per_mob ELSE ?7 END,"
           "base_drop_multiplier=CASE WHEN ?8<0 THEN base_drop_multiplier ELSE ?8 END,"
           "version=version+1 WHERE id=1 AND version=?2 AND version<9223372036854775807",
      allow_guests, static_cast<std::int64_t>(version), squad_level_limit.value_or(-1),
      initial_level.value_or(-1), forge_cooldown ? forge_cooldown->min_seconds : -1,
      forge_cooldown ? forge_cooldown->max_seconds : -1, area_per_mob.value_or(-1),
      base_drop_multiplier.value_or(-1));
  if (sqlite3_changes(db_) != 1) return {false, "version-conflict"};
  if (area_per_mob_overrides) {
    execute(db_, "DELETE FROM spawn_area_overrides");
    for (const auto& [map, area] : *area_per_mob_overrides)
      run(db_, "INSERT INTO spawn_area_overrides(map_id,area_per_mob) VALUES(?1,?2)", map, area);
  }
  transaction.commit();
  if (squad_level_limit)
    squad_level_limit_.store(static_cast<std::uint32_t>(*squad_level_limit), std::memory_order_relaxed);
  return {true, {}};
}

std::vector<PublicUnique> Guests::public_uniques() const {
  if (memory_) return {};
  std::lock_guard lock(mutex_);
  Statement query(db_, "SELECT f.type,p.name,f.owner,round(f.forged_at*1000),round(f.ready_at*1000),"
                       "f.forge_count FROM forged_uniques f JOIN profiles p ON p.account=f.owner "
                       "ORDER BY f.ready_at,f.type");
  std::vector<PublicUnique> result;
  while (query.step() == SQLITE_ROW) {
    result.push_back({static_cast<std::uint32_t>(sqlite3_column_int(query.value, 0)),
                      column_text(query.value, 1), public_account_id(column_text(query.value, 2)),
                      sqlite3_column_int64(query.value, 3), sqlite3_column_int64(query.value, 4),
                      sqlite3_column_int64(query.value, 5)});
  }
  return result;
}

AdminResult Guests::admin_update_unique(const std::string& actor, std::int64_t type,
                                         std::uint64_t forge_count, std::int64_t ready_at_ms,
                                         std::int64_t remaining_seconds, double now) {
  if (memory_) return {false, "unavailable-in-rift"};
  std::lock_guard lock(mutex_);
  Transaction transaction(db_);
  if (!administrator(db_, actor)) return {false, "admin-required"};
  if (type < 1 || type > limits::maximum_petal_type || remaining_seconds < 0 ||
      remaining_seconds > std::numeric_limits<std::uint32_t>::max() ||
      !std::isfinite(now) || now < 0 || now >= limits::maximum_npc_time) {
    return {false, "invalid-forge-cooldown"};
  }
  // Reject both a reforge and another admin's edit since the list was loaded.
  run(db_, "UPDATE forged_uniques SET ready_at=?1 WHERE type=?2 AND forge_count=?3 "
           "AND round(ready_at*1000)=?4 AND forged_at<=?1",
      now + remaining_seconds, type, forge_count, ready_at_ms);
  if (sqlite3_changes(db_) != 1) return {false, "version-conflict"};
  transaction.commit();
  return {true, {}};
}

AdminResult Guests::admin_update_starter(const std::string& actor, std::uint64_t version,
                                         const std::vector<InventoryEntry>& inventory) {
  if (memory_) return {false, "unavailable-in-rift"};
  if (!valid_admin_inventory(inventory)) {
    return {false, "invalid-inventory"};
  }
  std::lock_guard lock(mutex_);
  Transaction transaction(db_);
  if (!administrator(db_, actor)) {
    return {false, "admin-required"};
  }
  run(db_,
      "UPDATE starter_grant_config SET version=version+1 WHERE id=1 "
      "AND version=?1 AND version<9223372036854775807",
      static_cast<std::int64_t>(version));
  if (sqlite3_changes(db_) != 1) {
    return {false, "version-conflict"};
  }
  execute(db_, "DELETE FROM starter_grant");
  for (const auto& item : inventory) {
    if (item.count == 0) {
      continue;
    }
    run(db_, "INSERT INTO starter_grant(type,rarity,count) VALUES(?1,?2,?3)", item.type,
        item.rarity, item.count);
  }
  transaction.commit();
  return {true, {}};
}

AdminResult Guests::admin_update_user(const std::string& actor, const std::string& account,
                                      std::uint64_t version,
                                      const std::vector<InventoryEntry>& inventory,
                                      std::optional<std::uint32_t> level,
                                      std::optional<std::uint32_t> stars) {
  if (memory_) return {false, "unavailable-in-rift"};
  if (!valid_admin_inventory(inventory) ||
      (level && (*level < 1 || *level > core::level_experience_thresholds.size()))) {
    return {false, "invalid-profile"};
  }
  std::lock_guard lock(mutex_);
  Transaction transaction(db_);
  if (!administrator(db_, actor)) {
    return {false, "admin-required"};
  }
  Statement profile(db_, "SELECT version,experience FROM profiles WHERE account=?1", account);
  if (profile.step() != SQLITE_ROW) {
    return {false, "unknown-user"};
  }
  if (static_cast<std::uint64_t>(sqlite3_column_int64(profile.value, 0)) != version ||
      version >= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
    return {false, "version-conflict"};
  }
  const auto previous_level = core::level_from_experience(sqlite3_column_int64(profile.value, 1));
  const auto before_talents = read_talents(db_, account);
  const auto old_slots = read_equipment_slots(db_, account);
  auto new_slots = core::talent_effects(before_talents).slots;
  if (level && *level < previous_level && !within_talent_budget(before_talents, *level)) {
    run(db_, "DELETE FROM talents WHERE account=?1", account);
    new_slots = core::talent_effects({}).slots;
  }
  for (const auto& item : inventory) {
    if (item.count > std::numeric_limits<std::uint32_t>::max() -
                         (usable_owned(db_, account, item.type, item.rarity) -
                          owned(db_, account, item.type, item.rarity))) {
      return {false, "inventory-overflow"};
    }
    set_balance(db_, account, item.type, item.rarity, item.count);
  }
  remap_equipment(db_, account, old_slots, new_slots, InventoryCheck::required);
  // Saving inventory alone preserves progress within the current level.
  run(db_, "UPDATE profiles SET version=version+1,experience=?2,"
           "stars=CASE WHEN ?3<0 THEN stars ELSE ?3 END WHERE account=?1", account,
      level && *level != previous_level ? core::level_experience_thresholds.at(*level - 1)
                                        : sqlite3_column_int64(profile.value, 1),
      stars ? static_cast<std::int64_t>(*stars) : -1);
  transaction.commit();
  return {true, {}};
}

}  // namespace florr::store
