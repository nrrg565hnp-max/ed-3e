/**
 * @file mercenary.cpp
 *
 * ed-3e mercenary data. The full system (recruitment, AI, panels) is built on
 * top of this in later stages; for now this holds the persistent state.
 */
#include "ed3e/mercenary.hpp"

#include "player.h"

namespace devilution {

MercenaryState MercenaryStateData;

void ResetMercenaryState()
{
	MercenaryStateData = MercenaryState {};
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
