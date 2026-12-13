#pragma once

#include <cstdint>
#include <string_view>

#include "items.h"

namespace devilution {

/** @brief The three mercenary classes that can be hired from Ogden. */
enum class MercenaryClass : uint8_t {
	Warrior = 0,
	Rogue = 1,
	Sorcerer = 2,
};

constexpr int NumMercenaryClasses = 3;
/** @brief Localized name of the mercenary class. */
std::string_view MercenaryClassName(MercenaryClass cls);
/** @brief Equipment slots, matching the player's (head, rings, amulet, hands, chest). */
constexpr int MercenaryEquipSlots = 8;
/** @brief Inventory cells, matching the player's inventory grid. */
constexpr int MercenaryInventoryCells = 40;

/** @brief Persistent state of one mercenary class (equipment is never shared between classes). */
struct MercenaryProfile {
	/** @brief Cached level, always the player's level (see MercenaryLevel()). */
	uint8_t level = 1;
	/** @brief Current hit points (the maximum is derived from level, class and gear). */
	int32_t hitPoints = 0;
	Item equipment[MercenaryEquipSlots] = {};
	/** @brief Backpack items, same representation as Player::InvList. */
	Item inventory[MercenaryInventoryCells] = {};
	/** @brief Backpack occupation, same representation as Player::InvGrid (+/- (list index + 1)). */
	int8_t grid[MercenaryInventoryCells] = {};
};

/** @brief Everything the save file keeps about the hired mercenary. */
struct MercenaryState {
	bool hired = false;
	MercenaryClass activeClass = MercenaryClass::Warrior;
	MercenaryProfile profiles[NumMercenaryClasses] = {};
};

extern MercenaryState MercenaryStateData;

inline MercenaryProfile &ActiveMercenaryProfile()
{
	return MercenaryStateData.profiles[static_cast<int>(MercenaryStateData.activeClass)];
}

/** @brief Reset everything to "no mercenary hired" (used for new games and old saves). */
void ResetMercenaryState();

/**
 * @brief The mercenary's level.
 *
 * ed-3e: a hired mercenary is exactly as experienced as the player, so its level is
 * always the player's character level. Experience is not tracked separately.
 */
int MercenaryLevel();

/** @brief The class' starting attributes, which the mercenary uses unchanged. */
struct MercenaryAttributes {
	int strength = 0;
	int magic = 0;
	int dexterity = 0;
	int vitality = 0;
};

/**
 * @brief The class' starting attributes plus the attribute points it gains automatically.
 *
 * ed-3e: the mercenary spends its points itself - 2 strength per level and 3 points of the class'
 * main attribute (vitality for the warrior, dexterity for the rogue, magic for the sorcerer).
 */
MercenaryAttributes GetMercenaryAttributes(MercenaryClass cls);
/** @brief Starting attributes of the hired mercenary's class. */
MercenaryAttributes GetActiveMercenaryAttributes();
/**
 * @brief The mercenary's attributes including the bonuses of its equipped items.
 *
 * The character sheet shows the class values as "base" and these as "now", the same way
 * the player's sheet separates the distributed points from the item bonuses.
 */
MercenaryAttributes GetActiveMercenaryAttributesWithGear();

/**
 * @brief Keeps the cached level and the hit points in sync with the player's level.
 *
 * Called from the game logic every tick; level ups raise the maximum hit points and
 * restore the mercenary to full health.
 */
void SyncMercenaryLevel();

/** @brief Derived combat stats of the hired mercenary (items will add to these later). */
struct MercenaryStats {
	int maxHitPoints = 0;
	int toHit = 0;
	int armor = 0;
	int fireResistance = 0;
	int lightningResistance = 0;
	int magicResistance = 0;
	int minDamage = 0;
	int maxDamage = 0;
};

/** @brief Whether the given class may wear the item in the given equipment slot. */
bool MercenaryCanEquip(MercenaryClass cls, const Item &item, int slot);

MercenaryStats ComputeMercenaryStats();

/**
 * @brief ed-3e: the mercenary's resistance against one damage type (fire, lightning or magic).
 *
 * The three resistances cover fire, lightning and magic (acid included, like the hero's magic
 * resistance) and come from the gear plus the difficulty penalty. They can be negative.
 */
int MercenaryResistance(const MercenaryStats &stats, DamageType damageType);

/**
 * @brief ed-3e: applies the mercenary's resistance to a hit.
 *
 * A positive resistance lowers the damage, a negative one - the nightmare and hell penalty of an
 * expansion game - raises it, exactly like the hero's resistances work (see PlayerMHit). The result
 * never drops below one point.
 */
int MercenaryResistDamage(int damage, DamageType damageType);

/** @brief Current hit points of the hired mercenary (0 when none is hired). */
int MercenaryHitPoints();

/**
 * @brief Restores hit points to the hired mercenary, clamped to its maximum.
 * @return The amount actually restored.
 */
int MercenaryRestoreHitPoints(int amount);

/** @brief Armor class of the hired mercenary, monsters use it for their chance to hit. */
int MercenaryArmorClass();

/**
 * @brief Applies damage to the hired mercenary.
 *
 * When the hit points reach zero the mercenary dies: it is removed from the
 * level, no longer counts as hired (so it must be hired again) and its
 * equipment and backpack are kept for the next hire.
 */
void MercenaryTakeDamage(int damage);

/** @brief What happened when the mercenary was given a potion. */
enum class MercenaryPotionResult : uint8_t {
	/** @brief The potion was drunk and hit points were restored. */
	Drunk,
	/** @brief The mercenary does not drink that item (only life restoring potions). */
	NotDrinkable,
	/** @brief The mercenary is not hurt, the potion was not used up. */
	NotHurt,
	/** @brief ed-3e: it is a mana potion, and the mercenary has no mana to restore. */
	NoMana,
};

/**
 * @brief Whether the mercenary drinks the given item.
 *
 * ed-3e: the mercenary has no mana, so it drinks the life restoring potions only - the red
 * healing potion, the yellow rejuvenation potion and the two full ones (full life and full
 * rejuvenation). Rejuvenation simply restores more life than healing does.
 */
bool MercenaryCanDrinkPotion(const Item &item);

/**
 * @brief Has the hired mercenary drink a potion.
 *
 * The restored amount is the one a player of the same class gets from the potion, so a
 * mercenary is never healed more or less than the player would be.
 */
MercenaryPotionResult MercenaryDrinkPotion(const Item &item);

/** @brief Gold price for hiring: the player's character level * 500. */
int MercenaryHirePrice();/**
 * @brief Hire the given class if no mercenary is hired and the player can pay.
 * @return 0 on success, 1 when a mercenary is already hired, 2 when gold is missing.
 */
int HireMercenary(MercenaryClass cls);

} // namespace devilution
