/**
 * @file mana_regen.hpp
 *
 * ed-3e passive mana regeneration. Diablo 1 refills mana only through potions, which made every
 * hero carry a belt full of blues just to keep casting between fights. Here the pool comes back
 * on its own: every second the hero restores ceil(maxMana / 120) points, so a full pool is back
 * within two minutes no matter how large it is.
 */
#pragma once

#include <cstdint>

namespace devilution {

struct Player;

/**
 * @brief Whole mana points restored each second: ceil(maxMana / 120).
 *
 * The ceiling is what keeps the promise "two minutes at most": a pool below 120 points still
 * regains one point per second (and so is full sooner), a 240 point pool regains two.
 * @return 0 for an empty pool.
 */
int Ed3eManaRegenPerSecond(int maxMana);

/**
 * @brief Advances the regeneration clock of one player by one game tick.
 *
 * A partial second is remembered on the player, so the amounts above are restored exactly once
 * per second of game time instead of once per tick. Nothing happens while the pool is full, while
 * the hero is dead, or while an item takes the mana away (ItemSpecialEffect::NoMana).
 *
 * @param elapsedMs Length of the tick that just passed (gnTickDelay).
 */
void Ed3eProcessManaRegen(Player &player, uint32_t elapsedMs);

/** @brief Test build: the per second table, the two minute refill and the guards. */
bool Ed3eManaRegenSelfCheck();

} // namespace devilution
