#include "DiabloUI/hero/selhero.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#ifdef USE_SDL3
#include <SDL3/SDL_rect.h>
#else
#include <SDL.h>
#endif

#include "DiabloUI/diabloui.h"
#include "DiabloUI/dialogs.h"
#include "DiabloUI/multi/selgame.h"
#include "DiabloUI/scrollbar.h"
#include "DiabloUI/selok.h"
#include "DiabloUI/selyesno.h"
#include "DiabloUI/ui_flags.hpp"
#include "DiabloUI/ui_item.h"
#include "controls/control_mode.hpp"
#include "engine/assets.hpp"
#include "engine/point.hpp"
#include "engine/render/primitive_render.hpp"
#include "engine/surface.hpp"
#include "game_mode.hpp"
#include "levels/gendung.h"
#include "options.h"
#include "pfile.h"
#include "ed3e/expansion.hpp"
#include "ed3e/titles.hpp"
#include "utils/log.hpp"
#include "tables/playerdat.hpp"
#include "utils/enum_traits.h"
#include "utils/format.hpp"
#include "utils/language.h"
#include "utils/sdl_geometry.h"
#include "utils/str_cat.hpp"
#include "utils/ui_fwd.h"
#include "utils/utf8.hpp"

namespace devilution {

bool selhero_endMenu;
bool selhero_isMultiPlayer;

bool (*gfnHeroInfo)(bool (*fninfofunc)(_uiheroinfo *));
bool (*gfnHeroCreate)(_uiheroinfo *);
void (*gfnHeroStats)(HeroClass, _uidefaultstats *);

namespace {

std::size_t selhero_SaveCount = 0;
_uiheroinfo selhero_heros[MAX_CHARACTERS];
_uiheroinfo selhero_heroInfo;
char textStats[6][4];
const char *title = "";
_selhero_selections selhero_result;
bool selhero_navigateYesNo;
bool selhero_isSavegame;

/**
 * @brief ed-3e: expert (hardcore) checkbox of the hero creation screens.
 *
 * The box is drawn by RenderHardcoreCheckbox() and the label plus the clickable area are
 * regular dialog items, so the checkbox sits below the OK / Cancel buttons.
 */
bool selhero_hardcore;
bool selhero_hardcoreVisible;

/**
 * @brief ed-3e: expansion checkbox of the hero creation screens (below the expert one).
 *
 * A new hero is a classic hero unless this is ticked. Ticking it needs the player's own Diablo II
 * archives, so the checkbox is not offered at all without them.
 */
bool selhero_expansion;
bool selhero_expansionVisible;
/** @brief ed-3e: the "convert to expansion" button was pressed; the dialog reopens afterwards. */
bool selhero_convertRequested;
/** @brief ed-3e: label of the conversion button, empty while it does not apply. */
char selhero_convertLabel[64];

constexpr int HardcoreCheckboxX = 282;
constexpr int HardcoreCheckboxY = 444;
constexpr int ExpansionCheckboxY = 460;
constexpr int HardcoreCheckboxSize = 13;
/** @brief Palette entry of the gold text colour used by the dialog. */
constexpr uint8_t HardcoreCheckboxColor = 192;
/** @brief ed-3e: the row of OK / Cancel buttons; the two checkboxes sit below it. */
constexpr int CreationButtonRowY = 405;

std::vector<std::unique_ptr<UiItemBase>> vecSelHeroDialog;
std::vector<std::unique_ptr<UiListItem>> vecSelHeroDlgItems;
std::vector<std::unique_ptr<UiItemBase>> vecSelDlgItems;

UiImageClx *SELHERO_DIALOG_HERO_IMG;

void SelheroListFocus(size_t value);
void SelheroListSelect(size_t value);
void SelheroListEsc();
void SelheroLoadFocus(size_t value);
void SelheroLoadSelect(size_t value);
void SelheroNameSelect(size_t value);
void SelheroNameEsc();
void SelheroClassSelectorFocus(size_t value);
void SelheroClassSelectorSelect(size_t value);
void SelheroClassSelectorEsc();
void SelheroToggleHardcore();
/** @brief ed-3e: asks for the selected classic hero to be turned into an expansion hero. */
void SelheroConvertToExpansion();
/** @brief ed-3e: enables the conversion button for a classic hero (see SelheroListFocus). */
void SelheroUpdateConvertButton();
void AddSelHeroBackground();
void RemoveSelHeroBackground();
const char *SelheroGenerateName(HeroClass heroClass);

void SelheroUiFocusNavigationYesNo()
{
	if (selhero_isSavegame)
		UiFocusNavigationYesNo();
}

void SelheroFree()
{
	ArtBackground = std::nullopt;

	vecSelHeroDialog.clear();

	vecSelDlgItems.clear();
	vecSelHeroDlgItems.clear();
	UnloadScrollBar();
}

void SelheroSetStats()
{
	SELHERO_DIALOG_HERO_IMG->setSprite(UiGetHeroDialogSprite(static_cast<size_t>(selhero_heroInfo.heroclass)));
	CopyUtf8(textStats[0], StrCat(selhero_heroInfo.level), sizeof(textStats[0]));
	CopyUtf8(textStats[1], StrCat(selhero_heroInfo.strength), sizeof(textStats[1]));
	CopyUtf8(textStats[2], StrCat(selhero_heroInfo.magic), sizeof(textStats[2]));
	CopyUtf8(textStats[3], StrCat(selhero_heroInfo.dexterity), sizeof(textStats[3]));
	CopyUtf8(textStats[4], StrCat(selhero_heroInfo.vitality), sizeof(textStats[4]));
	CopyUtf8(textStats[5], StrCat(selhero_heroInfo.saveNumber), sizeof(textStats[5]));
}

void SelheroToggleHardcore()
{
	selhero_hardcore = !selhero_hardcore;
}

void SelheroToggleExpansion()
{
	selhero_expansion = !selhero_expansion;
}

/** @brief ed-3e: draws one checkbox of the hero creation screens. */
void RenderCheckbox(int x, int y, bool checked)
{
	const Surface out = Surface(DiabloUiSurface());
	UnsafeDrawBorder2px(out, { { x, y }, { HardcoreCheckboxSize, HardcoreCheckboxSize } }, HardcoreCheckboxColor);
	if (checked)
		FillRect(out, x + 3, y + 3, HardcoreCheckboxSize - 6, HardcoreCheckboxSize - 6, HardcoreCheckboxColor);
}

/**
 * @brief ed-3e: draws the expert (hardcore) and expansion checkboxes of the hero creation screens.
 *
 * The boxes themselves are not UI items (there is no checkbox element in the dialog system), so
 * they are drawn directly onto the palette surface every frame. The clickable areas and the labels
 * are regular dialog items added by AddHardcoreCheckbox().
 */
void RenderHardcoreCheckbox()
{
	if (!selhero_hardcoreVisible)
		return;
	const Point uiPosition = GetUIRectangle().position;
	RenderCheckbox(uiPosition.x + HardcoreCheckboxX, uiPosition.y + HardcoreCheckboxY, selhero_hardcore);
	if (selhero_expansionVisible)
		RenderCheckbox(uiPosition.x + HardcoreCheckboxX, uiPosition.y + ExpansionCheckboxY, selhero_expansion);
}

void AddHardcoreCheckbox(std::vector<std::unique_ptr<UiItemBase>> &items)
{
	// ed-3e: expert mode is available in single player and multiplayer alike. The expansion
	// checkbox is only offered when the Diablo II archives are there, because an expansion hero
	// needs them.
	selhero_hardcoreVisible = true;
	selhero_expansionVisible = Ed3eExpansionArtAvailable();

	const Point uiPosition = GetUIRectangle().position;
	// ed-3e: the checkboxes sit below the OK / Cancel row.
	// Invisible button that makes the box itself clickable (the label is a separate item).
	const SDL_Rect clickRect = { (Sint16)(uiPosition.x + HardcoreCheckboxX - 3), (Sint16)(uiPosition.y + HardcoreCheckboxY), 300, 15 };
	items.push_back(std::make_unique<UiArtTextButton>(" ", &SelheroToggleHardcore, clickRect));
	// The Chinese small font is 16 pixels tall, so the label is centred on the box rather than
	// aligned to its top edge.
	const SDL_Rect labelRect = { (Sint16)(uiPosition.x + HardcoreCheckboxX + HardcoreCheckboxSize + 6), (Sint16)(uiPosition.y + HardcoreCheckboxY - 3), 300, 18 };
	items.push_back(std::make_unique<UiArtText>(_("Hardcore (death is permanent)").data(), labelRect, UiFlags::FontSize12 | UiFlags::ColorUiSilver | UiFlags::VerticalCenter));

	if (!selhero_expansionVisible)
		return;
	const SDL_Rect expansionClickRect = { (Sint16)(uiPosition.x + HardcoreCheckboxX - 3), (Sint16)(uiPosition.y + ExpansionCheckboxY), 300, 15 };
	items.push_back(std::make_unique<UiArtTextButton>(" ", &SelheroToggleExpansion, expansionClickRect));
	const SDL_Rect expansionLabelRect = { (Sint16)(uiPosition.x + HardcoreCheckboxX + HardcoreCheckboxSize + 6), (Sint16)(uiPosition.y + ExpansionCheckboxY - 3), 300, 18 };
	items.push_back(std::make_unique<UiArtText>(_("Expansion character").data(), expansionLabelRect, UiFlags::FontSize12 | UiFlags::ColorUiSilver | UiFlags::VerticalCenter));
}

void RenderDifficultyIndicators()
{
	if (!selhero_isSavegame)
		return;
	const uint16_t width = (*DifficultyIndicator)[0].width();
	const uint16_t height = (*DifficultyIndicator)[0].height();
	SDL_Rect rect = MakeSdlRect(
	    SELHERO_DIALOG_HERO_IMG->m_rect.x + 1,
	    SELHERO_DIALOG_HERO_IMG->m_rect.y + SELHERO_DIALOG_HERO_IMG->m_rect.h - height - 1,
	    width,
	    height);
	for (int i = 0; i <= DIFF_LAST; i++) {
		if (i >= selhero_heroInfo.herorank)
			break;
		UiRenderItem(UiImageClx((*DifficultyIndicator)[0], rect, UiFlags::None));
		rect.x += width;
	}
}

UiArtTextButton *SELLIST_DIALOG_DELETE_BUTTON;
/** @brief ed-3e: the "convert to expansion" button, null when the archives are missing. */
UiArtTextButton *SELLIST_DIALOG_CONVERT_BUTTON;

bool SelHeroGetHeroInfo(_uiheroinfo *pInfo)
{
	selhero_heros[selhero_SaveCount] = *pInfo;

	selhero_SaveCount++;

	return true;
}

void SelheroListFocus(size_t value)
{
	const UiFlags baseFlags = UiFlags::AlignCenter | UiFlags::FontSize30;
	if (selhero_SaveCount != 0 && value < selhero_SaveCount) {
		memcpy(&selhero_heroInfo, &selhero_heros[value], sizeof(selhero_heroInfo));
		SelheroSetStats();
		SELLIST_DIALOG_DELETE_BUTTON->SetFlags(baseFlags | UiFlags::ColorUiGold);
		SelheroUpdateConvertButton();
		selhero_isSavegame = true;
		return;
	}

	SELHERO_DIALOG_HERO_IMG->setSprite(UiGetHeroDialogSprite(GetNumPlayerClasses()));
	for (char *textStat : textStats)
		strcpy(textStat, "--");
	SELLIST_DIALOG_DELETE_BUTTON->SetFlags(baseFlags | UiFlags::ColorUiSilver | UiFlags::ElementDisabled);
	SelheroUpdateConvertButton();
	selhero_isSavegame = false;
}

/**
 * @brief ed-3e: shows the "convert to expansion" button only for a selected classic hero.
 *
 * The archives are checked when the button is created, so the only question left here is whether
 * the hero that is currently selected can be converted. For every other hero the button is hidden
 * completely (not greyed out), which is what the "only classic heroes get the option" rule means.
 */
void SelheroUpdateConvertButton()
{
	if (SELLIST_DIALOG_CONVERT_BUTTON == nullptr)
		return;
	const bool convertible = selhero_isSavegame && !selhero_heroInfo.expansion;
	SELLIST_DIALOG_CONVERT_BUTTON->SetFlags(convertible
	        ? UiFlags::AlignCenter | UiFlags::FontSize12 | UiFlags::ColorUiGold
	        : UiFlags::AlignCenter | UiFlags::FontSize12 | UiFlags::ElementHidden);
}

void SelheroConvertToExpansion()
{
	if (!selhero_isSavegame || selhero_heroInfo.expansion)
		return;
	if (!Ed3eExpansionArtAvailable())
		return;
	// The hero record is rewritten outside the dialog (see UiSelHeroDialog), which then reopens
	// with the list showing the converted hero without its classic marker.
	selhero_convertRequested = true;
	selhero_navigateYesNo = true;
}

bool SelheroListDeleteYesNo()
{
	selhero_navigateYesNo = selhero_isSavegame;

	return selhero_navigateYesNo;
}

void SelheroListSelect(size_t value)
{
	const Point uiPosition = GetUIRectangle().position;

	if (static_cast<std::size_t>(value) == selhero_SaveCount) {
		vecSelDlgItems.clear();
		// ed-3e: every new hero starts as a classic one, both checkboxes default to off.
		selhero_hardcore = false;
		selhero_expansion = false;

		const SDL_Rect rect1 = { (Sint16)(uiPosition.x + 242), (Sint16)(uiPosition.y + 211), 365, 33 };
		vecSelDlgItems.push_back(std::make_unique<UiArtText>(_("Choose Class").data(), rect1, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

		vecSelHeroDlgItems.clear();
		int itemH = 33;
		for (size_t i = 0; i < GetNumPlayerClasses(); ++i) {
			const auto heroClass = static_cast<HeroClass>(i);

			if (heroClass == HeroClass::Monk && !gbIsHellfire) {
				continue;
			}

			// ed-3e: the Bard and Barbarian classes are not part of this build.
			if (heroClass == HeroClass::Bard || heroClass == HeroClass::Barbarian) {
				continue;
			}

			const PlayerData &playerData = GetPlayerDataForClass(heroClass);
			vecSelHeroDlgItems.push_back(std::make_unique<UiListItem>(_(playerData.className), static_cast<int>(heroClass)));
		}
		if (vecSelHeroDlgItems.size() > 4)
			itemH = 26;
		const int itemY = static_cast<int>(246 + ((176 - std::min<size_t>(vecSelHeroDlgItems.size(), 6) * itemH) / 2));
		vecSelDlgItems.push_back(std::make_unique<UiList>(vecSelHeroDlgItems, std::min<size_t>(vecSelHeroDlgItems.size(), 6), uiPosition.x + 264, (uiPosition.y + itemY), 320, itemH, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiGold));

		const SDL_Rect rectScrollBar = { (Sint16)(uiPosition.x + 585), (Sint16)(uiPosition.y + 244), 25, 178 };
		vecSelDlgItems.push_back(std::make_unique<UiScrollbar>((*ArtScrollBarBackground)[0], (*ArtScrollBarThumb)[0], *ArtScrollBarArrow, rectScrollBar));

		const SDL_Rect rect2 = { (Sint16)(uiPosition.x + 279), (Sint16)(uiPosition.y + CreationButtonRowY), 140, 35 };
		vecSelDlgItems.push_back(std::make_unique<UiArtTextButton>(_("OK"), &UiFocusNavigationSelect, rect2, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

		const SDL_Rect rect3 = { (Sint16)(uiPosition.x + 429), (Sint16)(uiPosition.y + CreationButtonRowY), 144, 35 };
		vecSelDlgItems.push_back(std::make_unique<UiArtTextButton>(_("Cancel"), &UiFocusNavigationEsc, rect3, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

		AddHardcoreCheckbox(vecSelDlgItems);

		UiInitList(SelheroClassSelectorFocus, SelheroClassSelectorSelect, SelheroClassSelectorEsc, vecSelDlgItems, true);
		memset(&selhero_heroInfo.name, 0, sizeof(selhero_heroInfo.name));
		selhero_heroInfo.saveNumber = pfile_ui_get_first_unused_save_num();
		SelheroSetStats();
		title = selhero_isMultiPlayer ? _("New Multi Player Hero").data() : _("New Single Player Hero").data();
		selhero_isSavegame = false;
		return;
	}

	// ed-3e: an expert (hardcore) hero that died can never be played again. The save is kept
	// so the character stays visible (and deletable) in the list.
	if (selhero_heroInfo.dead) {
		RemoveSelHeroBackground();
		UiSelOkDialog(title, _("This hero died in expert mode and can no longer be played.").data(), false);
		AddSelHeroBackground();
		selhero_List_Init();
		return;
	}

	// ed-3e: an expansion hero needs the player's own Diablo II archives. The save is not lost,
	// it just cannot be opened until the two files are back.
	if (selhero_heroInfo.expansion && !Ed3eExpansionArtAvailable()) {
		RemoveSelHeroBackground();
		UiSelOkDialog(title, _("This hero is an expansion hero: put d2data.mpq and d2exp.mpq next to the game to play it.").data(), false);
		AddSelHeroBackground();
		selhero_List_Init();
		return;
	}

	if (selhero_heroInfo.hassaved) {
		// ed-3e: an existing save is always continued, there is no new game prompt.
		SelheroLoadSelect(0);
		return;
	}

	SelheroLoadSelect(1);
}

void SelheroListEsc()
{
	UiInitList_clear();

	selhero_endMenu = true;
	selhero_result = SELHERO_PREVIOUS;
}

void SelheroClassSelectorFocus(size_t value)
{
	const auto heroClass = static_cast<HeroClass>(vecSelHeroDlgItems[value]->m_value);

	_uidefaultstats defaults;
	gfnHeroStats(heroClass, &defaults);

	selhero_heroInfo.level = 1;
	selhero_heroInfo.heroclass = heroClass;
	selhero_heroInfo.strength = defaults.strength;
	selhero_heroInfo.magic = defaults.magic;
	selhero_heroInfo.dexterity = defaults.dexterity;
	selhero_heroInfo.vitality = defaults.vitality;

	SelheroSetStats();
}

bool ShouldPrefillHeroName()
{
#if defined(PREFILL_PLAYER_NAME)
	return true;
#else
	return ControlMode != ControlTypes::KeyboardAndMouse;
#endif
}

void RemoveSelHeroBackground()
{
	vecSelHeroDialog.erase(vecSelHeroDialog.begin());
	ArtBackground = std::nullopt;
}

void AddSelHeroBackground()
{
	LoadBackgroundArt("ui_art\\selhero");
	vecSelHeroDialog.insert(vecSelHeroDialog.begin(),
	    std::make_unique<UiImageClx>((*ArtBackground)[0], MakeSdlRect(0, GetUIRectangle().position.y, 0, 0), UiFlags::AlignCenter));
}

void SelheroClassSelectorSelect(size_t value)
{
	auto hClass = static_cast<HeroClass>(vecSelHeroDlgItems[value]->m_value);
	if (gbIsSpawn && (hClass == HeroClass::Rogue || hClass == HeroClass::Sorcerer || (hClass == HeroClass::Bard && !HaveBardAssets()))) {
		RemoveSelHeroBackground();
		UiSelOkDialog(nullptr, _("The Rogue and Sorcerer are only available in the full retail version of Diablo. Visit https://www.gog.com/game/diablo to purchase.").data(), false);
		AddSelHeroBackground();
		SelheroListSelect(selhero_SaveCount);
		return;
	}

	const Point uiPosition = GetUIRectangle().position;

	title = selhero_isMultiPlayer ? _("New Multi Player Hero").data() : _("New Single Player Hero").data();
	memset(selhero_heroInfo.name, '\0', sizeof(selhero_heroInfo.name));
	if (ShouldPrefillHeroName())
		strcpy(selhero_heroInfo.name, SelheroGenerateName(selhero_heroInfo.heroclass));
	vecSelDlgItems.clear();
	const SDL_Rect rect1 = { (Sint16)(uiPosition.x + 242), (Sint16)(uiPosition.y + 211), 365, 33 };
	vecSelDlgItems.push_back(std::make_unique<UiArtText>(_("Enter Name").data(), rect1, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

	const SDL_Rect rect2 = { (Sint16)(uiPosition.x + 265), (Sint16)(uiPosition.y + 317), 320, 33 };
	vecSelDlgItems.push_back(std::make_unique<UiEdit>(_("Enter Name"), selhero_heroInfo.name, 15, false, rect2, UiFlags::FontSize24 | UiFlags::ColorUiGold));

	const SDL_Rect rect3 = { (Sint16)(uiPosition.x + 279), (Sint16)(uiPosition.y + CreationButtonRowY), 140, 35 };
	vecSelDlgItems.push_back(std::make_unique<UiArtTextButton>(_("OK"), &UiFocusNavigationSelect, rect3, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	const SDL_Rect rect4 = { (Sint16)(uiPosition.x + 429), (Sint16)(uiPosition.y + CreationButtonRowY), 144, 35 };
	vecSelDlgItems.push_back(std::make_unique<UiArtTextButton>(_("Cancel"), &UiFocusNavigationEsc, rect4, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	AddHardcoreCheckbox(vecSelDlgItems);

	UiInitList(nullptr, SelheroNameSelect, SelheroNameEsc, vecSelDlgItems);
}

void SelheroClassSelectorEsc()
{
	vecSelDlgItems.clear();
	vecSelHeroDlgItems.clear();

	if (selhero_SaveCount != 0) {
		selhero_List_Init();
		return;
	}

	SelheroListEsc();
}

void SelheroNameSelect(size_t /*value*/)
{
	// only check names in multiplayer, we don't care about them in single
	if (selhero_isMultiPlayer && !UiValidPlayerName(selhero_heroInfo.name)) {
		RemoveSelHeroBackground();
		UiSelOkDialog(title, _("Invalid name. A name cannot contain spaces, reserved characters, or reserved words.\n").data(), false);
		AddSelHeroBackground();
	} else {
		// ed-3e: the expert and expansion flags belong to the hero that is about to be created.
		selhero_heroInfo.hardcore = selhero_hardcore;
		selhero_heroInfo.expansion = selhero_expansion && selhero_expansionVisible;
		selhero_heroInfo.dead = false;
		if (gfnHeroCreate(&selhero_heroInfo)) {
			SelheroLoadSelect(1);
			return;
		}
		UiErrorOkDialog(_(/* TRANSLATORS: Error Message */ "Unable to create character."), vecSelHeroDialog);
	}

	memset(selhero_heroInfo.name, '\0', sizeof(selhero_heroInfo.name));
	SelheroClassSelectorSelect(0);
}

void SelheroNameEsc()
{
	SelheroListSelect(selhero_SaveCount);
}

void SelheroLoadFocus(size_t value)
{
}

void SelheroLoadSelect(size_t value)
{
	UiInitList_clear();
	selhero_endMenu = true;
	if (vecSelHeroDlgItems[value]->m_value == 0) {
		selhero_result = SELHERO_CONTINUE;
		return;
	}

	// ed-3e: the difficulty is chosen by the ed-3e dialog after the hero selection.

	selhero_result = SELHERO_NEW_DUNGEON;
}

const char *SelheroGenerateName(HeroClass heroClass)
{
	static const char *const Names[6][10] = {
		{
		    // Warrior
		    "Aidan",
		    "Qarak",
		    "Born",
		    "Cathan",
		    "Halbu",
		    "Lenalas",
		    "Maximus",
		    "Vane",
		    "Myrdgar",
		    "Rothat",
		},
		{
		    // Rogue
		    "Moreina",
		    "Akara",
		    "Kashya",
		    "Flavie",
		    "Divo",
		    "Oriana",
		    "Iantha",
		    "Shikha",
		    "Basanti",
		    "Elexa",
		},
		{
		    // Sorcerer
		    "Jazreth",
		    "Drognan",
		    "Armin",
		    "Fauztin",
		    "Jere",
		    "Kazzulk",
		    "Ranslor",
		    "Sarnakyle",
		    "Valthek",
		    "Horazon",
		},
		{
		    // Monk
		    "Akyev",
		    "Dvorak",
		    "Kekegi",
		    "Kharazim",
		    "Mikulov",
		    "Shenlong",
		    "Vedenin",
		    "Vhalit",
		    "Vylnas",
		    "Zhota",
		},
		{
		    // Bard (uses Rogue names)
		    "Moreina",
		    "Akara",
		    "Kashya",
		    "Flavie",
		    "Divo",
		    "Oriana",
		    "Iantha",
		    "Shikha",
		    "Basanti",
		    "Elexa",
		},
		{
		    // Barbarian
		    "Alaric",
		    "Barloc",
		    "Egtheow",
		    "Guthlaf",
		    "Heorogar",
		    "Hrothgar",
		    "Oslaf",
		    "Qual-Kehk",
		    "Ragnar",
		    "Ulf",
		},
	};

	const int iRand = rand() % 10;

	return Names[static_cast<std::size_t>(heroClass) % 6][iRand];
}

} // namespace

void selhero_Init()
{
	AddSelHeroBackground();
	UiAddLogo(&vecSelHeroDialog);
	LoadScrollBar();

	selhero_SaveCount = 0;
	gfnHeroInfo(SelHeroGetHeroInfo);
	std::reverse(selhero_heros, selhero_heros + selhero_SaveCount);

	const Point uiPosition = GetUIRectangle().position;

	vecSelDlgItems.clear();
	SDL_Rect rect = MakeSdlRect(uiPosition.x + 24, uiPosition.y + 161, 590, 35);
	vecSelHeroDialog.push_back(std::make_unique<UiArtText>(&title, rect, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

	rect = MakeSdlRect(uiPosition.x + 30, uiPosition.y + 211, 180, 76);
	auto heroImg = std::make_unique<UiImageClx>(UiGetHeroDialogSprite(0), rect, UiFlags::None);
	SELHERO_DIALOG_HERO_IMG = heroImg.get();
	vecSelHeroDialog.push_back(std::move(heroImg));

	const UiFlags labelFlags = UiFlags::FontSize12 | UiFlags::ColorUiSilverDark | UiFlags::AlignRight;
	const UiFlags valueFlags = UiFlags::FontSize12 | UiFlags::ColorUiSilverDark | UiFlags::AlignCenter;
	// ed-3e: the stats block is centred inside the panel.
	const int labelX = uiPosition.x + 9;
	const int valueX = uiPosition.x + 129;
	const int labelWidth = 110;
	const int valueWidth = 40;
	const int statHeight = 21;

	vecSelHeroDialog.push_back(std::make_unique<UiArtText>(_("Level:").data(), MakeSdlRect(labelX, uiPosition.y + 323, labelWidth, statHeight), labelFlags));
	vecSelHeroDialog.push_back(std::make_unique<UiArtText>(textStats[0], MakeSdlRect(valueX, uiPosition.y + 323, valueWidth, statHeight), valueFlags));

	const char *statLabels[] {
		_("Strength:").data(), _("Magic:").data(), _("Dexterity:").data(), _("Vitality:").data(),
#ifdef _DEBUG
		_("Savegame:").data()
#endif
	};
	int statY = uiPosition.y + 358;
	for (size_t i = 0; i < sizeof(statLabels) / sizeof(statLabels[0]); ++i) {
		vecSelHeroDialog.push_back(std::make_unique<UiArtText>(statLabels[i], MakeSdlRect(labelX, statY, labelWidth, statHeight), labelFlags));
		vecSelHeroDialog.push_back(std::make_unique<UiArtText>(textStats[i + 1], MakeSdlRect(valueX, statY, valueWidth, statHeight), valueFlags));
		statY += statHeight;
	}
}

void selhero_List_Init()
{
	const Point uiPosition = GetUIRectangle().position;

	size_t selectedItem = 0;
	vecSelDlgItems.clear();
	selhero_hardcoreVisible = false;

	const SDL_Rect rect1 = { (Sint16)(uiPosition.x + 242), (Sint16)(uiPosition.y + 211), 365, 33 };
	vecSelDlgItems.push_back(std::make_unique<UiArtText>(_("Select Hero").data(), rect1, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver, 3));

	vecSelHeroDlgItems.clear();
	bool hasKnownSelection = false;
	for (std::size_t i = 0; i < selhero_SaveCount; i++) {
		// ed-3e: expert heroes and dead heroes are marked in the list.
		// ed-3e: the earned title goes in front of the name, the expert marker stays behind it.
		const bool femaleHero = selhero_heros[i].heroclass == HeroClass::Rogue || selhero_heros[i].heroclass == HeroClass::Bard;
		std::string displayName = Ed3eTitledName(selhero_heros[i].name, static_cast<Ed3eTitleRank>(selhero_heros[i].titleRank), femaleHero, selhero_heros[i].expansion);
		// ed-3e: classic (no mercenary, gems, sockets or cow level) and expert are independent, so
		// a hero that is both gets a single combined marker instead of two that look like a
		// contradiction.
		if (!selhero_heros[i].expansion && selhero_heros[i].hardcore)
			StrAppend(displayName, " ", _("[Classic·Hardcore]"));
		else if (!selhero_heros[i].expansion)
			StrAppend(displayName, " ", _("[Classic]"));
		else if (selhero_heros[i].hardcore)
			StrAppend(displayName, " ", _("[Hardcore]"));
		if (selhero_heros[i].dead)
			StrAppend(displayName, " ", _("[Dead]"));
		vecSelHeroDlgItems.push_back(std::make_unique<UiListItem>(std::move(displayName), static_cast<int>(i)));
		if (selhero_heros[i].saveNumber == selhero_heroInfo.saveNumber) {
			selectedItem = i;
			hasKnownSelection = true;
		}
	}
	vecSelHeroDlgItems.push_back(std::make_unique<UiListItem>(_("New Hero"), static_cast<int>(selhero_SaveCount)));

	vecSelDlgItems.push_back(std::make_unique<UiList>(vecSelHeroDlgItems, 6, uiPosition.x + 265, (uiPosition.y + 256), 320, 26, UiFlags::AlignCenter | UiFlags::FontSize24 | UiFlags::ColorUiGold));

	const SDL_Rect rect2 = { (Sint16)(uiPosition.x + 585), (Sint16)(uiPosition.y + 244), 25, 178 };
	vecSelDlgItems.push_back(std::make_unique<UiScrollbar>((*ArtScrollBarBackground)[0], (*ArtScrollBarThumb)[0], *ArtScrollBarArrow, rect2));

	const SDL_Rect rect3 = { (Sint16)(uiPosition.x + 239), (Sint16)(uiPosition.y + 429), 120, 35 };
	vecSelDlgItems.push_back(std::make_unique<UiArtTextButton>(_("OK"), &UiFocusNavigationSelect, rect3, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	const SDL_Rect rect4 = { (Sint16)(uiPosition.x + 364), (Sint16)(uiPosition.y + 429), 120, 35 };
	auto setlistDialogDeleteButton = std::make_unique<UiArtTextButton>(_("Delete"), &SelheroUiFocusNavigationYesNo, rect4, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiSilver | UiFlags::ElementDisabled);
	SELLIST_DIALOG_DELETE_BUTTON = setlistDialogDeleteButton.get();
	vecSelDlgItems.push_back(std::move(setlistDialogDeleteButton));

	const SDL_Rect rect5 = { (Sint16)(uiPosition.x + 489), (Sint16)(uiPosition.y + 429), 144, 35 };
	vecSelDlgItems.push_back(std::make_unique<UiArtTextButton>(_("Cancel"), &UiFocusNavigationEsc, rect5, UiFlags::AlignCenter | UiFlags::FontSize30 | UiFlags::ColorUiGold));

	// ed-3e: a classic hero can become an expansion hero once the Diablo II archives are there.
	// Without the archives the option does not exist at all, so the button is not added.
	if (Ed3eExpansionArtAvailable()) {
		// The label is a fixed buffer: the button has to be labelled while the dialog greys it out,
		// so it is written once here and only the enabled state changes with the selection.
		CopyUtf8(selhero_convertLabel, _("Convert to expansion"), sizeof(selhero_convertLabel));
		const SDL_Rect convertRect = { (Sint16)(uiPosition.x + 239), (Sint16)(uiPosition.y + 464), 394, 16 };
		auto convertButton = std::make_unique<UiArtTextButton>(selhero_convertLabel, &SelheroConvertToExpansion, convertRect, UiFlags::AlignCenter | UiFlags::FontSize12 | UiFlags::ColorUiSilver | UiFlags::ElementDisabled);
		SELLIST_DIALOG_CONVERT_BUTTON = convertButton.get();
		vecSelDlgItems.push_back(std::move(convertButton));
	}

	UiInitList(SelheroListFocus, SelheroListSelect, SelheroListEsc, vecSelDlgItems, false, nullptr, SelheroListDeleteYesNo, selectedItem);
	// The list gets focus lazily, so the conversion button is set up for the hero that is already
	// selected instead of waiting for the first focus change.
	selhero_isSavegame = hasKnownSelection;
	SelheroUpdateConvertButton();
	if (selhero_isMultiPlayer) {
		title = _("Multi Player Characters").data();
	} else {
		title = _("Single Player Characters").data();
	}
}

static void UiSelHeroDialog(
    bool (*fninfo)(bool (*fninfofunc)(_uiheroinfo *)),
    bool (*fncreate)(_uiheroinfo *),
    void (*fnstats)(HeroClass, _uidefaultstats *),
    bool (*fnremove)(_uiheroinfo *),
    _selhero_selections *dlgresult,
    uint32_t *saveNumber)
{
	do {
		gfnHeroInfo = fninfo;
		gfnHeroCreate = fncreate;
		gfnHeroStats = fnstats;
		selhero_result = *dlgresult;

		selhero_navigateYesNo = false;

		selhero_Init();

		if (selhero_SaveCount != 0) {
			selhero_heroInfo = {};
			// Search last used save and remember it as selected item
			for (size_t i = 0; i < selhero_SaveCount; i++) {
				if (selhero_heros[i].saveNumber == *saveNumber) {
					memcpy(&selhero_heroInfo, &selhero_heros[i], sizeof(selhero_heroInfo));
					break;
				}
			}
			selhero_List_Init();
		} else {
			SelheroListSelect(selhero_SaveCount);
		}

		selhero_endMenu = false;
		while (!selhero_endMenu && !selhero_navigateYesNo) {
			UiClearScreen();
			UiRenderItems(vecSelHeroDialog);
			RenderDifficultyIndicators();
			RenderHardcoreCheckbox();
			UiPollAndRender();
		}
		SelheroFree();
		selhero_hardcoreVisible = false;
		selhero_expansionVisible = false;

		if (selhero_navigateYesNo) {
			if (selhero_convertRequested) {
				// ed-3e: converting changes the save for good, so it is confirmed first. The
				// dialog runs here, after the list was freed, exactly like the delete dialog below.
				selhero_convertRequested = false;
				*saveNumber = selhero_heroInfo.saveNumber;
				char dialogTitle[128];
				char dialogText[256];
				CopyUtf8(dialogTitle, _("Convert to expansion"), sizeof(dialogTitle));
				strcpy(dialogText, FormatRuntime(_("Convert \"{:s}\" to an expansion hero?\n\nOnly expansion heroes can use the mercenary, gems, runes, item sockets, the cow level and the combine window. The conversion cannot be undone."), selhero_heroInfo.name).c_str());
				if (UiSelHeroYesNoDialog(dialogTitle, dialogText)
				    && !pfile_ui_set_hero_expansion(&selhero_heroInfo, true))
					LogError("ed-3e: could not convert save {} to an expansion hero", selhero_heroInfo.saveNumber);
			} else {
				char dialogTitle[128];
				char dialogText[256];
				if (selhero_isMultiPlayer) {
					CopyUtf8(dialogTitle, _("Delete Multi Player Hero"), sizeof(dialogTitle));
				} else {
					CopyUtf8(dialogTitle, _("Delete Single Player Hero"), sizeof(dialogTitle));
				}
				strcpy(dialogText, FormatRuntime(_("Are you sure you want to delete the character \"{:s}\"?"), selhero_heroInfo.name).c_str());

				if (UiSelHeroYesNoDialog(dialogTitle, dialogText))
					fnremove(&selhero_heroInfo);
			}
		}
	} while (selhero_navigateYesNo);

	*dlgresult = selhero_result;
	*saveNumber = selhero_heroInfo.saveNumber;
}

void UiSelHeroSingDialog(
    bool (*fninfo)(bool (*fninfofunc)(_uiheroinfo *)),
    bool (*fncreate)(_uiheroinfo *),
    bool (*fnremove)(_uiheroinfo *),
    void (*fnstats)(HeroClass, _uidefaultstats *),
    _selhero_selections *dlgresult,
    uint32_t *saveNumber,
    _difficulty *difficulty)
{
	selhero_isMultiPlayer = false;
	UiSelHeroDialog(fninfo, fncreate, fnstats, fnremove, dlgresult, saveNumber);
	*difficulty = nDifficulty;
}

void UiSelHeroMultDialog(
    bool (*fninfo)(bool (*fninfofunc)(_uiheroinfo *)),
    bool (*fncreate)(_uiheroinfo *),
    bool (*fnremove)(_uiheroinfo *),
    void (*fnstats)(HeroClass, _uidefaultstats *),
    _selhero_selections *dlgresult,
    uint32_t *saveNumber)
{
	selhero_isMultiPlayer = true;
	UiSelHeroDialog(fninfo, fncreate, fnstats, fnremove, dlgresult, saveNumber);
}

} // namespace devilution
