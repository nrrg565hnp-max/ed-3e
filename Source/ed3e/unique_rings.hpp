/**
 * @file unique_rings.hpp
 *
 * ed-3e: the two Diablo II unique rings, 乔丹之石 (The Stone of Jordan) and 马娜德的治疗 (Manald
 * Heal). They never drop and are never sold; the only way to get one is the smith's combine
 * window: five classic unique rings, one perfect gem of every kind and two rune 12 make one of the
 * two, fifty-fifty.
 *
 * They have their own item table rows so every item record (save file, network message, hero
 * record) carries the item itself instead of a regenerated ring. The name and the two bonuses come
 * from their rows in unique_itemdat.tsv, which are given a minimum level no drop can reach, so the
 * unique item generator never hands them out.
 */
#pragma once

#include "items.h"

namespace devilution {

/** @brief True when the item table index is one of the two rings. */
bool Ed3eIsD2RingIndex(_item_indexes idx);

/** @brief True when the item is one of the two rings (unique quality, its own item row). */
bool Ed3eIsD2RingItem(const Item &item);

/**
 * @brief Builds the ring, identified, with the bonuses of its unique table row.
 *
 * The Stone of Jordan gives +20 magic and +100 mana, Manald Heal +20 vitality and +100 life (see
 * `txtdata/items/unique_itemdat.tsv`). The player only feeds the power application (item bonuses
 * are recorded for the hero that creates the item).
 */
Item Ed3eCreateD2Ring(const Player &player, _item_indexes idx);

/**
 * @brief Rebuilds the ring from an item record (the RecreateItem() path).
 *
 * The record of a hero archive, a network item message and a delta only carry the item index, the
 * seed, the create info and dwBuff, so the ring is rebuilt from its own row instead of being rolled
 * again (a unique item cannot be regenerated from its seed without going through the drop system).
 */
void Ed3eRecreateD2Ring(const Player &player, Item &item, _item_indexes idx, uint16_t icreateinfo, uint32_t iseed, uint32_t dwBuff);

/** @brief Test build: the fixed bonuses and the unique table alignment. */
bool Ed3eD2RingSelfCheck();

} // namespace devilution
