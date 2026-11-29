/**
 * @file difficulty_ui.cpp
 *
 * ed-3e difficulty selection dialog. Shown after the hero has been selected
 * (single player and multiplayer host alike), replacing the old "create game"
 * difficulty picker.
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

constexpr int DescriptionWidth = 205;

const char *const DifficultyNames[Ed3eDifficultyCount] = {
	N_("Normal"),
	N_("Nightmare"),
	N_("Hell"),
};

const char *const DifficultyDescriptions[Ed3eDifficultyCount] = {
	N_("Normal\nThis is where a new character begins. Defeat Diablo to unlock Nightmare."),
	N_("Nightmare\nA greater challenge. Defeat Diablo to unlock Hell."),
	N_("Hell\nThe final challenge. Defeat Diablo to complete this difficulty."),
};

char DifficultyLabel[128];
char DifficultyDescription[512];
bool DifficultyEnd;
bool DifficultyCancelled;
uint8_t DifficultySelected;

std::vector<std::unique_ptr<UiListItem>> VecDifficultyItems;
std::vector<std::unique_ptr<UiItemBase>> VecDifficultyDialog;

void FreeDifficultyVectors()
{
	VecDifficultyItems.clear();
	VecDifficultyDialog.clear();
}

void DifficultyFocus(size_t value)
{
	const int difficulty = VecDifficultyItems[value]->m_value;
	CopyUtf8(DifficultyLabel, _(DifficultyNames[difficulty]), sizeof(DifficultyLabel));
	CopyUtf8(DifficultyDescription, WordWrapString(_(DifficultyDescriptions[difficulty]), DescriptionWidth), sizeof(DifficultyDescription));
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

	UiLoadBlackBackground();
	UiAddBackground(&VecDifficultyDialog);
	UiAddLogo(&VecDifficultyDialog);

	const Point uiPosition = GetUIRectangle().position;

	const SDL_Rect titleRect = { (Sint16)(uiPosition.x + 24), (Sint16)(uiPosition.y + 161), 590, 35 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(_("Select Difficulty").data(), titleRect, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

	const SDL_Rect labelRect = { (Sint16)(uiPosition.x + 34), (Sint16)(uiPosition.y + 211), DescriptionWidth, 33 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(DifficultyLabel, labelRect, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

	const SDL_Rect descriptionRect = { (Sint16)(uiPosition.x + 35), (Sint16)(uiPosition.y + 256), DescriptionWidth, 192 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtText>(DifficultyDescription, descriptionRect, UiFlags::FontSize12 | UiFlags::ColorUiSilverDark, 1, 16));

	// Only unlocked difficulties are listed: normal is always available, the
	// others require Diablo to have been defeated in the previous difficulty.
	for (int difficulty = 0; difficulty < Ed3eDifficultyCount; difficulty++) {
		if (difficulty > 0 && Ed3eProgress[difficulty - 1].completed == 0)
			continue;
		VecDifficultyItems.push_back(std::make_unique<UiListItem>(_(DifficultyNames[difficulty]), difficulty));
	}

	VecDifficultyDialog.push_back(std::make_unique<UiList>(VecDifficultyItems, VecDifficultyItems.size(), uiPosition.x + 300, (uiPosition.y + 282), 295, 26, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiGold));

	const SDL_Rect okRect = { (Sint16)(uiPosition.x + 299), (Sint16)(uiPosition.y + 427), 140, 35 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtTextButton>(_("OK"), &UiFocusNavigationSelect, okRect, UiFlags::AlignCenter | UiFlags::VerticalCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	const SDL_Rect cancelRect = { (Sint16)(uiPosition.x + 449), (Sint16)(uiPosition.y + 427), 140, 35 };
	VecDifficultyDialog.push_back(std::make_unique<UiArtTextButton>(_("CANCEL"), &UiFocusNavigationEsc, cancelRect, UiFlags::AlignCenter | UiFlags::VerticalCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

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
