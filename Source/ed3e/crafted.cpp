/**
 * @file crafted.cpp
 *
 * ed-3e crafted (手工) equipment, see crafted.hpp.
 */
#include "ed3e/crafted.hpp"

#include <algorithm>
#include <cstdint>

#include "engine/random.hpp"
#include "tables/itemdat.h"
#include "tables/playerdat.hpp"
#include "utils/format.hpp"
#include "utils/language.h"

namespace devilution {
namespace {

/**
 * @brief Where the rolled resistance of a crafted item is remembered in its dwBuff.
 *
 * The socket bookkeeping uses bits 5 to 24 (see sockets.cpp), so the five bits above it are free.
 * The value is 1..30 here; 0 means "no crafted value stored".
 */
constexpr uint32_t CraftedValueShift = 25;
constexpr uint32_t CraftedValueMask = 0x1F;

constexpr int MinCraftedResist = 1;
constexpr int MaxCraftedResist = 30;
/** @brief The best roll never happens more often than this, not even at the maximum level. */
constexpr int MaxBestChancePercent = 60;

void StoreCraftedValue(Item &item, int resist)
{
	item.dwBuff &= ~(CraftedValueMask << CraftedValueShift);
	item.dwBuff |= (static_cast<uint32_t>(resist) & CraftedValueMask) << CraftedValueShift;
}

int LoadCraftedValue(uint32_t dwBuff)
{
	return static_cast<int>((dwBuff >> CraftedValueShift) & CraftedValueMask);
}

} // namespace

bool Ed3eIsCraftedItem(const Item &item)
{
	return item._iMagical == ITEM_QUALITY_CRAFTED;
}

int Ed3eCraftedBestChancePercent(int level)
{
	const int maxLevel = std::max(1, static_cast<int>(GetMaximumCharacterLevel()));
	const int clamped = std::clamp(level, 1, maxLevel);
	return MaxBestChancePercent * clamped / maxLevel;
}

int Ed3eRollCraftedResist(int level)
{
	if (GenerateRnd(100) < Ed3eCraftedBestChancePercent(level))
		return MaxCraftedResist;
	return MinCraftedResist + GenerateRnd(MaxCraftedResist - MinCraftedResist);
}

Item Ed3eCreateCraftedAmulet(int resist)
{
	Item item;
	InitializeItem(item, IDI_ED3E_CRAFTED_AMULET);
	item._iSeed = AdvanceRndSeed();
	item._iCreateInfo = 0;
	item._iMagical = ITEM_QUALITY_CRAFTED;

	const int value = std::clamp(resist, MinCraftedResist, MaxCraftedResist);
	item._iPLFR = static_cast<int16_t>(value);
	item._iPLLR = static_cast<int16_t>(value);
	item._iPLMR = static_cast<int16_t>(value);
	StoreCraftedValue(item, value);

	// SetupItem() rolls the sockets (crafted gear never gets any) and records the socket count in
	// dwBuff; it clears the identified flag, which a craft immediately earns back.
	SetupItem(item);
	item._iIdentified = true;
	return item;
}

void Ed3eRecreateCraftedItem(Item &item, _item_indexes idx, uint32_t icreateinfo, uint32_t iseed, uint32_t dwBuff)
{
	item = {};
	InitializeItem(item, idx);
	item._iSeed = iseed;
	item._iCreateInfo = static_cast<uint16_t>(icreateinfo);
	item._iMagical = ITEM_QUALITY_CRAFTED;

	const int value = std::clamp(LoadCraftedValue(dwBuff), MinCraftedResist, MaxCraftedResist);
	item._iPLFR = static_cast<int16_t>(value);
	item._iPLLR = static_cast<int16_t>(value);
	item._iPLMR = static_cast<int16_t>(value);
	item.dwBuff = dwBuff;
	StoreCraftedValue(item, value);

	SetupItem(item);
	item._iIdentified = true;
}

std::string Ed3eCraftedBonusLine(const Item &item)
{
	if (!Ed3eIsCraftedItem(item))
		return {};
	const int resist = item._iPLFR;
	if (resist <= 0)
		return {};
	return FormatRuntime(_("+{:d}% To all Resistances"), resist);
}

} // namespace devilution
