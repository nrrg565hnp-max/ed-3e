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
 * @brief Where the rolled resistance of a crafted item is stored: the low seven bits of the item's
 * create info. That field is unused for crafted items (they have no affix level and RecreateItem()
 * dispatches them by item index before looking at it), and unlike dwBuff it cannot collide with the
 * socket/rune-word bookkeeping.
 */
constexpr uint16_t CraftedValueMask = 0x7F;

/**
 * @brief The obsolete dwBuff location (bits 25..31) used by builds before the create-info move.
 *
 * Kept only so a save written by one of those builds can be migrated on load.
 */
constexpr uint32_t LegacyCraftedValueShift = 25;

constexpr int MinCraftedResist = 1;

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

int LoadCraftedValue(uint32_t dwBuff)
{
	return static_cast<int>((dwBuff >> LegacyCraftedValueShift) & CraftedValueMask);
}

/** @brief Sets the resistance field(s) of the item and returns the value that was stored. */
int ApplyCraftedResistance(Item &item, CraftedResistance resistance, int resist, int maxResist)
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
	return value;
}

int MaxCraftedResist(_item_indexes idx)
{
	return idx == IDI_ED3E_CRAFTED_AMULET ? CraftedAmuletMaxResist : CraftedRingMaxResist;
}

/** @brief The resistance currently set on the item's stat fields, or 0 when none is set. */
int CraftedResistFromFields(const Item &item)
{
	switch (ResistanceForIndex(item.IDidx)) {
	case CraftedResistance::All:
	case CraftedResistance::Fire:
		return item._iPLFR;
	case CraftedResistance::Lightning:
		return item._iPLLR;
	case CraftedResistance::Magic:
		return item._iPLMR;
	}
	return 0;
}

Item CreateCraftedItem(_item_indexes idx, CraftedResistance resistance, int resist, int maxResist)
{
	Item item;
	InitializeItem(item, idx);
	item._iSeed = AdvanceRndSeed();
	item._iMagical = ITEM_QUALITY_CRAFTED;
	item._iCreateInfo = static_cast<uint16_t>(ApplyCraftedResistance(item, resistance, resist, maxResist));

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
	return level >= maxLevel ? 100 : 0;
}

int Ed3eRollCraftedResist(int level, int maxResist)
{
	// The best roll is a maximum level reward only: below it the value is uniformly chosen from
	// 1..maxResist-1, so a partial hero can never carry a fully rolled piece.
	if (Ed3eCraftedBestChancePercent(level) >= 100)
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
	item._iMagical = ITEM_QUALITY_CRAFTED;
	item.dwBuff = dwBuff;

	// The create info carries the resist now. Older saves only have it in the dwBuff bits, so fall
	// back to them once and migrate the item to the create info on the way out.
	int resist = static_cast<int>(icreateinfo & CraftedValueMask);
	if (resist < MinCraftedResist)
		resist = LoadCraftedValue(dwBuff);
	const int value = ApplyCraftedResistance(item, ResistanceForIndex(idx), resist, MaxCraftedResist(idx));
	item._iCreateInfo = static_cast<uint16_t>(value);
	item.dwBuff &= ~(static_cast<uint32_t>(CraftedValueMask) << LegacyCraftedValueShift);

	SetupItem(item);
	item._iIdentified = true;
}

void Ed3eMigrateCraftedItem(Item &item)
{
	if (!Ed3eIsCraftedItemIndex(item.IDidx))
		return;

	// Whatever happens, the obsolete dwBuff value must not survive: it overlaps the rune-word bits.
	const int legacyResist = LoadCraftedValue(item.dwBuff);
	item.dwBuff &= ~(static_cast<uint32_t>(CraftedValueMask) << LegacyCraftedValueShift);

	if ((item._iCreateInfo & CraftedValueMask) >= MinCraftedResist)
		return;

	int resist = CraftedResistFromFields(item);
	if (resist < MinCraftedResist)
		resist = legacyResist;
	const int value = ApplyCraftedResistance(item, ResistanceForIndex(item.IDidx), resist, MaxCraftedResist(item.IDidx));
	item._iCreateInfo = static_cast<uint16_t>(value);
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
