/**
 * @file unique_rings.cpp
 *
 * ed-3e: the two Diablo II unique rings, see unique_rings.hpp.
 */
#include "ed3e/unique_rings.hpp"

#include <cstdint>

#include "ed3e/build_flags.hpp"
#include "engine/random.hpp"
#include "items.h"
#include "player.h"
#include "tables/itemdat.h"
#include "utils/log.hpp"
#include "utils/str_cat.hpp"

namespace devilution {

namespace {

/** @brief The unique table row that names and describes the ring. */
_unique_items UniqueIdForIndex(_item_indexes idx)
{
	return idx == IDI_ED3E_SOJ ? UITEM_ED3E_SOJ : UITEM_ED3E_MANALD;
}

void BuildRing(const Player &player, Item &item, _item_indexes idx)
{
	// The unique row carries the name and the two bonuses, so the table stays the single source of
	// the values.
	Ed3eApplyUniqueItem(player, item, UniqueIdForIndex(idx));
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
	return item._iMagical == ITEM_QUALITY_UNIQUE && Ed3eIsD2RingIndex(item.IDidx);
}

Item Ed3eCreateD2Ring(const Player &player, _item_indexes idx)
{
	Item item;
	InitializeItem(item, idx);
	item._iSeed = AdvanceRndSeed();
	BuildRing(player, item, idx);
	return item;
}

void Ed3eRecreateD2Ring(const Player &player, Item &item, _item_indexes idx, uint16_t icreateinfo, uint32_t iseed, uint32_t dwBuff)
{
	item = {};
	InitializeItem(item, idx);
	item._iSeed = iseed;
	// The create info marks the item as unique; a record without one (an older save) is repaired
	// here, otherwise the item would lose its unique name.
	item._iCreateInfo = icreateinfo == 0 ? static_cast<uint16_t>(CF_UNIQUE) : icreateinfo;
	item.dwBuff = dwBuff;
	BuildRing(player, item, idx);
}

#if ED3E_TEST_BUILD
bool Ed3eD2RingSelfCheck()
{
	bool ok = true;

	// The item rows and the unique rows have to line up: the ring is built from its item row but
	// named by its unique row, and the unique row index is a compile time constant.
	if (UniqueItems.size() <= static_cast<size_t>(UITEM_ED3E_MANALD)) {
		LogInfo("ed3e self-check: FAIL the unique item table has no row for the Diablo II rings");
		return false;
	}
	ok = ok && UniqueItems[UITEM_ED3E_SOJ].UIName == "The Stone of Jordan"
	    && UniqueItems[UITEM_ED3E_MANALD].UIName == "Manald Heal";
	// The five classic rings the recipe consumes must still be the rows the recipe expects.
	ok = ok && UniqueItems[UITEM_BLEEDER].UIName == "The Bleeder"
	    && UniqueItems[UITEM_BRAMBLE].UIName == "Bramble"
	    && UniqueItems[UITEM_CONSTRICT].UIName == "Constricting Ring"
	    && UniqueItems[UITEM_ENGAGE].UIName == "Ring of Engagement"
	    && UniqueItems[UITEM_REGHA].UIName == "Ring of Regha";
	// And the item rows have to exist, otherwise the drop tables would index a stale entry.
	ok = ok && AllItemsList.size() > static_cast<size_t>(IDI_ED3E_MANALD)
	    && AllItemsList[IDI_ED3E_SOJ].iName == "The Stone of Jordan"
	    && AllItemsList[IDI_ED3E_MANALD].iName == "Manald Heal"
	    && AllItemsList[IDI_ED3E_SOJ].dropRate == 0 && AllItemsList[IDI_ED3E_MANALD].dropRate == 0;

	// The two rings come out with exactly their own bonuses.
	const Item soj = Ed3eCreateD2Ring(*MyPlayer, IDI_ED3E_SOJ);
	ok = ok && soj._iMagical == ITEM_QUALITY_UNIQUE && soj._iIdentified
	    && soj._iPLMag == 20 && soj._iPLMana == 100 && soj._iPLVit == 0 && soj._iPLHP == 0;
	const Item manald = Ed3eCreateD2Ring(*MyPlayer, IDI_ED3E_MANALD);
	ok = ok && manald._iMagical == ITEM_QUALITY_UNIQUE && manald._iIdentified
	    && manald._iPLVit == 20 && manald._iPLHP == 100 && manald._iPLMag == 0 && manald._iPLMana == 0;

	// A record round trip keeps the ring and its bonuses.
	Item recreated;
	Ed3eRecreateD2Ring(*MyPlayer, recreated, IDI_ED3E_SOJ, soj._iCreateInfo, soj._iSeed, soj.dwBuff);
	ok = ok && recreated.IDidx == IDI_ED3E_SOJ && recreated._iPLMag == 20 && recreated._iPLMana == 100
	    && recreated._iUid == static_cast<int>(UITEM_ED3E_SOJ);

	LogInfo(StrCat("ed3e self-check: ", ok ? "PASS" : "FAIL",
	    " Diablo II unique rings (SoJ magic ", soj._iPLMag, " mana ", soj._iPLMana.whole(), ", Manald vitality ",
	    manald._iPLVit, " life ", manald._iPLHP.whole(), ")"));
	return ok;
}
#endif // ED3E_TEST_BUILD

} // namespace devilution
