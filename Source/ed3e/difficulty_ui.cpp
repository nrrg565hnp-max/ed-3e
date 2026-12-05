/**
 * @file difficulty_ui.cpp
 *
 * ed-3e difficulty selection dialog. Shown after the hero has been selected
 * (single player and multiplayer host alike), replacing the old "create game"
 * difficulty picker. It reuses the hero selection background so the framed
 * layout matches the rest of the menus.
 */
#include "ed3e/difficulty_ui.hpp"

#include <cstddef>
#include <memory>
#include <vector>

#ifdef USE_SDL3
#include <SDL3/SDL_rect.h>
#else
#include <SDL.h>
#endif

#include "DiabloUI/diabloui.h"
#include "DiabloUI/ui_flags.hpp"
#include "DiabloUI/ui_item.h"
#include "ed3e/progress.hpp"
#include "engine/point.hpp"
#include "utils/language.h"
#include "utils/utf8.hpp"

namespace devilution {

namespace {

bool DifficultyEnd;
bool DifficultyCancelled;
uint8_t DifficultySelected;

// Filled by DifficultyFocus(); UiArtText reads the buffer every frame (it keeps the pointer,
// not a copy), so the focused difficulty name and description update as the list moves.
char DifficultyLabel[128];
char DifficultyDescription[512];

std::vector<std::unique_ptr<UiListItem>> VecDifficultyItems;
std::vector<std::unique_ptr<UiItemBase>> VecDifficultyDialog;

const char *const DifficultyNames[Ed3eDifficultyCount] = {
	N_("Normal"),
	N_("Nightmare"),
	N_("Hell"),
};

const char *const DifficultyDescriptions[Ed3eDifficultyCount] = {
	N_("A new character begins here.\nDefeat Diablo to unlock Nightmare."),
	N_("A greater challenge.\nDefeat Diablo to unlock Hell."),
	N_("The final challenge.\nDefeat Diablo to complete this difficulty."),
};

void FreeDifficultyVectors()
{
	VecDifficultyItems.clear();
	VecDifficultyDialog.clear();
}

void DifficultyFocus(size_t value)
{
	const int difficulty = VecDifficultyItems[value]->m_value;
	// ed-3e: remember the highlighted difficulty. Selecting with OK goes through the button
	// instead of DifficultySelect(), and the old code kept the first entry's value, so every
	// game started as normal difficulty no matter what the player picked.
	DifficultySelected = static_cast<uint8_t>(difficulty);
	CopyUtf8(DifficultyLabel, _(DifficultyNames[difficulty]), sizeof(DifficultyLabel));
	CopyUtf8(DifficultyDescription, _(DifficultyDescriptions[difficulty]), sizeof(DifficultyDescription));
}

void DifficultySelect(size_t value)
{
	DifficultyFocus(value);
	DifficultyEnd = true;
}

void DifficultyEsc()
{
	DifficultyCancelled = true;
	DifficultyEnd = true;
}

} // namespace

bool Ed3eSelectDifficulty(uint8_t &selected)
{
	FreeDifficultyVectors();

	// Same background and framed layout as the hero selection dialog.
	LoadBackgroundArt("ui_art\\selhero");
	VecDifficultyDialog.push_back(std::make_unique<UiImageClx>((*ArtBackground)[0], MakeSdlRect(0, GetUIRectangle().position.y, 0, 0), UiFlags::AlignCenter));
	UiAddLogo(&VecDifficultyDialog);

	const Point uiPosition = GetUIRectangle().position;

	const SDL_Rect titleRect = { (Sint16)(uiPosition.x + 242), (Sint16)(uiPosition.y + 211), 365, 33 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(_("Select Difficulty").data(), titleRect, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

	const SDL_Rect labelRect = { (Sint16)(uiPosition.x + 43), (Sint16)(uiPosition.y + 235), 160, 33 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(DifficultyLabel, labelRect, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiSilver, 3));

	const SDL_Rect descriptionRect = { (Sint16)(uiPosition.x + 26), (Sint16)(uiPosition.y + 304), 195, 160 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(DifficultyDescription, descriptionRect, UiFlags::FontSize12 | UiFlags::ColorUiSilverDark | UiFlags::AlignCenter | UiFlags::VerticalCenter, 1, 20));

	// Only unlocked difficulties are listed: normal is always available, the
	// others require Diablo to have been defeated in the previous difficulty.
	for (int difficulty = 0; difficulty < Ed3eDifficultyCount; difficulty++) {
		if (difficulty > 0 && Ed3eProgress[difficulty - 1].completed == 0)
			continue;
		VecDifficultyItems.push_back(std::make_unique<UiListItem>(_(DifficultyNames[difficulty]), difficulty));
	}

	// ed-3e: center the list in the free space between the title and the buttons, the same way
	// the hero selection dialog centers its class list (the list sat too high before).
	const int itemHeight = VecDifficultyItems.size() > 4 ? 26 : 33;
	const int itemY = 246 + ((176 - static_cast<int>(VecDifficultyItems.size()) * itemHeight) / 2);
	VecDifficultyDialog.push_back(std::make_unique<UiList>(VecDifficultyItems, VecDifficultyItems.size(), uiPosition.x + 265, (uiPosition.y + itemY), 320, itemHeight, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiGold));

	const SDL_Rect okRect = { (Sint16)(uiPosition.x + 239), (Sint16)(uiPosition.y + 429), 120, 35 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtTextButton>(_("OK"), &UiFocusNavigationSelect, okRect, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	const SDL_Rect cancelRect = { (Sint16)(uiPosition.x + 489), (Sint16)(uiPosition.y + 429), 144, 35 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtTextButton>(_("Cancel"), &UiFocusNavigationEsc, cancelRect, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	DifficultySelected = static_cast<uint8_t>(VecDifficultyItems.front()->m_value);
	DifficultyFocus(0);

	UiInitList(DifficultyFocus, DifficultySelect, DifficultyEsc, VecDifficultyDialog, true);

	DifficultyEnd = false;
	DifficultyCancelled = false;
	while (!DifficultyEnd) {
		UiClearScreen();
		UiRenderItems(VecDifficultyDialog);
		UiPollAndRender();
	}

	const bool accepted = !DifficultyCancelled;
	if (accepted)
		selected = DifficultySelected;

	FreeDifficultyVectors();
	return accepted;
}

} // namespace devilution
