#pragma once

#include <cstdint>
#include <string>

#include "engine/clx_sprite.hpp"
#include "engine/point.hpp"

namespace devilution {

struct Item;
struct Player;
struct Surface;

/**
 * @brief True when the item type can carry sockets.
 *
 * Sockets go on swords, axes, maces, staves, bows, shields and armour (up to three) and on helmets
 * (up to two). Drops roll them on normal (white) gear only; a magic or unique item gets exactly one
 * from the socket crafting formula (Ed3eAddSocket()).
 */
bool Ed3eIsSocketable(const Item &item);

/** @brief True when the item is a weapon, i.e. the rune and gem weapon column applies. */
bool Ed3eIsWeaponItem(const Item &item);

/** @brief Number of sockets the item has (0 when it has none). */
int Ed3eSocketCount(const Item &item);

/** @brief True when at least one socket of the item holds a gem. */
bool Ed3eHasGems(const Item &item);

/** @brief True when at least one socket of the item holds a gem or a rune. */
bool Ed3eHasFilledSockets(const Item &item);

/** @brief True when the given socket holds a rune instead of a gem. */
bool Ed3eSocketHoldsRune(const Item &item, int socket);

/** @brief Number of sockets that are still empty. */
int Ed3eFreeSocketCount(const Item &item);

/** @brief Index (0..24) of the gem in the given socket, or -1 when it is empty or holds a rune. */
int Ed3eSocketGem(const Item &item, int socket);

/** @brief Index (0..11) of the rune in the given socket, or -1 when it is empty or holds a gem. */
int Ed3eSocketRune(const Item &item, int socket);

/**
 * @brief Puts a rune into an empty socket and bakes its bonus (the test build and future
 * crafting use this; the player's own path is Ed3eTryInsertSocketContent()).
 */
bool Ed3eSetSocketRune(Item &item, int socket, int runeIndex);

/** @brief Item table index (IDI_GEM_*) of a gem from its 0..24 index. */
uint16_t Ed3eGemItemIndex(int gemIndex);

/**
 * @brief Rolls the socket count for a freshly generated item.
 *
 * The roll is derived from the item seed, so loading a save reproduces exactly the same item.
 * A third of the normal gear gets sockets; three of six have one, two of six two and one of six
 * three. Helmets have one (two thirds) or two (one third).
 */
void Ed3eRollSockets(Item &item);

/** @brief Writes the rolled socket count into the item dwBuff, so it survives a reload. */
void Ed3eStoreSocketCount(Item &item);

/**
 * @brief Gives a gear item that has no sockets exactly one (the socket crafting formula).
 *
 * It may only be used once per item: an item that already carries a socket - crafted earlier, or
 * rolled for a white item - is refused. The socket is empty and works like a rolled one.
 * @return true when the socket was added.
 */
bool Ed3eAddSocket(Item &item);

/** @brief Restores the inserted gems and runes from a packed dwBuff. */
void Ed3eLoadSockets(Item &item, uint32_t dwBuff);

/** @brief Encodes the inserted gems and runes into a dwBuff value, keeping the unrelated bits. */
uint32_t Ed3eSaveSockets(const Item &item, uint32_t dwBuff);

/** @brief Damage percent against undead granted by the diamonds and Is runes socketed into this item. */
int Ed3eSocketUndeadDamagePercent(const Item &item);
/** @brief ed-3e: damage percent against demons granted by a rune word in this item. */
int Ed3eSocketDemonDamagePercent(const Item &item);
/** @brief ed-3e: sum of the life steal percent of the weapon's socketed skulls and Zorak runes. */
int Ed3eSocketLifeStealPercent(const Item &item);
/** @brief ed-3e: sum of the mana steal percent of the weapon's socketed skulls and Velm runes. */
int Ed3eSocketManaStealPercent(const Item &item);

/**
 * @brief 1-based rune word remembered in the item's dwBuff, or 0 when the item is not one.
 *
 * The word is derived from the socket contents (Ed3eFindRuneWord()); these two only store and
 * read the remembered result, so the item keeps its name and its word bonuses.
 */
int Ed3eRuneWordIndex(const Item &item);
/** @brief Stores the rune word index in the item's dwBuff (0 clears it). */
void Ed3eStoreRuneWordIndex(Item &item, int wordIndex);

/** @brief Applies the bonuses of the inserted gems and runes to the item's stat fields. */
void Ed3eApplySocketBonuses(Item &item);

/** @brief Renames the item to "Gemmed <name>" / "Runed <name>" once it holds something. */
void Ed3eUpdateSocketName(Item &item);

/**
 * @brief Inserts the gem or rune the player is holding into the given item.
 * @return True when something was inserted (the caller then stops handling the click).
 */
bool Ed3eTryInsertSocketContent(Player &player, Item &target);

/** @brief Draws one hole per socket inside the bottom edge of the item icon. */
void Ed3eDrawSockets(const Surface &out, Point position, ClxSprite sprite, const Item &item);

/**
 * @brief The full hover text for an item: its name, a sockets marker and the bonuses of the
 * inserted gems and runes, one per line.
 */
std::string Ed3eItemTooltip(const Item &item);

/** @brief The item name plus the sockets marker, for single line lists (shop stock). */
std::string Ed3eItemNameWithSockets(const Item &item);

/** @brief One line per inserted gem or rune, each starting with a newline. Empty when there is none. */
std::string Ed3eSocketBonusLines(const Item &item);

} // namespace devilution
