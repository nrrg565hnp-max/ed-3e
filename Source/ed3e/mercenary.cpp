/**
 * @file mercenary.cpp
 *
 * ed-3e mercenary data. The full system (recruitment, AI, panels) is built on
 * top of this in later stages; for now this holds the persistent state.
 */
#include "ed3e/mercenary.hpp"

#include <algorithm>

#include "ed3e/expansion.hpp"
#include "ed3e/mercenary_entity.hpp"
#include "ed3e/mercenary_inventory.hpp"
#include "ed3e/mercenary_panel.hpp"

#include "effects.h"
#include "multi.h"
#include "player.h"
#include "qol/chatlog.h"
#include "stores.h"
#include "engine/random.hpp"
#include "tables/playerdat.hpp"
#include "utils/language.h"
#include "utils/log.hpp"

namespace devilution {

MercenaryState MercenaryStateData;

std::string_view MercenaryClassName(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior: return _("Warrior");
	case MercenaryClass::Rogue: return _("Rogue");
	case MercenaryClass::Sorcerer: return _("Sorcerer");
	}
	return _("Warrior");
}

void ResetMercenaryState()
{
	MercenaryStateData = MercenaryState {};
}

namespace {

const MercenaryProfile &ActiveProfile()
{
	return MercenaryStateData.profiles[static_cast<int>(MercenaryStateData.activeClass)];
}

} // namespace

namespace {

HeroClass HeroClassFor(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior: return HeroClass::Warrior;
	case MercenaryClass::Rogue: return HeroClass::Rogue;
	case MercenaryClass::Sorcerer: return HeroClass::Sorcerer;
	}
	return HeroClass::Warrior;
}

} // namespace

bool MercenaryCanEquip(MercenaryClass cls, const Item &item, int slot)
{
	// ed-3e: the class rules live in MercenaryCanEquipItem(), this only checks whether the
	// item fits the given body slot.
	if (!MercenaryCanEquipItem(cls, item))
		return false;

	switch (slot) {
	case INVLOC_HEAD: return item._iLoc == ILOC_HELM;
	case INVLOC_CHEST: return item._iLoc == ILOC_ARMOR;
	case INVLOC_AMULET: return item._iLoc == ILOC_AMULET;
	case INVLOC_RING_LEFT:
	case INVLOC_RING_RIGHT: return item._iLoc == ILOC_RING;
	case INVLOC_HAND_LEFT:
	case INVLOC_HAND_RIGHT:
		return item.isEquipment() && IsAnyOf(item._iLoc, ILOC_ONEHAND, ILOC_TWOHAND);
	default:
		return false;
	}
}

MercenaryStats ComputeMercenaryStats()
{
	const MercenaryClass cls = MercenaryStateData.activeClass;
	const HeroClass heroClass = HeroClassFor(cls);
	const ClassAttributes &attributes = GetClassAttributes(heroClass);
	const PlayerCombatData &combat = GetPlayerCombatDataForClass(heroClass);
	const MercenaryAttributes base = GetMercenaryAttributes(cls);
	const int level = MercenaryLevel();

	MercenaryStats stats;
	// ed-3e: the mercenary is exactly as strong as a player of its class and level who
	// never spent an attribute point. The base attributes are therefore the class'
	// starting attributes, and the life follows the engine's own formula
	// (Player::calculateBaseLife()), which already scales with the level.
	const auto baseLife = attributes.adjLife + attributes.lvlLife * level + attributes.chrLife * base.vitality;
	stats.maxHitPoints = static_cast<int>(baseLife.raw()) >> Fixed10_6::FractionalBitsV;
	// Chance to hit, the same formula a player of that class has (Player::GetMeleeToHit() /
	// GetRangedToHit()), item bonuses are added below.
	stats.toHit = cls == MercenaryClass::Rogue
	    ? combat.baseRangedToHit + level + base.dexterity
	    : combat.baseMeleeToHit + level + base.dexterity / 2;
	stats.armor = 0;
	stats.fireResistance = 0;
	stats.lightningResistance = 0;
	stats.magicResistance = 0;

	// Equipment bonuses, but only from the gear the mercenary can actually use.
	for (const Item &item : ActiveProfile().equipment) {
		if (item.isEmpty() || !item._iStatFlag)
			continue;
		stats.armor += item._iAC + item._iPLAC;
		stats.toHit += item._iPLToHit;
		stats.fireResistance += item._iPLFR;
		stats.lightningResistance += item._iPLLR;
		stats.magicResistance += item._iPLMR;
		stats.maxHitPoints += static_cast<int>(item._iPLHP.raw()) >> Fixed10_6::FractionalBitsV;
		stats.minDamage += item._iMinDam;
		stats.maxDamage += item._iMaxDam;
	}

	// ed-3e: nightmare and hell take their resistance points away from the mercenary exactly like
	// they do from the hero (see CalcPlrResistances), so a negative resistance is a real
	// vulnerability here too.
	const int difficultyPenalty = Ed3eDifficultyResistPenalty();
	stats.fireResistance = std::clamp(stats.fireResistance - difficultyPenalty, MinResistance, MaxResistance);
	stats.lightningResistance = std::clamp(stats.lightningResistance - difficultyPenalty, MinResistance, MaxResistance);
	stats.magicResistance = std::clamp(stats.magicResistance - difficultyPenalty, MinResistance, MaxResistance);

	if (stats.minDamage == 0 && stats.maxDamage == 0) {
		// Unarmed: classes still fight, sorcerer with magic.
		switch (cls) {
		case MercenaryClass::Warrior:
			stats.minDamage = 1;
			stats.maxDamage = 2 + level / 2;
			break;
		case MercenaryClass::Rogue:
			stats.minDamage = 1;
			stats.maxDamage = 1 + level / 3;
			break;
		case MercenaryClass::Sorcerer:
			stats.minDamage = 2;
			stats.maxDamage = 4 + level;
			break;
		}
	}

	// Strength/dexterity damage bonus, the same formula a player of that class uses
	// (Player::CalcPlrDamageMod()).
	const int damageMod = cls == MercenaryClass::Rogue
	    ? level * (base.strength + base.dexterity) / 200
	    : level * base.strength / 100;
	stats.minDamage += damageMod;
	stats.maxDamage += damageMod;

	return stats;
}

int MercenaryLevel()
{
	if (MyPlayer == nullptr)
		return 1;
	return std::max<int>(1, MyPlayer->getCharacterLevel());
}

MercenaryAttributes GetMercenaryAttributes(MercenaryClass cls)
{
	const ClassAttributes &attributes = GetClassAttributes(HeroClassFor(cls));
	// ed-3e: the mercenary spends its points automatically. Every level it gains 2 strength and
	// 3 points of its class' main attribute (vitality for the warrior, dexterity for the rogue,
	// magic for the sorcerer), starting from the class values on level 1.
	const int levels = std::max(0, MercenaryLevel() - 1);
	MercenaryAttributes result {
		.strength = attributes.baseStr + 2 * levels,
		.magic = attributes.baseMag,
		.dexterity = attributes.baseDex,
		.vitality = attributes.baseVit,
	};
	switch (cls) {
	case MercenaryClass::Warrior:
		result.vitality += 3 * levels;
		break;
	case MercenaryClass::Rogue:
		result.dexterity += 3 * levels;
		break;
	case MercenaryClass::Sorcerer:
		result.magic += 3 * levels;
		break;
	}
	return result;
}

MercenaryAttributes GetActiveMercenaryAttributes()
{
	return GetMercenaryAttributes(MercenaryStateData.activeClass);
}

MercenaryAttributes GetActiveMercenaryAttributesWithGear()
{
	MercenaryAttributes attributes = GetActiveMercenaryAttributes();
	for (const Item &item : ActiveProfile().equipment) {
		// ed-3e: gear the mercenary's attributes do not cover gives nothing, exactly like the
		// player's unusable items.
		if (item.isEmpty() || !item._iStatFlag)
			continue;
		attributes.strength += item._iPLStr;
		attributes.magic += item._iPLMag;
		attributes.dexterity += item._iPLDex;
		attributes.vitality += item._iPLVit;
	}
	return attributes;
}

void SyncMercenaryLevel()
{
	if (!MercenaryStateData.hired)
		return;

	MercenaryProfile &profile = ActiveMercenaryProfile();
	const int level = MercenaryLevel();
	const int maxHitPoints = ComputeMercenaryStats().maxHitPoints;

	if (profile.level != level) {
		// The player leveled up, so the mercenary did too: the higher maximum also
		// restores the mercenary to full health.
		profile.level = static_cast<uint8_t>(level);
		profile.hitPoints = maxHitPoints;
		// ed-3e: the attributes grow with the level, so gear that was too good before may be
		// usable now (and the other way around when the player's level drops).
		if (IsMercenarySpawned()) {
			PullMercenaryInventory();
			RefreshMercenaryStats();
		}
		return;
	}

	if (profile.hitPoints <= 0 || profile.hitPoints > maxHitPoints)
		profile.hitPoints = maxHitPoints;
}

int MercenaryHitPoints()
{
	if (!MercenaryStateData.hired)
		return 0;
	return ActiveMercenaryProfile().hitPoints;
}

int MercenaryRestoreHitPoints(int amount)
{
	if (!MercenaryStateData.hired || amount <= 0)
		return 0;
	MercenaryProfile &profile = ActiveMercenaryProfile();
	const int maxHitPoints = ComputeMercenaryStats().maxHitPoints;
	if (profile.hitPoints >= maxHitPoints)
		return 0;
	const int restored = std::min<int>(amount, maxHitPoints - profile.hitPoints);
	profile.hitPoints += restored;
	return restored;
}

int MercenaryArmorClass()
{
	if (!MercenaryStateData.hired)
		return 0;
	return ComputeMercenaryStats().armor;
}

int MercenaryResistance(const MercenaryStats &stats, DamageType damageType)
{
	switch (damageType) {
	case DamageType::Fire:
		return stats.fireResistance;
	case DamageType::Lightning:
		return stats.lightningResistance;
	case DamageType::Magic:
	case DamageType::Acid:
		// Acid goes through the magic resistance, like a player's (see PlayerMHit).
		return stats.magicResistance;
	default:
		return 0;
	}
}

int MercenaryResistDamage(int damage, DamageType damageType)
{
	const int resistance = MercenaryResistance(ComputeMercenaryStats(), damageType);
	if (resistance == 0)
		return damage;
	damage -= damage * resistance / 100;
	return std::max(1, damage);
}

void MercenaryTakeDamage(int damage)
{
	if (!MercenaryStateData.hired || damage <= 0)
		return;

	MercenaryProfile &profile = ActiveMercenaryProfile();
	profile.hitPoints -= damage;
	if (profile.hitPoints > 0)
		return;

	profile.hitPoints = 0;
	MercenaryStateData.hired = false;
	CloseMercenaryPanels();
	AddMessageToChatLog(_("Your mercenary has fallen."), nullptr, UiFlags::ColorRed);
}

bool MercenaryCanDrinkPotion(const Item &item)
{
	// Item::clear() only resets the type, the remaining ids stay: an empty slot has to be
	// excluded explicitly or a stale "healing potion" would heal the mercenary for free.
	if (item.isEmpty())
		return false;
	// ed-3e: everything that restores a player's life works on the mercenary, the full life and
	// the full rejuvenation potion included. Mana potions are not drinkable - no mana.
	return IsAnyOf(item._iMiscId, IMISC_HEAL, IMISC_REJUV, IMISC_FULLHEAL, IMISC_FULLREJUV);
}

MercenaryPotionResult MercenaryDrinkPotion(const Item &item)
{
	if (!MercenaryStateData.hired)
		return MercenaryPotionResult::NotDrinkable;
	if (IsAnyOf(item._iMiscId, IMISC_MANA, IMISC_FULLMANA))
		return MercenaryPotionResult::NoMana;
	if (!MercenaryCanDrinkPotion(item))
		return MercenaryPotionResult::NotDrinkable;

	MercenaryProfile &profile = ActiveMercenaryProfile();
	const int maxHitPoints = ComputeMercenaryStats().maxHitPoints;
	if (profile.hitPoints >= maxHitPoints)
		return MercenaryPotionResult::NotHurt;

	if (IsAnyOf(item._iMiscId, IMISC_FULLHEAL, IMISC_FULLREJUV)) {
		// ed-3e: the full life and full rejuvenation potions restore everything the mercenary
		// has to restore, exactly like they do for the player.
		profile.hitPoints = maxHitPoints;
		PlaySFX(ItemInvSnds[ItemCAnimTbl[item._iCurs]]);
		return MercenaryPotionResult::Drunk;
	}

	// The same amount a player of that class gets: Player::RestorePartialLife() restores
	// max / 8 + rnd(max / 4) hit points, scaled by the class' item restore multiplier.
	const int base = maxHitPoints / 8 + GenerateRnd(std::max(1, maxHitPoints / 4));
	const Fixed26_6 amount = Fixed26_6::fromInt(base) * GetClassAttributes(HeroClassFor(MercenaryStateData.activeClass)).itmRestoreLife;
	const int restored = std::max(1, amount.whole());
	profile.hitPoints = std::min<int32_t>(maxHitPoints, profile.hitPoints + restored);
	// The same sound the player hears when drinking it.
	PlaySFX(ItemInvSnds[ItemCAnimTbl[item._iCurs]]);
	return MercenaryPotionResult::Drunk;
}

int MercenaryHirePrice()
{
	return std::max(1, MercenaryLevel()) * 500;
}

int HireMercenary(MercenaryClass cls)
{
	// ed-3e: multiplayer games have no mercenary at all, so nobody can hire one.
	// Ogden answers with the "already hired" line, which is the closest existing
	// answer to "you can not take one right now".
	if (gbIsMultiplayer)
		return 1;
	if (MercenaryStateData.hired && MercenaryStateData.activeClass == cls)
		return 1; // the same mercenary is already hired
	const int price = MercenaryHirePrice();
	// ed-3e: pay from all the player's gold (backpack, belt and stash), like every store
	// service does, and only dismiss the current mercenary once the new one is affordable.
	if (!PlayerCanAfford(price))
		return 2;
	if (MercenaryStateData.hired) {
		// ed-3e: hiring another class replaces the current mercenary. Each class keeps its
		// own equipment and backpack, so the dismissed one loses nothing.
		RemoveMercenaryEntity();
		MercenaryStateData.hired = false;
	}
	TakePlrsMoney(price);
	MercenaryStateData.hired = true;
	MercenaryStateData.activeClass = cls;
	// ed-3e: like Diablo III the mercenary brings no equipment of its own; the player has
	// to gear it up. Its per-class equipment and backpack are kept, so a rehired mercenary
	// of the same class comes back with everything it wore before.
	MercenaryProfile &profile = MercenaryStateData.profiles[static_cast<int>(cls)];
	// ed-3e: the mercenary is always as experienced as the player.
	profile.level = static_cast<uint8_t>(MercenaryLevel());
	profile.hitPoints = ComputeMercenaryStats().maxHitPoints;
	return 0;
}

} // namespace devilution
