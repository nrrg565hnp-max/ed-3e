/**
 * @file unique_rings.hpp
 *
 * ed-3e: the two Diablo II rings, 乔丹之石 (The Stone of Jordan) and 马娜德的治疗 (Manald Heal).
 * They never drop and are never sold; the only way to get one is the smith's combine window: five
 * classic unique rings, one perfect gem of every kind and two rune 12 make one of the two,
 * fifty-fifty.
 *
 * They are 手工装备 (crafted) items like the resistance jewelry, so they have an orange name and
 * the socket formula leaves them alone. Their own item table rows carry the name, so every item
 * record (save file, network message, hero record) can rebuild them without an affix roll; the two
 * fixed bonuses are applied by this module and printed by PrintItemDetails().
 */
#pragma once

#include "items.h"

namespace devilution {

/** @brief True when the item table index is one of the two rings. */
bool Ed3eIsD2RingIndex(_item_indexes idx);

/** @brief True when the item is one of the two rings (crafted quality, its own item row). */
bool Ed3eIsD2RingItem(const Item &item);

/**
 * @brief Builds the ring, identified, with its two fixed bonuses.
 *
 * The Stone of Jordan gives +20 magic and +100 mana, Manald Heal +20 vitality and +100 life.
 */
Item Ed3eCreateD2Ring(_item_indexes idx);

/**
 * @brief Rebuilds the ring from an item record (the RecreateItem() path).
 *
 * The record of a hero archive, a network item message and a delta only carry the item index, the
 * seed, the create info and dwBuff, so the ring is rebuilt from its own row instead of being rolled
 * again (there is no affix roll to regenerate).
 */
void Ed3eRecreateD2Ring(Item &item, _item_indexes idx, uint16_t icreateinfo, uint32_t iseed, uint32_t dwBuff);

/** @brief Test build: the fixed bonuses and the item rows. */
bool Ed3eD2RingSelfCheck();

} // namespace devilution
