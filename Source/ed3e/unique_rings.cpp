/**
 * @file unique_rings.cpp
 *
 * ed-3e: the two Diablo II rings, see unique_rings.hpp.
 */
#include "ed3e/unique_rings.hpp"

#include <cstdint>

#include "ed3e/build_flags.hpp"
#include "engine/random.hpp"
#include "items.h"
#include "tables/itemdat.h"
#include "utils/fixed_point.hpp"
#include "utils/log.hpp"
#include "utils/str_cat.hpp"

namespace devilution {

namespace {

/** @brief The two fixed bonuses of a ring, decided by its item row. */
void ApplyBonuses(Item &item)
{
	if (item.IDidx == IDI_ED3E_SOJ) {
		item._iPLMag = 20;
		item._iPLMana = Fixed10_6::fromInt(100);
	} else {
		item._iPLVit = 20;
		item._iPLHP = Fixed10_6::fromInt(100);
	}
}

void BuildRing(Item &item, uint16_t icreateinfo, uint32_t iseed)
{
	// Crafted quality: orange name, no sockets from the socket formula and no affix roll, exactly
	// like the other crafted items (see ed3e/crafted.*). The name comes from the item table row.
	item._iSeed = iseed;
	item._iCreateInfo = icreateinfo;
	item._iMagical = ITEM_QUALITY_CRAFTED;
	ApplyBonuses(item);
}

void FinishRing(Item &item)
{
	// SetupItem() rolls the sockets (crafted gear never gets any) and clears the identified flag,
	// which a crafted ring immediately earns back.
	SetupItem(item);
	item._iIdentified = true;
}

} // namespace

bool Ed3eIsD2RingIndex(_item_indexes idx)
{
	return idx == IDI_ED3E_SOJ || idx == IDI_ED3E_MANALD;
}

bool Ed3eIsD2RingItem(const Item &item)
{
	return item._iMagical == ITEM_QUALITY_CRAFTED && Ed3eIsD2RingIndex(item.IDidx);
}

Item Ed3eCreateD2Ring(_item_indexes idx)
{
	Item item;
	InitializeItem(item, idx);
	BuildRing(item, 0, AdvanceRndSeed());
	FinishRing(item);
	return item;
}

void Ed3eRecreateD2Ring(Item &item, _item_indexes idx, uint16_t icreateinfo, uint32_t iseed, uint32_t dwBuff)
{
	item = {};
	InitializeItem(item, idx);
	item.dwBuff = dwBuff;
	BuildRing(item, icreateinfo, iseed);
	FinishRing(item);
}

#if ED3E_TEST_BUILD
bool Ed3eD2RingSelfCheck()
{
	bool ok = AllItemsList.size() > static_cast<size_t>(IDI_ED3E_MANALD)
	    && AllItemsList[IDI_ED3E_SOJ].iName == "The Stone of Jordan"
	    && AllItemsList[IDI_ED3E_MANALD].iName == "Manald Heal"
	    && AllItemsList[IDI_ED3E_SOJ].dropRate == 0 && AllItemsList[IDI_ED3E_MANALD].dropRate == 0;

	// The two rings come out as crafted items with exactly their own two bonuses.
	const Item soj = Ed3eCreateD2Ring(IDI_ED3E_SOJ);
	ok = ok && Ed3eIsD2RingItem(soj) && soj._iIdentified && soj._iCreateInfo == 0
	    && soj._iMagical == ITEM_QUALITY_CRAFTED
	    && soj._iPLMag == 20 && soj._iPLMana == 100 && soj._iPLVit == 0 && soj._iPLHP == 0;
	const Item manald = Ed3eCreateD2Ring(IDI_ED3E_MANALD);
	ok = ok && Ed3eIsD2RingItem(manald) && manald._iIdentified && manald._iCreateInfo == 0
	    && manald._iPLVit == 20 && manald._iPLHP == 100 && manald._iPLMag == 0 && manald._iPLMana == 0;

	// A record round trip keeps the ring and its bonuses.
	Item recreated;
	Ed3eRecreateD2Ring(recreated, IDI_ED3E_SOJ, soj._iCreateInfo, soj._iSeed, soj.dwBuff);
	ok = ok && recreated.IDidx == IDI_ED3E_SOJ && recreated._iMagical == ITEM_QUALITY_CRAFTED
	    && recreated._iPLMag == 20 && recreated._iPLMana == 100;

	LogInfo(StrCat("ed3e self-check: ", ok ? "PASS" : "FAIL",
	    " crafted Diablo II rings (SoJ magic ", soj._iPLMag, " mana ", soj._iPLMana.whole(),
	    ", Manald vitality ", manald._iPLVit, " life ", manald._iPLHP.whole(), ")"));
	return ok;
}
#endif // ED3E_TEST_BUILD

} // namespace devilution
