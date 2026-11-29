#pragma once

namespace devilution {

struct Surface;

/** @brief True while the mercenary stats panel is shown. */
extern bool MercenaryStatsOpen;
/** @brief True while the mercenary inventory panel is shown. */
extern bool MercenaryInventoryOpen;

/** @brief Closes all mercenary panels (called when other panels open). */
void CloseMercenaryPanels();

/** @brief Toggles the mercenary stats panel, closing the other left panels first. */
void ToggleMercenaryStatsPanel();

/** @brief Toggles the mercenary inventory panel, closing the other left panels first. */
void ToggleMercenaryInventoryPanel();

/** @brief Draws the mercenary stats panel when open. */
void DrawMercenaryStatsPanel(const Surface &out);
void DrawMercenaryInventoryPanel(const Surface &out);

} // namespace devilution
