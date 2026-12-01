/**
 * @file mercenary.cpp
 *
 * ed-3e mercenary data. The full system (recruitment, AI, panels) is built on
 * top of this in later stages; for now this holds the persistent state.
 */
#include "ed3e/mercenary.hpp"

#include "ed3e/mercenary_panel.hpp"

#include "multi.h"
#include "player.h"
#include "qol/chatlog.h"
#include "engine/random.hpp"
#include "tables/playerdat.hpp"
#include "utils/language.h"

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

bool IsMeleeWeapon(const Item &item)
{
	return item._itype == ItemType::Sword || item._itype == ItemType::Axe || item._itype == ItemType::Mace;
}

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

/** @brief Gives the class' normal starting gear to a fresh mercenary. */
void GiveStartingEquipment(MercenaryClass cls)
{
	MercenaryProfile &profile = MercenaryStateData.profiles[static_cast<int>(cls)];
	for (const Item &item : profile.equipment) {
		if (item.IDidx != IDI_NONE)
			return; // already equipped, keep whatever it has
	}

	const PlayerStartingLoadoutData &loadout = GetPlayerStartingLoadoutForClass(HeroClassFor(cls));
	for (_item_indexes idx : loadout.items) {
		if (idx == IDI_NONE)
			continue;
		Item item;
		RecreateItem(*MyPlayer, item, idx, 0, GenerateSeed(), 0, 0);
		for (int slot = 0; slot < NUM_INVLOC; slot++) {
			if (MercenaryCanEquip(cls, item, slot) && profile.equipment[slot].IDidx == IDI_NONE) {
				profile.equipment[slot] = item;
				break;
			}
		}
	}
}

} // namespace

bool MercenaryCanEquip(MercenaryClass cls, const Item &item, int slot)
{
	switch (slot) {
	case INVLOC_HEAD: return item._iLoc == ILOC_HELM;
	case INVLOC_CHEST: return item._iLoc == ILOC_ARMOR;
	case INVLOC_AMULET: return item._iLoc == ILOC_AMULET;
	case INVLOC_RING_LEFT:
	case INVLOC_RING_RIGHT: return item._iLoc == ILOC_RING;
	case INVLOC_HAND_LEFT:
	case INVLOC_HAND_RIGHT:
		switch (cls) {
		case MercenaryClass::Warrior:
			return IsMeleeWeapon(item) || item._itype == ItemType::Shield;
		case MercenaryClass::Rogue:
			return item._itype == ItemType::Bow;
		case MercenaryClass::Sorcerer:
			return item._itype == ItemType::Staff;
		}
		return false;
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

	// Equipment bonuses.
	for (const Item &item : ActiveProfile().equipment) {
		if (item.IDidx == IDI_NONE)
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
	return {
		.strength = attributes.baseStr,
		.magic = attributes.baseMag,
		.dexterity = attributes.baseDex,
		.vitality = attributes.baseVit,
	};
}

MercenaryAttributes GetActiveMercenaryAttributes()
{
	return GetMercenaryAttributes(MercenaryStateData.activeClass);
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

int MercenaryArmorClass()
{
	if (!MercenaryStateData.hired)
		return 0;
	return ComputeMercenaryStats().armor;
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
	if (MercenaryStateData.hired)
		return 1;
	const int price = MercenaryHirePrice();
	if (MyPlayer->_pGold < price)
		return 2;
	MyPlayer->_pGold -= price;
	MercenaryStateData.hired = true;
	MercenaryStateData.activeClass = cls;
	GiveStartingEquipment(cls);
	MercenaryProfile &profile = MercenaryStateData.profiles[static_cast<int>(cls)];
	// ed-3e: the mercenary is always as experienced as the player.
	profile.level = static_cast<uint8_t>(MercenaryLevel());
	profile.hitPoints = ComputeMercenaryStats().maxHitPoints;
	return 0;
}

} // namespace devilution
