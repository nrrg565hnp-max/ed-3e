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

char DifficultyLabel[128];
char DifficultyDescription[512];
bool DifficultyEnd;
bool DifficultyCancelled;
uint8_t DifficultySelected;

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
	CopyUtf8(DifficultyLabel, _(DifficultyNames[difficulty]), sizeof(DifficultyLabel));
	CopyUtf8(DifficultyDescription, _(DifficultyDescriptions[difficulty]), sizeof(DifficultyDescription));
}

void DifficultySelect(size_t value)
{
	DifficultySelected = static_cast<uint8_t>(VecDifficultyItems[value]->m_value);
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

	const SDL_Rect labelRect = { (Sint16)(uiPosition.x + 55), (Sint16)(uiPosition.y + 230), 160, 33 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(DifficultyLabel, labelRect, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiSilver, 3));

	const SDL_Rect descriptionRect = { (Sint16)(uiPosition.x + 42), (Sint16)(uiPosition.y + 270), 195, 160 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(DifficultyDescription, descriptionRect, UiFlags::FontSize12 | UiFlags::ColorUiSilverDark | UiFlags::AlignCenter | UiFlags::VerticalCenter, 1, 20));

	// Only unlocked difficulties are listed: normal is always available, the
	// others require Diablo to have been defeated in the previous difficulty.
	for (int difficulty = 0; difficulty < Ed3eDifficultyCount; difficulty++) {
		if (difficulty > 0 && Ed3eProgress[difficulty - 1].completed == 0)
			continue;
		VecDifficultyItems.push_back(std::make_unique<UiListItem>(_(DifficultyNames[difficulty]), difficulty));
	}

	VecDifficultyDialog.push_back(std::make_unique<UiList>(VecDifficultyItems, VecDifficultyItems.size(), uiPosition.x + 265, (uiPosition.y + 256), 320, 26, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiGold));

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
