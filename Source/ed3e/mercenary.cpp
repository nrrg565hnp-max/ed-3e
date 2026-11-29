/**
 * @file mercenary.cpp
 *
 * ed-3e mercenary data. The full system (recruitment, AI, panels) is built on
 * top of this in later stages; for now this holds the persistent state.
 */
#include "ed3e/mercenary.hpp"

#include "ed3e/mercenary_panel.hpp"

#include "player.h"
#include "engine/random.hpp"
#include "tables/playerdat.hpp"

namespace devilution {

MercenaryState MercenaryStateData;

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
	const int level = std::max<int>(1, ActiveMercenaryProfile().level);
	const auto &attributes = GetClassAttributes(
	    cls == MercenaryClass::Warrior ? HeroClass::Warrior : cls == MercenaryClass::Rogue ? HeroClass::Rogue : HeroClass::Sorcerer);
	const auto &combat = GetPlayerCombatDataForClass(
	    cls == MercenaryClass::Warrior ? HeroClass::Warrior : cls == MercenaryClass::Rogue ? HeroClass::Rogue : HeroClass::Sorcerer);

	MercenaryStats stats;
	const int baseHitPoints = cls == MercenaryClass::Warrior ? 35 : cls == MercenaryClass::Rogue ? 30 : 25;
	const int hitPointsPerLevel = cls == MercenaryClass::Warrior ? 9 : cls == MercenaryClass::Rogue ? 8 : 7;
	stats.maxHitPoints = baseHitPoints + hitPointsPerLevel * (level - 1);
	stats.toHit = (cls == MercenaryClass::Rogue ? combat.baseRangedToHit : combat.baseMeleeToHit) + 5 * (level - 1);
	stats.armor = 0;
	stats.fireResistance = 0;
	stats.lightningResistance = 0;
	stats.magicResistance = 0;
	(void)attributes;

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

	return stats;
}

void MercenaryGainExperience(int monsterLevel, uint32_t experience)
{
	if (!MercenaryStateData.hired)
		return;

	MercenaryProfile &profile = ActiveMercenaryProfile();
	if (profile.level >= MaxMercenaryLevel)
		return;

	const uint32_t gained = static_cast<uint32_t>(std::clamp<double>(static_cast<double>(experience) * (1.0 + static_cast<double>(monsterLevel) / 10.0), 0, static_cast<double>(std::numeric_limits<uint32_t>::max())));
	profile.experience += gained;

	while (profile.level < MaxMercenaryLevel && profile.experience >= GetNextExperienceThresholdForLevel(static_cast<unsigned>(profile.level + 1))) {
		profile.level++;
		profile.hitPoints = ComputeMercenaryStats().maxHitPoints;
	}

	if (profile.hitPoints <= 0)
		profile.hitPoints = ComputeMercenaryStats().maxHitPoints;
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
}

int MercenaryHirePrice()
{
	return static_cast<int>(MyPlayer->getCharacterLevel()) * 500;
}

int HireMercenary(MercenaryClass cls)
{
	if (MercenaryStateData.hired)
		return 1;
	const int price = MercenaryHirePrice();
	if (MyPlayer->_pGold < price)
		return 2;
	MyPlayer->_pGold -= price;
	if (MercenaryStateData.profiles[static_cast<int>(cls)].level == 0)
		MercenaryStateData.profiles[static_cast<int>(cls)].level = 1;
	MercenaryStateData.hired = true;
	MercenaryStateData.activeClass = cls;
	GiveStartingEquipment(cls);
	MercenaryProfile &profile = MercenaryStateData.profiles[static_cast<int>(cls)];
	profile.hitPoints = ComputeMercenaryStats().maxHitPoints;
	return 0;
}

} // namespace devilution
