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
 * Sockets go on normal (white) swords, axes, staves, shields and armour (up to three) and on
 * normal helmets (up to two). Everything else, and every magic or unique item, stays plain.
 */
bool Ed3eIsSocketable(const Item &item);

/** @brief Number of sockets the item has (0 when it has none). */
int Ed3eSocketCount(const Item &item);

/** @brief True when at least one socket of the item holds a gem. */
bool Ed3eHasGems(const Item &item);

/** @brief Number of sockets that are still empty. */
int Ed3eFreeSocketCount(const Item &item);

/** @brief Index (0..24) of the gem in the given socket, or -1 when the socket is empty. */
int Ed3eSocketGem(const Item &item, int socket);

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

/** @brief Restores the inserted gems from a packed dwBuff and applies their bonuses. */
void Ed3eLoadSockets(Item &item, uint32_t dwBuff);

/** @brief Encodes the inserted gems into a dwBuff value, keeping the unrelated bits. */
uint32_t Ed3eSaveSockets(const Item &item, uint32_t dwBuff);

/** @brief Damage percent against undead granted by the diamonds socketed into this item. */
int Ed3eSocketUndeadDamagePercent(const Item &item);
/** @brief ed-3e: sum of the life steal percent of the weapon's socketed skulls. */
int Ed3eSocketLifeStealPercent(const Item &item);
/** @brief ed-3e: sum of the mana steal percent of the weapon's socketed skulls. */
int Ed3eSocketManaStealPercent(const Item &item);

/** @brief Applies the bonuses of the inserted gems to the item's stat bonuses. */
void Ed3eApplySocketBonuses(Item &item);

/** @brief Renames the item to "Gemmed <name>" once it holds at least one gem. */
void Ed3eUpdateSocketName(Item &item);

/**
 * @brief Inserts the gem the player is holding into the given item.
 * @return True when a gem was inserted (the caller then stops handling the click).
 */
bool Ed3eTryInsertGem(Player &player, Item &target);

/** @brief Draws one hole per socket inside the bottom edge of the item icon. */
void Ed3eDrawSockets(const Surface &out, Point position, ClxSprite sprite, const Item &item);

/**
 * @brief The full hover text for an item: its name, a sockets marker and the bonuses of the
 * inserted gems, one per line.
 */
std::string Ed3eItemTooltip(const Item &item);

/** @brief The item name plus the sockets marker, for single line lists (shop stock). */
std::string Ed3eItemNameWithSockets(const Item &item);

/** @brief One line per inserted gem, each starting with a newline. Empty when there is none. */
std::string Ed3eSocketBonusLines(const Item &item);

} // namespace devilution
