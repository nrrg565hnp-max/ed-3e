#pragma once

namespace devilution {

struct Surface;

/** @brief True while the mercenary stats panel is shown. */
extern bool MercenaryStatsOpen;

/** @brief Closes all mercenary panels (called when other panels open). */
void CloseMercenaryPanels();

/** @brief Toggles the mercenary stats panel, closing the other left panels first. */
void ToggleMercenaryStatsPanel();

/** @brief Draws the mercenary stats panel when open. */
void DrawMercenaryStatsPanel(const Surface &out);

} // namespace devilution
