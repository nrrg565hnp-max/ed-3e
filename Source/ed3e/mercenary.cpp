/**
 * @file mercenary.cpp
 *
 * ed-3e mercenary data. The full system (recruitment, AI, panels) is built on
 * top of this in later stages; for now this holds the persistent state.
 */
#include "ed3e/mercenary.hpp"

#include "player.h"
#include "tables/playerdat.hpp"

namespace devilution {

MercenaryState MercenaryStateData;

void ResetMercenaryState()
{
	MercenaryStateData = MercenaryState {};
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
	return 0;
}

} // namespace devilution
