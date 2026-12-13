/**
 * @file sockets.cpp
 *
 * ed-3e socketed items.
 *
 * A third of the normal (white) swords, axes, maces, staves, bows, shields and armour pieces carry
 * one to three sockets, helmets one or two. A gem can be pushed into a socket; its bonus is added to
 * the item's own bonuses, exactly like a prefix would be, so the whole stat system keeps working
 * unchanged.
 *
 * Which sockets an item has follows from the item seed (so a save reload rebuilds the same item),
 * only the inserted gems are stored, in spare bits of the item's dwBuff.
 */
#include "ed3e/sockets.hpp"
#include "ed3e/expansion.hpp"
#include "ed3e/runes.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "engine/clx_sprite.hpp"
#include "engine/random.hpp"
#include "inv.h"
#include "items.h"
#include "panels/ui_panels.hpp"
#include "player.h"
#include "spells.h"
#include "tables/itemdat.h"
#include "utils/clx_decode.hpp"
#include "utils/format.hpp"
#include "utils/language.h"
#include "utils/str_cat.hpp"
#include "utils/utf8.hpp"

namespace devilution {

namespace {

/** Gem count per item table row: chipped ruby .. perfect skull. */
constexpr int GemKindCount = 5;
constexpr int GemTierCount = 5;
constexpr int GemCount = GemKindCount * GemTierCount;

/**
 * dwBuff layout: bits 0..4 belong to the engine, 5..6 the socket count, 7..21 the contents of the
 * three sockets and 22..24 one "that socket holds a rune" flag each. A socket holds either a gem
 * (1..25) or a rune (1..12), so the five bits carry the index of whichever one is inside.
 */
constexpr uint32_t SocketCountShift = 5;
constexpr uint32_t SocketCountMask = 0x3;
constexpr uint32_t GemShift = 7;
constexpr uint32_t GemMask = 0x1F;
constexpr uint32_t RuneFlagShift = 22;
constexpr uint32_t RuneFlagMask = 0x7;
/** Bits 25..29: 1-based rune word index (0 = no word). 18 words fit in five bits. */
constexpr uint32_t RuneWordShift = 25;
constexpr uint32_t RuneWordMask = 0x1F;

/**
 * @brief High bit of Item::_iSockGems: the socket holds a rune, the low bits are then its index + 1.
 *
 * A gem index is 1..25, so the bit is free and the in-memory field stays the single place that
 * says what is inside a socket.
 */
constexpr uint8_t SocketHoldsRune = 0x80;

/**
 * @brief Removes a "Gemmed"/"Runed" prefix from a name.
 *
 * The magic-name helper falls back to the stored _iIName in a few corner cases, and that may
 * already be prefixed; stripping keeps the name from becoming "Gemmed Gemmed ...".
 */
std::string StripSocketNamePrefix(std::string name)
{
	const std::string gemmed = FormatRuntime(_("Gemmed {:s}"), "");
	if (name.starts_with(gemmed))
		return name.substr(gemmed.size());
	const std::string runed = FormatRuntime(_("Runed {:s}"), "");
	if (name.starts_with(runed))
		return name.substr(runed.size());
	return name;
}

int GemKind(int gemIndex)
{
	return gemIndex % GemKindCount;
}

int GemTier(int gemIndex)
{
	return gemIndex / GemKindCount;
}

/** Per tier values for one gem family, one column per equipment slot. */
struct GemFamily {
	/** Weapon: 0 none, 1 fire, 2 lightning. The damage range below is elemental. */
	int weaponElement;
	int weaponMin;
	int weaponMax;
	/** Weapon: to hit / damage percent. */
	int weaponToHit;
	int weaponDamagePercent;
	/** Weapon: damage percent against undead only (the diamond). */
	int weaponUndeadPercent;
	/** Weapon: percent life and mana steal. */
	int stealLife;
	int stealMana;
	/** Helm and armour: attribute and hit point / mana bonus. */
	int attribute;
	int life;
	int mana;
	/** Shield: armour class, resistances and (for the skull) magic. */
	int ac;
	int resistFire;
	int resistLightning;
	int resistMagic;
	int magic;
};

// The member order has to match GemFamily exactly, so a trailing zero is added everywhere and the
// per tier values are filled in by GemEffect below.
constexpr GemFamily GemFamilies[GemKindCount] = {
	// Ruby: fire damage on a weapon, life and fire resistance elsewhere
	{ .weaponElement = 1, .life = 5, .resistFire = 5 },
	// Topaz: lightning damage on a weapon, mana and lightning resistance elsewhere
	{ .weaponElement = 2, .mana = 5, .resistLightning = 5 },
	// Amethyst: to hit, strength, armour class
	{ .weaponToHit = 5, .ac = 5 },
	// Diamond: damage against undead, dexterity, magic resistance
	{ .attribute = 1, .resistMagic = 5 },
	// Skull: life and mana steal, vitality, magic
	{ .stealLife = 2, .stealMana = 1, .attribute = 1, .magic = 1 },
};

/** Per tier multiplier for the values above (the tables in the design document). */
constexpr int TierScale[GemTierCount] = { 1, 2, 3, 4, 5 };

GemFamily GemEffect(int gemIndex)
{
	GemFamily family = GemFamilies[GemKind(gemIndex)];
	const int tier = GemTier(gemIndex);
	switch (GemKind(gemIndex)) {
	case 0: // ruby: fire damage 1-2, 2-3, 3-4, 4-5, 5-6; life and fire resistance 5..25
		family.weaponMin = tier + 1;
		family.weaponMax = tier + 2;
		family.life = 5 * TierScale[tier];
		family.resistFire = 5 * TierScale[tier];
		break;
	case 1: // topaz: lightning damage 1-2, 2-3, 3-4, 4-5, 5-6; mana and lightning resistance
		family.weaponMin = tier + 1;
		family.weaponMax = tier + 2;
		family.mana = 5 * TierScale[tier];
		family.resistLightning = 5 * TierScale[tier];
		break;
	case 2: // amethyst: to hit 5/10/15/20/30; strength; armour class 5/8/13/17/25
		family.weaponToHit = (tier == 4) ? 30 : 5 * TierScale[tier];
		family.attribute = (tier == 0) ? 1 : (tier == 1 ? 3 : (tier == 2 ? 5 : (tier == 3 ? 7 : 10)));
		family.ac = (tier == 0) ? 5 : (tier == 1 ? 8 : (tier == 2 ? 13 : (tier == 3 ? 17 : 25)));
		break;
	case 3: // diamond: damage against undead; dexterity; magic resistance
		family.weaponDamagePercent = 0;
		family.weaponUndeadPercent = 20 * TierScale[tier];
		family.attribute = (tier == 0) ? 1 : (tier == 1 ? 3 : (tier == 2 ? 5 : (tier == 3 ? 7 : 10)));
		family.resistMagic = 5 * TierScale[tier];
		break;
	default: // skull: life and mana steal; vitality; magic
		family.stealLife = (tier < 2) ? 2 : (tier < 4 ? 3 : 4);
		family.stealMana = (tier == 0) ? 1 : (tier < 3 ? 2 : 3);
		family.attribute = (tier == 0) ? 1 : (tier == 1 ? 3 : (tier == 2 ? 5 : (tier == 3 ? 7 : 10)));
		family.magic = (tier == 0) ? 1 : (tier == 1 ? 3 : (tier == 2 ? 5 : (tier == 3 ? 7 : 10)));
		break;
	}
	return family;
}

bool IsWeaponType(ItemType type)
{
	return IsAnyOf(type, ItemType::Sword, ItemType::Axe, ItemType::Mace, ItemType::Staff, ItemType::Bow);
}

bool IsArmourType(ItemType type)
{
	return IsAnyOf(type, ItemType::Helm, ItemType::LightArmor, ItemType::MediumArmor, ItemType::HeavyArmor);
}

} // namespace

bool Ed3eIsSocketable(const Item &item)
{
	if (item.isEmpty() || item._itype == ItemType::Gold)
		return false;
	return IsWeaponType(item._itype) || item._itype == ItemType::Shield || IsArmourType(item._itype);
}

bool Ed3eIsWeaponItem(const Item &item)
{
	return IsWeaponType(item._itype);
}

int Ed3eSocketCount(const Item &item)
{
	// ed-3e: the single place that decides whether an item has sockets. Anything that is not gear
	// never has any, whatever the field happens to hold - a gem showed the socket holes on its own
	// icon and the " (Sockets)" marker because the drawing and tooltip code read the raw field.
	if (!Ed3eIsSocketable(item))
		return 0;
	return item._iSockets;
}

bool Ed3eHasGems(const Item &item)
{
	for (int i = 0; i < Ed3eSocketCount(item); i++) {
		if (item._iSockGems[i] != 0 && (item._iSockGems[i] & SocketHoldsRune) == 0)
			return true;
	}
	return false;
}

bool Ed3eHasFilledSockets(const Item &item)
{
	for (int i = 0; i < Ed3eSocketCount(item); i++) {
		if (item._iSockGems[i] != 0)
			return true;
	}
	return false;
}

bool Ed3eSocketHoldsRune(const Item &item, int socket)
{
	if (socket < 0 || socket >= Ed3eSocketCount(item))
		return false;
	return (item._iSockGems[socket] & SocketHoldsRune) != 0;
}

int Ed3eFreeSocketCount(const Item &item)
{
	int free = 0;
	for (int i = 0; i < Ed3eSocketCount(item); i++) {
		if (item._iSockGems[i] == 0)
			free++;
	}
	return free;
}

int Ed3eSocketGem(const Item &item, int socket)
{
	if (socket < 0 || socket >= Ed3eSocketCount(item))
		return -1;
	const uint8_t value = item._iSockGems[socket];
	if (value == 0 || (value & SocketHoldsRune) != 0)
		return -1;
	return value - 1;
}

int Ed3eSocketRune(const Item &item, int socket)
{
	if (!Ed3eSocketHoldsRune(item, socket))
		return -1;
	const int runeIndex = static_cast<int>(static_cast<uint8_t>(item._iSockGems[socket] & static_cast<uint8_t>(~SocketHoldsRune))) - 1;
	if (runeIndex < 0 || runeIndex >= RuneCount)
		return -1;
	return runeIndex;
}

int Ed3eRuneWordIndex(const Item &item)
{
	const int word = static_cast<int>((item.dwBuff >> RuneWordShift) & RuneWordMask);
	return (word >= 1 && word <= RuneWordCount) ? word : 0;
}

void Ed3eStoreRuneWordIndex(Item &item, int wordIndex)
{
	item.dwBuff &= ~(RuneWordMask << RuneWordShift);
	if (wordIndex >= 1 && wordIndex <= RuneWordCount)
		item.dwBuff |= (static_cast<uint32_t>(wordIndex) & RuneWordMask) << RuneWordShift;
}

namespace {

/**
 * @brief Completes a rune word when the sockets now spell one.
 *
 * The word has to match the socket count, the item type and the insertion order (Ed3eFindRuneWord),
 * its effects are baked here and the item is renamed by Ed3eUpdateSocketName().
 */
void TryFormRuneWord(Item &item)
{
	const int word = Ed3eFindRuneWord(item);
	if (word == 0)
		return;
	// The design table's word effects already include the individual runes, so the rune bonuses are
	// taken back before the word's own values go on (the word replaces them, it does not add).
	Ed3eRevertRuneBonuses(item);
	Ed3eStoreRuneWordIndex(item, word);
	Ed3eApplyRuneWordBonus(item, word);
}

} // namespace

bool Ed3eSetSocketRune(Item &item, int socket, int runeIndex)
{
	if (socket < 0 || socket >= Ed3eSocketCount(item))
		return false;
	if (runeIndex < 0 || runeIndex >= RuneCount)
		return false;
	if (item._iSockGems[socket] != 0)
		return false;

	item._iSockGems[socket] = static_cast<uint8_t>(SocketHoldsRune | static_cast<uint8_t>(runeIndex + 1));
	item.dwBuff = Ed3eSaveSockets(item, item.dwBuff);
	Ed3eApplyRuneBonus(item, runeIndex);
	TryFormRuneWord(item);
	item._iFlags |= ItemSpecialEffect::SocketBonusApplied;
	Ed3eUpdateSocketName(item);
	return true;
}

uint16_t Ed3eGemItemIndex(int gemIndex)
{
	return static_cast<uint16_t>(IDI_GEM_CHIPPED_RUBY) + static_cast<uint16_t>(gemIndex);
}

void Ed3eRollSockets(Item &item)
{
	item._iSockets = 0;
	std::memset(item._iSockGems, 0, sizeof(item._iSockGems));

	// ed-3e: sockets are expansion content. A classic hero gets no socketed items, neither from
	// drops nor from a merchant (both are generated here).
	if (!Ed3eHeroIsExpansion())
		return;

	if (!Ed3eIsSocketable(item) || item._iMagical != ITEM_QUALITY_NORMAL)
		return;

	// Deterministic hash of the item seed: the same save reload must give the same item.
	uint32_t h = item._iSeed * 2654435761u;
	h ^= h >> 15;
	h *= 0x9E3779B1u;
	h ^= h >> 13;

	if (h % 3 != 0) // one white item in three gets sockets
		return;
	h /= 3;

	if (item._itype == ItemType::Helm) {
		item._iSockets = static_cast<uint8_t>((h % 3 == 0) ? 2 : 1); // 2/3 one, 1/3 two
		return;
	}
	const uint32_t roll = h % 6; // 3/6 one, 2/6 two, 1/6 three
	item._iSockets = static_cast<uint8_t>(roll < 3 ? 1 : (roll < 5 ? 2 : 3));
}

void Ed3eStoreSocketCount(Item &item)
{
	item.dwBuff = Ed3eSaveSockets(item, item.dwBuff);
}

bool Ed3eAddSocket(Item &item)
{
	// ed-3e: this is the only way a magic or unique item ever gets a socket - drops and merchants
	// roll sockets on normal (white) gear only - and it gives exactly one. White gear is refused
	// here as well, so a plain item can never be socketed by crafting, and an item that already
	// carries a socket (crafted earlier, or rolled for a white one) is refused too.
	if (item._iMagical != ITEM_QUALITY_MAGIC && item._iMagical != ITEM_QUALITY_UNIQUE)
		return false;
	if (!Ed3eIsSocketable(item) || Ed3eSocketCount(item) != 0)
		return false;

	item._iSockets = 1;
	Ed3eStoreSocketCount(item);
	Ed3eApplySocketBonuses(item);
	Ed3eUpdateSocketName(item);
	return true;
}

void Ed3eLoadSockets(Item &item, uint32_t dwBuff)
{
	// ed-3e: dwBuff carries unrelated flag bits as well, and some load paths call this before the
	// item type is known. Start from a clean slate and only ever keep sockets on an item that can
	// carry them - a gem must never come back with sockets, which would let it be gemmed itself.
	item._iSockets = 0;
	item._iSockGems[0] = 0;
	item._iSockGems[1] = 0;
	item._iSockGems[2] = 0;

	// The count is rolled from the item seed, but not every recreation path runs SetupItem(), so
	// the saved value wins when the item can carry sockets. Magic and unique items get their
	// sockets from the crafting formula, white ones from the seed roll.
	if (Ed3eIsSocketable(item)) {
		const int stored = static_cast<int>((dwBuff >> SocketCountShift) & SocketCountMask);
		if (stored > 0 && stored <= 3)
			item._iSockets = static_cast<uint8_t>(stored);
	}

	item._iSockGems[0] = static_cast<uint8_t>((dwBuff >> GemShift) & GemMask);
	item._iSockGems[1] = static_cast<uint8_t>((dwBuff >> (GemShift + 5)) & GemMask);
	item._iSockGems[2] = static_cast<uint8_t>((dwBuff >> (GemShift + 10)) & GemMask);

	// Only keep the contents the item can actually hold. A socket holds either a gem (1..25) or a
	// rune (1..12); the per socket flag in bits 22..24 says which of the two.
	for (int i = 0; i < 3; i++) {
		const int value = item._iSockGems[i];
		const bool holdsRune = ((dwBuff >> (RuneFlagShift + i)) & 1U) != 0;
		const int limit = holdsRune ? RuneCount : GemCount;
		if (i >= item._iSockets || value < 1 || value > limit) {
			item._iSockGems[i] = 0;
			continue;
		}
		if (holdsRune)
			item._iSockGems[i] = static_cast<uint8_t>(value | SocketHoldsRune);
	}

	// ed-3e: before the exact steal shares existed, gem steal was expressed with the engine's fixed
	// flags (3% / 5% / random). A normal quality socketed item can only have got those from a gem,
	// so drop them: the share is applied from the gem values now and keeping both would double it.
	if (item._iMagical == ITEM_QUALITY_NORMAL) {
		item._iFlags = static_cast<ItemSpecialEffect>(std::to_underlying(item._iFlags)
		    & ~std::to_underlying(ItemSpecialEffect::StealLife3 | ItemSpecialEffect::StealLife5
		        | ItemSpecialEffect::RandomStealLife | ItemSpecialEffect::StealMana3 | ItemSpecialEffect::StealMana5));
	}

	// Keep the item's own copy in sync, so every save path picks the state up.
	item.dwBuff = Ed3eSaveSockets(item, dwBuff);
	// ed-3e: the rune word is derived from the sockets, so it is recovered here too - a save
	// written before the word was stored (or whose spare bits were lost) still names the item.
	Ed3eStoreRuneWordIndex(item, Ed3eFindRuneWord(item));
	Ed3eUpdateSocketName(item);
	// The bonuses are baked into the saved stat fields, so they must not be applied here - the
	// paths that rebuild an item from its seed call Ed3eApplySocketBonuses() themselves.
}

uint32_t Ed3eSaveSockets(const Item &item, uint32_t dwBuff)
{
	dwBuff &= ~((SocketCountMask << SocketCountShift) | (GemMask << GemShift) | (GemMask << (GemShift + 5)) | (GemMask << (GemShift + 10))
	    | (RuneFlagMask << RuneFlagShift));
	dwBuff |= (static_cast<uint32_t>(item._iSockets) & SocketCountMask) << SocketCountShift;
	for (int i = 0; i < 3; i++) {
		const uint8_t value = item._iSockGems[i];
		const bool holdsRune = (value & SocketHoldsRune) != 0;
		dwBuff |= (static_cast<uint32_t>(value & GemMask)) << (GemShift + 5 * i);
		if (holdsRune)
			dwBuff |= 1U << (RuneFlagShift + i);
	}
	return dwBuff;
}

int Ed3eSocketLifeStealPercent(const Item &item)
{
	if (!IsWeaponType(item._itype))
		return 0;
	// A completed word replaces the runes it is made of, so only its own share counts.
	if (const int word = Ed3eRuneWordIndex(item); word != 0)
		return Ed3eRuneWordBonus(word).stealLifePercent;
	int percent = 0;
	for (int socket = 0; socket < Ed3eSocketCount(item); socket++) {
		const int runeIndex = Ed3eSocketRune(item, socket);
		if (runeIndex >= 0)
			percent += Ed3eRuneWeaponBonus(runeIndex).stealLifePercent;
		const int gemIndex = Ed3eSocketGem(item, socket);
		if (gemIndex < 0 || GemKind(gemIndex) != 4) // skull
			continue;
		percent += GemEffect(gemIndex).stealLife;
	}
	return percent;
}

int Ed3eSocketManaStealPercent(const Item &item)
{
	if (!IsWeaponType(item._itype))
		return 0;
	if (const int word = Ed3eRuneWordIndex(item); word != 0)
		return Ed3eRuneWordBonus(word).stealManaPercent;
	int percent = 0;
	for (int socket = 0; socket < Ed3eSocketCount(item); socket++) {
		const int runeIndex = Ed3eSocketRune(item, socket);
		if (runeIndex >= 0)
			percent += Ed3eRuneWeaponBonus(runeIndex).stealManaPercent;
		const int gemIndex = Ed3eSocketGem(item, socket);
		if (gemIndex < 0 || GemKind(gemIndex) != 4) // skull
			continue;
		percent += GemEffect(gemIndex).stealMana;
	}
	return percent;
}

int Ed3eSocketDemonDamagePercent(const Item &item)
{
	if (!IsWeaponType(item._itype))
		return 0;
	const int word = Ed3eRuneWordIndex(item);
	if (word == 0)
		return 0;
	return Ed3eRuneWordBonus(word).demonDamagePercent;
}

int Ed3eSocketUndeadDamagePercent(const Item &item)
{
	// ed-3e: this is the weapon column of the gem table. A diamond in a helm, an armour or a shield
	// gives dexterity or magic resistance there, so it must not add undead damage as well - with
	// three of them socketed that was up to +300% that no tooltip ever mentioned.
	if (!IsWeaponType(item._itype))
		return 0;

	int percent = 0;
	if (const int word = Ed3eRuneWordIndex(item); word != 0)
		return Ed3eRuneWordBonus(word).undeadDamagePercent;
	for (int socket = 0; socket < Ed3eSocketCount(item); socket++) {
		const int runeIndex = Ed3eSocketRune(item, socket);
		if (runeIndex >= 0)
			percent += Ed3eRuneWeaponBonus(runeIndex).undeadDamagePercent;
		const int gemIndex = Ed3eSocketGem(item, socket);
		if (gemIndex < 0)
			continue;
		if (GemKind(gemIndex) != 3) // diamond
			continue;
		percent += GemEffect(gemIndex).weaponUndeadPercent;
	}
	return percent;
}

namespace {

/**
 * @brief Bakes one gem's bonus into the item's own stat fields.
 *
 * Those fields are part of the saved item record, so this has to run exactly once per gem -
 * see ItemSpecialEffect::SocketBonusApplied.
 */
void ApplyOneGemBonus(Item &item, int gemIndex)
{
	const GemFamily gem = GemEffect(gemIndex);

	if (IsWeaponType(item._itype)) {
		// ed-3e: ruby and topaz are real elemental damage, not flat physical damage. Both flags
		// can be set at once, so a weapon with a ruby and a topaz deals both.
		if (gem.weaponElement == 1) {
			item._iFMinDam += static_cast<int16_t>(gem.weaponMin);
			item._iFMaxDam += static_cast<int16_t>(gem.weaponMax);
			item._iFlags |= ItemSpecialEffect::FireDamage;
		} else if (gem.weaponElement == 2) {
			item._iLMinDam += static_cast<int16_t>(gem.weaponMin);
			item._iLMaxDam += static_cast<int16_t>(gem.weaponMax);
			item._iFlags |= ItemSpecialEffect::LightningDamage;
		}
		item._iPLToHit += gem.weaponToHit;
		item._iPLDamMod += gem.weaponDamagePercent;
		// ed-3e: the steal share is not stored as an engine flag - those only come in 3% and 5%
		// plus a random variant. Player::_pILifeSteal / _pIManaSteal carry the exact gem values.
		return;
	}

	if (IsArmourType(item._itype)) {
		switch (GemKind(gemIndex)) {
		case 0: // ruby: life
			item._iPLHP += Fixed10_6::fromInt(gem.life);
			break;
		case 1: // topaz: mana
			item._iPLMana += Fixed10_6::fromInt(gem.mana);
			break;
		case 2: // amethyst: strength
			item._iPLStr = static_cast<int16_t>(item._iPLStr + gem.attribute);
			break;
		case 3: // diamond: dexterity
			item._iPLDex = static_cast<int16_t>(item._iPLDex + gem.attribute);
			break;
		default: // skull: vitality
			item._iPLVit = static_cast<int16_t>(item._iPLVit + gem.attribute);
			break;
		}
		return;
	}

	if (item._itype == ItemType::Shield) {
		item._iPLAC = static_cast<int16_t>(item._iPLAC + gem.ac);
		item._iPLFR = static_cast<int16_t>(item._iPLFR + gem.resistFire);
		item._iPLLR = static_cast<int16_t>(item._iPLLR + gem.resistLightning);
		item._iPLMR = static_cast<int16_t>(item._iPLMR + gem.resistMagic);
		item._iPLMag = static_cast<int16_t>(item._iPLMag + gem.magic);
	}
}

} // namespace

void Ed3eApplySocketBonuses(Item &item)
{
	if (Ed3eSocketCount(item) == 0)
		return;
	// ed-3e: the bonus is baked into saved fields, so applying it twice multiplies it - which is
	// what used to happen on every load and on every further gem. The spare effect bit records
	// that the gems currently in the item are already accounted for.
	if (HasAnyOf(item._iFlags, ItemSpecialEffect::SocketBonusApplied))
		return;

	// ed-3e: a completed rune word replaces the individual runes (its table entry already includes
	// them), so only the word is baked - never the runes and the word together.
	if (const int word = Ed3eRuneWordIndex(item); word != 0) {
		Ed3eApplyRuneWordBonus(item, word);
		item._iFlags |= ItemSpecialEffect::SocketBonusApplied;
		return;
	}

	for (int socket = 0; socket < Ed3eSocketCount(item); socket++) {
		const int runeIndex = Ed3eSocketRune(item, socket);
		if (runeIndex >= 0)
			Ed3eApplyRuneBonus(item, runeIndex);
		const int gemIndex = Ed3eSocketGem(item, socket);
		if (gemIndex >= 0)
			ApplyOneGemBonus(item, gemIndex);
	}
	item._iFlags |= ItemSpecialEffect::SocketBonusApplied;
}

void Ed3eUpdateSocketName(Item &item)
{
	if (Ed3eSocketCount(item) == 0)
		return;

	// ed-3e: a finished rune word names the item after itself, exactly like the design table asks.
	if (const int word = Ed3eRuneWordIndex(item); word != 0) {
		CopyUtf8(item._iIName, Ed3eRuneWordName(word), ItemNameLength);
		item._iIdentified = true;
		return;
	}

	bool hasGem = false;
	bool hasRune = false;
	for (int i = 0; i < Ed3eSocketCount(item); i++) {
		if (item._iSockGems[i] == 0)
			continue;
		if (Ed3eSocketHoldsRune(item, i))
			hasRune = true;
		else
			hasGem = true;
	}
	if (!hasGem && !hasRune)
		return;

	// ed-3e: a rune changes the name the same way a gem does, only with its own wording. The base
	// name is rebuilt from the item's magic/unique data, so a magic or unique item keeps its affix
	// name instead of being reduced to the bare base item name.
	const std::string baseName = StripSocketNamePrefix(GetItemBaseDisplayName(item));
	if (hasRune)
		CopyUtf8(item._iIName, FormatRuntime(_("Runed {:s}"), baseName), ItemNameLength);
	else
		CopyUtf8(item._iIName, FormatRuntime(_("Gemmed {:s}"), baseName), ItemNameLength);
	item._iIdentified = true;
}

bool Ed3eTryInsertSocketContent(Player &player, Item &target)
{
	if (&player != MyPlayer || player.HoldItem.isEmpty())
		return false;
	if (!IsEd3eGemItem(player.HoldItem) && !Ed3eIsRuneItem(player.HoldItem))
		return false;
	if (target.isEmpty() || target.IDidx == IDI_GOLD)
		return false;
	// ed-3e: only gear can hold a gem or a rune, never another one of them. The quality does not
	// matter: a white item rolls its sockets from the seed, a magic or unique one gets the single
	// socket of the crafting formula.
	if (!Ed3eIsSocketable(target) || Ed3eSocketCount(target) == 0)
		return false;

	int freeSocket = -1;
	for (int i = 0; i < Ed3eSocketCount(target); i++) {
		if (target._iSockGems[i] == 0) {
			freeSocket = i;
			break;
		}
	}
	if (freeSocket < 0)
		return false;

	// The two item ranges (gems, runes) do not overlap, so the item kind decides the column of
	// the effect table and the value that goes into the socket.
	const bool holdsRune = Ed3eIsRuneItem(player.HoldItem);
	const int contentIndex = holdsRune
	    ? Ed3eRuneIndex(player.HoldItem)
	    : static_cast<int>(player.HoldItem.IDidx) - static_cast<int>(IDI_GEM_CHIPPED_RUBY);
	if (contentIndex < 0 || contentIndex >= (holdsRune ? RuneCount : GemCount))
		return false;

	if (holdsRune)
		target._iSockGems[freeSocket] = static_cast<uint8_t>(SocketHoldsRune | static_cast<uint8_t>(contentIndex + 1));
	else
		target._iSockGems[freeSocket] = static_cast<uint8_t>(contentIndex + 1);
	target.dwBuff = Ed3eSaveSockets(target, target.dwBuff);
	target._iIdentified = true;
	// ed-3e: only the piece that was just inserted is new, the earlier ones are already baked in.
	if (holdsRune)
		Ed3eApplyRuneBonus(target, contentIndex);
	else
		ApplyOneGemBonus(target, contentIndex);
	// ed-3e: once the last socket is filled the runes may spell a rune word. It has to match the
	// socket count, the item type and the insertion order (see Ed3eFindRuneWord()).
	if (holdsRune)
		TryFormRuneWord(target);
	// The name is updated last: a finished word renames the item to the word's name.
	Ed3eUpdateSocketName(target);
	target._iFlags |= ItemSpecialEffect::SocketBonusApplied;
	player.HoldItem.clear();
	NewCursor(CURSOR_HAND);
	CalcPlrInv(player, true);
	PlaySFX(ItemInvSnds[ItemCAnimTbl[target._iCurs]]);
	return true;
}

void Ed3eDrawSockets(const Surface &out, Point position, ClxSprite sprite, const Item &item)
{
	if (Ed3eSocketCount(item) == 0)
		return;

	// Inventory sprites are drawn with `position` as their bottom left corner, so the drawn area
	// spans [position.y - height + 1, position.y]. The holes sit in the middle of that area, in a
	// column from top to bottom.
	const int centreX = position.x + sprite.width() / 2;
	const int centreY = position.y - sprite.height() / 2;

	constexpr int DotSize = 8;
	constexpr int Spacing = 10;
	const int socketCount = Ed3eSocketCount(item);
	const int totalHeight = socketCount * Spacing - (Spacing - DotSize);
	int y = centreY - totalHeight / 2;
	const int x = centreX - DotSize / 2;

	for (int i = 0; i < socketCount; i++, y += Spacing) {
		const uint8_t color = item._iSockGems[i] == 0 ? 0 : PAL16_GRAY + 10;
		for (int dy = 0; dy < DotSize; dy++) {
			for (int dx = 0; dx < DotSize; dx++)
				out.SetPixel({ x + dx, y + dy }, color);
		}
	}
}

std::string Ed3eItemNameWithSockets(const Item &item)
{
	if (Ed3eSocketCount(item) == 0)
		return std::string { item.getName().str() };
	return StrCat(item.getName().str(), _(" (Sockets)"));
}

namespace {

/** @brief Appends the tooltip lines of one rune, already resolved for the item's column. */
void AppendRuneLines(std::string &text, const RuneBonus &bonus, bool canHoldCharges)
{
	// The engine expresses the light radius in tenths of a percent ("+20% light radius" for a
	// +2 radius), so the table value is scaled the same way here and the base translations are used.
	if (bonus.lightRadius > 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d}% light radius"), 10 * bonus.lightRadius));
	else if (bonus.lightRadius < 0)
		text = StrCat(text, "\n", FormatRuntime(_("-{:d}% light radius"), -10 * bonus.lightRadius));
	if (bonus.toHit != 0)
		text = StrCat(text, "\n", FormatRuntime(_("{:+d} To Hit"), bonus.toHit));
	if (bonus.armorClass != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Armor"), bonus.armorClass));
	if (bonus.damagePercent != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Damage"), bonus.damagePercent));
	if (bonus.undeadDamagePercent != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Damage vs undead"), bonus.undeadDamagePercent));
	if (bonus.demonDamagePercent != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Damage vs demons"), bonus.demonDamagePercent));
	if (bonus.damageTaken != 0)
		text = StrCat(text, "\n", FormatRuntime(_("{:+d} damage from enemies"), bonus.damageTaken));
	if (bonus.durability != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Durability"), bonus.durability));
	if (bonus.lightningMin != 0 || bonus.lightningMax != 0)
		text = StrCat(text, "\n", FormatRuntime(_("Lightning hit damage: {:d}-{:d}"), bonus.lightningMin, bonus.lightningMax));
	// ed-3e: the Ren rune only does something on an item that already carries a spell.
	if (bonus.charges != 0 && canHoldCharges)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Spell Charges"), bonus.charges));
	if (bonus.spellLevels != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Spell Levels"), bonus.spellLevels));
	if (bonus.stealLifePercent != 0)
		text = StrCat(text, "\n", FormatRuntime(_("steals {:d}% of the damage as life"), bonus.stealLifePercent));
	if (bonus.stealManaPercent != 0)
		text = StrCat(text, "\n", FormatRuntime(_("steals {:d}% of the damage as mana"), bonus.stealManaPercent));
	if (bonus.life != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Life"), bonus.life));
	if (bonus.mana != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Mana"), bonus.mana));
	if (bonus.strength != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Strength"), bonus.strength));
	if (bonus.dexterity != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Dexterity"), bonus.dexterity));
	if (bonus.magic != 0)
		text = StrCat(text, "\n", FormatRuntime(_("{:+d} Magic"), bonus.magic));
	if (bonus.vitality != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d} Vitality"), bonus.vitality));
	if (bonus.allAttributes != 0)
		text = StrCat(text, "\n", FormatRuntime(_("{:+d} to all attributes"), bonus.allAttributes));
	if (bonus.allResist != 0)
		text = StrCat(text, "\n", FormatRuntime(_("+{:d}% To all Resistances"), bonus.allResist));
	if (bonus.indestructible)
		text = StrCat(text, "\n", _("indestructible"));

	const ItemSpecialEffect effects = static_cast<ItemSpecialEffect>(
	    std::to_underlying(bonus.weaponEffect) | std::to_underlying(bonus.otherEffect));
	if (HasAnyOf(effects, ItemSpecialEffect::Thorns))
		text = StrCat(text, "\n", _("attacker takes 1-3 damage"));
	if (HasAnyOf(effects, ItemSpecialEffect::Knockback))
		text = StrCat(text, "\n", _("knocks target back"));
	if (HasAnyOf(effects, ItemSpecialEffect::FastBlock))
		text = StrCat(text, "\n", _("fast block"));
	if (HasAnyOf(effects, ItemSpecialEffect::HalfTrapDamage))
		text = StrCat(text, "\n", _("absorbs half of trap damage"));
	if (HasAnyOf(effects, ItemSpecialEffect::QuickAttack))
		text = StrCat(text, "\n", _("quick attack"));
	else if (HasAnyOf(effects, ItemSpecialEffect::FastAttack))
		text = StrCat(text, "\n", _("fast attack"));
	else if (HasAnyOf(effects, ItemSpecialEffect::FasterAttack))
		text = StrCat(text, "\n", _("faster attack"));
	else if (HasAnyOf(effects, ItemSpecialEffect::FastestAttack))
		text = StrCat(text, "\n", _("fastest attack"));
	if (HasAnyOf(effects, ItemSpecialEffect::FastHitRecovery))
		text = StrCat(text, "\n", _("fast hit recovery"));
	else if (HasAnyOf(effects, ItemSpecialEffect::FasterHitRecovery))
		text = StrCat(text, "\n", _("faster hit recovery"));
	else if (HasAnyOf(effects, ItemSpecialEffect::FastestHitRecovery))
		text = StrCat(text, "\n", _("fastest hit recovery"));
}

} // namespace

std::string Ed3eSocketBonusLines(const Item &item)
{
	std::string text;
	if (Ed3eSocketCount(item) == 0)
		return text;

	// ed-3e: a finished rune word is shown instead of the individual runes - the word's effects are
	// what the design table lists for it, and stacking both lists made a seven line tooltip.
	if (const int word = Ed3eRuneWordIndex(item); word != 0) {
		const bool canHoldCharges = item._iMaxCharges > 0 && IsValidSpell(item._iSpell);
		AppendRuneLines(text, Ed3eRuneWordBonus(word), canHoldCharges);
		return text;
	}

	const bool weapon = IsWeaponType(item._itype);
	const bool armour = IsArmourType(item._itype);
	const bool shield = item._itype == ItemType::Shield;

	for (int socket = 0; socket < Ed3eSocketCount(item); socket++) {
		const int runeIndex = Ed3eSocketRune(item, socket);
		if (runeIndex >= 0) {
			const bool canHoldCharges = item._iMaxCharges > 0 && IsValidSpell(item._iSpell);
			AppendRuneLines(text, weapon ? Ed3eRuneWeaponBonus(runeIndex) : Ed3eRuneOtherBonus(runeIndex), canHoldCharges);
			continue;
		}
		const int gemIndex = Ed3eSocketGem(item, socket);
		if (gemIndex < 0)
			continue;
		const GemFamily gem = GemEffect(gemIndex);
		if (weapon) {
			if (gem.weaponElement == 1)
				text = StrCat(text, "\n", FormatRuntime(_("Fire hit damage: {:d}-{:d}"), gem.weaponMin, gem.weaponMax));
			else if (gem.weaponElement == 2)
				text = StrCat(text, "\n", FormatRuntime(_("Lightning hit damage: {:d}-{:d}"), gem.weaponMin, gem.weaponMax));
			if (gem.weaponToHit > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} To Hit"), gem.weaponToHit));
			if (gem.weaponDamagePercent > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Damage"), gem.weaponDamagePercent));
			if (gem.weaponUndeadPercent > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Damage vs undead"), gem.weaponUndeadPercent));
			// The percentages are a share of the damage that the hit dealt, not a chance - the
			// engine computes skdam = percent * dam / 100. Its flags only come in 3% and 5% plus a
			// random variant (0 .. 1/8 of the damage), so the tooltip names the value that applies.
			if (gem.stealLife > 0)
				text = StrCat(text, "\n", FormatRuntime(_("steals {:d}% of the damage as life"), gem.stealLife));
			if (gem.stealMana > 0)
				text = StrCat(text, "\n", FormatRuntime(_("steals {:d}% of the damage as mana"), gem.stealMana));
			continue;
		}
		if (armour) {
			switch (GemKind(gemIndex)) {
			case 0:
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Life"), gem.life));
				break;
			case 1:
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Mana"), gem.mana));
				break;
			case 2:
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Strength"), gem.attribute));
				break;
			case 3:
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Dexterity"), gem.attribute));
				break;
			default:
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Vitality"), gem.attribute));
				break;
			}
			continue;
		}
		if (shield) {
			if (gem.ac > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Armor"), gem.ac));
			if (gem.resistFire > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Fire Resistance"), gem.resistFire));
			if (gem.resistLightning > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Lightning Resistance"), gem.resistLightning));
			if (gem.resistMagic > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d}% Magic Resistance"), gem.resistMagic));
			if (gem.magic > 0)
				text = StrCat(text, "\n", FormatRuntime(_("+{:d} Magic"), gem.magic));
		}
	}
	return text;
}

std::string Ed3eItemTooltip(const Item &item)
{
	return StrCat(Ed3eItemNameWithSockets(item), Ed3eSocketBonusLines(item));
}

} // namespace devilution
