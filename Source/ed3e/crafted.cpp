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
 * The socket bookkeeping uses bits 5 to 24 (see sockets.cpp), so the seven bits above it are free.
 * The value is 1..75 here; 0 means "no crafted value stored".
 */
constexpr uint32_t CraftedValueShift = 25;
constexpr uint32_t CraftedValueMask = 0x7F;

constexpr int MinCraftedResist = 1;
/** @brief The best roll never happens more often than this, not even at the maximum level. */
constexpr int MaxBestChancePercent = 60;

/** @brief Which of the three resistances a crafted item grants (all of them for the amulet). */
enum class CraftedResistance {
	All,
	Fire,
	Lightning,
	Magic,
};

CraftedResistance ResistanceForIndex(_item_indexes idx)
{
	switch (idx) {
	case IDI_ED3E_CRAFTED_RING_FIRE:
		return CraftedResistance::Fire;
	case IDI_ED3E_CRAFTED_RING_LIGHTNING:
		return CraftedResistance::Lightning;
	case IDI_ED3E_CRAFTED_RING_MAGIC:
		return CraftedResistance::Magic;
	default:
		return CraftedResistance::All;
	}
}

void StoreCraftedValue(Item &item, int resist)
{
	item.dwBuff &= ~(CraftedValueMask << CraftedValueShift);
	item.dwBuff |= (static_cast<uint32_t>(resist) & CraftedValueMask) << CraftedValueShift;
}

int LoadCraftedValue(uint32_t dwBuff)
{
	return static_cast<int>((dwBuff >> CraftedValueShift) & CraftedValueMask);
}

/** @brief Sets the resistance field(s) of the item and remembers the value for the hero record. */
void ApplyCraftedResistance(Item &item, CraftedResistance resistance, int resist, int maxResist)
{
	const int value = std::clamp(resist, MinCraftedResist, maxResist);
	item._iPLFR = 0;
	item._iPLLR = 0;
	item._iPLMR = 0;
	switch (resistance) {
	case CraftedResistance::All:
		item._iPLFR = static_cast<int16_t>(value);
		item._iPLLR = static_cast<int16_t>(value);
		item._iPLMR = static_cast<int16_t>(value);
		break;
	case CraftedResistance::Fire:
		item._iPLFR = static_cast<int16_t>(value);
		break;
	case CraftedResistance::Lightning:
		item._iPLLR = static_cast<int16_t>(value);
		break;
	case CraftedResistance::Magic:
		item._iPLMR = static_cast<int16_t>(value);
		break;
	}
	StoreCraftedValue(item, value);
}

Item CreateCraftedItem(_item_indexes idx, CraftedResistance resistance, int resist, int maxResist)
{
	Item item;
	InitializeItem(item, idx);
	item._iSeed = AdvanceRndSeed();
	item._iCreateInfo = 0;
	item._iMagical = ITEM_QUALITY_CRAFTED;
	ApplyCraftedResistance(item, resistance, resist, maxResist);

	// SetupItem() rolls the sockets (crafted gear never gets any) and records the socket count in
	// dwBuff; it clears the identified flag, which a craft immediately earns back.
	SetupItem(item);
	item._iIdentified = true;
	return item;
}

} // namespace

bool Ed3eIsCraftedItem(const Item &item)
{
	return item._iMagical == ITEM_QUALITY_CRAFTED;
}

bool Ed3eIsCraftedItemIndex(_item_indexes idx)
{
	return idx == IDI_ED3E_CRAFTED_AMULET || idx == IDI_ED3E_CRAFTED_RING_FIRE
	    || idx == IDI_ED3E_CRAFTED_RING_LIGHTNING || idx == IDI_ED3E_CRAFTED_RING_MAGIC;
}

int Ed3eCraftedBestChancePercent(int level)
{
	const int maxLevel = std::max(1, static_cast<int>(GetMaximumCharacterLevel()));
	const int clamped = std::clamp(level, 1, maxLevel);
	return MaxBestChancePercent * clamped / maxLevel;
}

int Ed3eRollCraftedResist(int level, int maxResist)
{
	if (GenerateRnd(100) < Ed3eCraftedBestChancePercent(level))
		return maxResist;
	return MinCraftedResist + GenerateRnd(maxResist - MinCraftedResist);
}

Item Ed3eCreateCraftedAmulet(int resist)
{
	return CreateCraftedItem(IDI_ED3E_CRAFTED_AMULET, CraftedResistance::All, resist, CraftedAmuletMaxResist);
}

Item Ed3eCreateCraftedRing(_item_indexes ringIndex, int resist)
{
	return CreateCraftedItem(ringIndex, ResistanceForIndex(ringIndex), resist, CraftedRingMaxResist);
}

void Ed3eRecreateCraftedItem(Item &item, _item_indexes idx, uint32_t icreateinfo, uint32_t iseed, uint32_t dwBuff)
{
	item = {};
	InitializeItem(item, idx);
	item._iSeed = iseed;
	item._iCreateInfo = static_cast<uint16_t>(icreateinfo);
	item._iMagical = ITEM_QUALITY_CRAFTED;
	item.dwBuff = dwBuff;

	const int maxResist = idx == IDI_ED3E_CRAFTED_AMULET ? CraftedAmuletMaxResist : CraftedRingMaxResist;
	ApplyCraftedResistance(item, ResistanceForIndex(idx), LoadCraftedValue(dwBuff), maxResist);

	SetupItem(item);
	item._iIdentified = true;
}

std::string Ed3eCraftedBonusLine(const Item &item)
{
	if (!Ed3eIsCraftedItem(item))
		return {};
	switch (ResistanceForIndex(item.IDidx)) {
	case CraftedResistance::All:
		return item._iPLFR > 0 ? FormatRuntime(_("+{:d}% To all Resistances"), item._iPLFR) : std::string();
	case CraftedResistance::Fire:
		return item._iPLFR > 0 ? FormatRuntime(_("+{:d}% Fire Resistance"), item._iPLFR) : std::string();
	case CraftedResistance::Lightning:
		return item._iPLLR > 0 ? FormatRuntime(_("+{:d}% Lightning Resistance"), item._iPLLR) : std::string();
	case CraftedResistance::Magic:
		return item._iPLMR > 0 ? FormatRuntime(_("+{:d}% Magic Resistance"), item._iPLMR) : std::string();
	}
	return {};
}

} // namespace devilution
