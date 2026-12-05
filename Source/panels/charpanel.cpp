#include "panels/charpanel.hpp"

#include <cstdint>
#include <expected>

#include <algorithm>
#include <string>

#include <function_ref.hpp>

#include "control/control.hpp"
#include "ed3e/mercenary.hpp"
#include "engine/load_clx.hpp"
#include "engine/render/clx_render.hpp"
#include "engine/render/text_render.hpp"
#include "panels/ui_panels.hpp"
#include "player.h"
#include "ed3e/titles.hpp"
#include "tables/playerdat.hpp"
#include "utils/algorithm/container.hpp"
#include "utils/display.h"
#include "utils/enum_traits.h"
#include "utils/format_int.hpp"
#include "utils/language.h"
#include "utils/status_macros.hpp"
#include "utils/str_cat.hpp"
#include "utils/surface_to_clx.hpp"

namespace devilution {

OptionalOwnedClxSpriteList pChrButtons;

namespace {

struct StyledText {
	UiFlags style;
	std::string text;
	int spacing = 1;
};

/**
 * @brief Which sheets an entry appears on.
 *
 * ed-3e: the mercenary sheet reuses the character sheet's artwork and layout, but
 * shows fewer fields (no experience, next level, gold, distributable points or mana).
 */
enum class PanelSheet : uint8_t {
	Player = 1,
	Mercenary = 2,
};

constexpr PanelSheet SheetBoth = static_cast<PanelSheet>(static_cast<uint8_t>(PanelSheet::Player) | static_cast<uint8_t>(PanelSheet::Mercenary));

struct PanelEntry {
	std::string label;
	Point position;
	int length;
	int labelLength; // max label's length - used for line wrapping
	PanelSheet sheet;
	std::optional<tl::function_ref<StyledText()>> statDisplayFunc;          // value on the character sheet
	std::optional<tl::function_ref<StyledText()>> mercenaryStatDisplayFunc; // value on the mercenary sheet
};

bool ShowsOnSheet(const PanelEntry &entry, bool mercenary)
{
	const auto mask = static_cast<uint8_t>(entry.sheet);
	return (mask & static_cast<uint8_t>(mercenary ? PanelSheet::Mercenary : PanelSheet::Player)) != 0;
}

bool HasValueOnSheet(const PanelEntry &entry, bool mercenary)
{
	return mercenary ? entry.mercenaryStatDisplayFunc.has_value() : entry.statDisplayFunc.has_value();
}

UiFlags GetBaseStatColor(CharacterAttribute attr)
{
	UiFlags style = UiFlags::ColorWhite;
	if (InspectPlayer->GetBaseAttributeValue(attr) == InspectPlayer->GetMaximumAttributeValue(attr))
		style = UiFlags::ColorWhitegold;
	return style;
}

UiFlags GetCurrentStatColor(CharacterAttribute attr)
{
	UiFlags style = UiFlags::ColorWhite;
	const int current = InspectPlayer->GetCurrentAttributeValue(attr);
	const int base = InspectPlayer->GetBaseAttributeValue(attr);
	if (current > base)
		style = UiFlags::ColorBlue;
	if (current < base)
		style = UiFlags::ColorRed;
	return style;
}

UiFlags GetValueColor(int value, bool flip = false)
{
	UiFlags style = UiFlags::ColorWhite;
	if (value > 0)
		style = (flip ? UiFlags::ColorRed : UiFlags::ColorBlue);
	if (value < 0)
		style = (flip ? UiFlags::ColorBlue : UiFlags::ColorRed);
	return style;
}

UiFlags GetMaxManaColor()
{
	if (HasAnyOf(InspectPlayer->_pIFlags, ItemSpecialEffect::NoMana))
		return UiFlags::ColorRed;
	return InspectPlayer->_pMaxMana > InspectPlayer->_pMaxManaBase ? UiFlags::ColorBlue : UiFlags::ColorWhite;
}

UiFlags GetMaxHealthColor()
{
	return InspectPlayer->_pMaxHP > InspectPlayer->_pMaxHPBase ? UiFlags::ColorBlue : UiFlags::ColorWhite;
}

std::pair<int, int> GetDamage()
{
	int damageMod = InspectPlayer->_pIBonusDamMod;
	if (InspectPlayer->InvBody[INVLOC_HAND_LEFT]._itype == ItemType::Bow && InspectPlayer->_pClass != HeroClass::Rogue) {
		damageMod += InspectPlayer->_pDamageMod / 2;
	} else {
		damageMod += InspectPlayer->_pDamageMod;
	}
	const int mindam = InspectPlayer->_pIMinDam + (InspectPlayer->_pIBonusDam * InspectPlayer->_pIMinDam / 100) + damageMod;
	const int maxdam = InspectPlayer->_pIMaxDam + (InspectPlayer->_pIBonusDam * InspectPlayer->_pIMaxDam / 100) + damageMod;
	return { mindam, maxdam };
}

StyledText GetResistInfo(int resist)
{
	UiFlags style = UiFlags::ColorBlue;
	if (resist == 0)
		style = UiFlags::ColorWhite;
	else if (resist < 0)
		style = UiFlags::ColorRed;
	else if (resist >= MaxResistance)
		style = UiFlags::ColorWhitegold;

	return { style, StrCat(resist, "%") };
}

/** @brief Colour of the mercenary's "now" attribute value, blue when items raise it. */
UiFlags GetMercenaryAttributeColor(CharacterAttribute attribute)
{
	const MercenaryAttributes base = GetActiveMercenaryAttributes();
	const MercenaryAttributes now = GetActiveMercenaryAttributesWithGear();
	const int baseValue = attribute == CharacterAttribute::Strength ? base.strength : attribute == CharacterAttribute::Magic ? base.magic : attribute == CharacterAttribute::Dexterity ? base.dexterity : base.vitality;
	const int nowValue = attribute == CharacterAttribute::Strength ? now.strength : attribute == CharacterAttribute::Magic ? now.magic : attribute == CharacterAttribute::Dexterity ? now.dexterity : now.vitality;
	if (nowValue > baseValue)
		return UiFlags::ColorBlue;
	if (nowValue < baseValue)
		return UiFlags::ColorRed;
	return UiFlags::ColorWhite;
}

constexpr int LeftColumnLabelX = 88;constexpr int TopRightLabelX = 211;
constexpr int RightColumnLabelX = 253;

constexpr int LeftColumnLabelWidth = 76;
constexpr int RightColumnLabelWidth = 68;

// Indices in `panelEntries`.
constexpr unsigned AttributeHeaderEntryIndices[2] = { 5, 6 };
constexpr unsigned GoldHeaderEntryIndex = 16;

PanelEntry panelEntries[] = {
	{ "", { 9, 14 }, 150, 0, SheetBoth,
	    []() { return StyledText { UiFlags::ColorWhite, Ed3eGetTitledPlayerName(*InspectPlayer) }; },
	    []() { return StyledText { UiFlags::ColorWhite, std::string(_("Mercenary")) }; } },
	{ "", { 161, 14 }, 149, 0, SheetBoth,
	    []() { return StyledText { UiFlags::ColorWhite, std::string(InspectPlayer->getClassName()) }; },
	    []() { return StyledText { UiFlags::ColorWhite, std::string(MercenaryClassName(MercenaryStateData.activeClass)) }; } },

	{ N_("Level"), { 57, 52 }, 57, 45, SheetBoth,
	    []() { return StyledText { UiFlags::ColorWhite, StrCat(InspectPlayer->getCharacterLevel()) }; },
	    []() { return StyledText { UiFlags::ColorWhite, StrCat(MercenaryLevel()) }; } },
	{ N_("Experience"), { TopRightLabelX, 52 }, 99, 91, PanelSheet::Player,
	    []() {
	        return StyledText { UiFlags::ColorWhite, FormatInteger(InspectPlayer->_pExperience) };
	    } },
	{ N_("Next level"), { TopRightLabelX, 80 }, 99, 198, PanelSheet::Player,
	    []() {
	        if (InspectPlayer->isMaxCharacterLevel()) {
		        return StyledText { UiFlags::ColorWhitegold, std::string(_("None")) };
	        }
	        const uint32_t nextExperienceThreshold = InspectPlayer->getNextExperienceThreshold();
	        return StyledText { UiFlags::ColorWhite, FormatInteger(nextExperienceThreshold) };
	    } },

	{ N_("Base"), { LeftColumnLabelX, /* set dynamically */ 0 }, 0, 44, SheetBoth, {}, {} },
	{ N_("Now"), { 135, /* set dynamically */ 0 }, 0, 44, SheetBoth, {}, {} },
	{ N_("Strength"), { LeftColumnLabelX, 135 }, 45, LeftColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetBaseStatColor(CharacterAttribute::Strength), StrCat(InspectPlayer->_pBaseStr) }; },
	    []() { return StyledText { UiFlags::ColorWhitegold, StrCat(GetActiveMercenaryAttributes().strength) }; } },
	{ "", { 135, 135 }, 45, 0, SheetBoth,
	    []() { return StyledText { GetCurrentStatColor(CharacterAttribute::Strength), StrCat(InspectPlayer->_pStrength) }; },
	    []() { return StyledText { GetMercenaryAttributeColor(CharacterAttribute::Strength), StrCat(GetActiveMercenaryAttributesWithGear().strength) }; } },
	{ N_("Magic"), { LeftColumnLabelX, 163 }, 45, LeftColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetBaseStatColor(CharacterAttribute::Magic), StrCat(InspectPlayer->_pBaseMag) }; },
	    []() { return StyledText { UiFlags::ColorWhitegold, StrCat(GetActiveMercenaryAttributes().magic) }; } },
	{ "", { 135, 163 }, 45, 0, SheetBoth,
	    []() { return StyledText { GetCurrentStatColor(CharacterAttribute::Magic), StrCat(InspectPlayer->_pMagic) }; },
	    []() { return StyledText { GetMercenaryAttributeColor(CharacterAttribute::Magic), StrCat(GetActiveMercenaryAttributesWithGear().magic) }; } },
	{ N_("Dexterity"), { LeftColumnLabelX, 191 }, 45, LeftColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetBaseStatColor(CharacterAttribute::Dexterity), StrCat(InspectPlayer->_pBaseDex) }; },
	    []() { return StyledText { UiFlags::ColorWhitegold, StrCat(GetActiveMercenaryAttributes().dexterity) }; } },
	{ "", { 135, 191 }, 45, 0, SheetBoth,
	    []() { return StyledText { GetCurrentStatColor(CharacterAttribute::Dexterity), StrCat(InspectPlayer->_pDexterity) }; },
	    []() { return StyledText { GetMercenaryAttributeColor(CharacterAttribute::Dexterity), StrCat(GetActiveMercenaryAttributesWithGear().dexterity) }; } },
	{ N_("Vitality"), { LeftColumnLabelX, 219 }, 45, LeftColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetBaseStatColor(CharacterAttribute::Vitality), StrCat(InspectPlayer->_pBaseVit) }; },
	    []() { return StyledText { UiFlags::ColorWhitegold, StrCat(GetActiveMercenaryAttributes().vitality) }; } },
	{ "", { 135, 219 }, 45, 0, SheetBoth,
	    []() { return StyledText { GetCurrentStatColor(CharacterAttribute::Vitality), StrCat(InspectPlayer->_pVitality) }; },
	    []() { return StyledText { GetMercenaryAttributeColor(CharacterAttribute::Vitality), StrCat(GetActiveMercenaryAttributesWithGear().vitality) }; } },
	{ N_("Points to distribute"), { LeftColumnLabelX, 248 }, 45, LeftColumnLabelWidth, PanelSheet::Player,
	    []() {
	        InspectPlayer->_pStatPts = std::min(CalcStatDiff(*InspectPlayer), InspectPlayer->_pStatPts);
	        return StyledText { UiFlags::ColorRed, (InspectPlayer->_pStatPts > 0 ? StrCat(InspectPlayer->_pStatPts) : "") };
	    } },

	{ N_("Gold"), { TopRightLabelX, /* set dynamically */ 0 }, 0, 98, PanelSheet::Player, {}, {} },
	{ "", { TopRightLabelX, 127 }, 99, 0, PanelSheet::Player,
	    []() { return StyledText { UiFlags::ColorWhite, FormatInteger(InspectPlayer->_pGold) }; } },

	{ N_("Armor class"), { RightColumnLabelX, 163 }, 57, RightColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetValueColor(InspectPlayer->_pIBonusAC), StrCat(InspectPlayer->GetArmor() + (InspectPlayer->getCharacterLevel() * 2)) }; },
	    []() { return StyledText { UiFlags::ColorWhite, StrCat(ComputeMercenaryStats().armor) }; } },
	{ N_("Chance To Hit"), { RightColumnLabelX, 191 }, 57, RightColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetValueColor(InspectPlayer->_pIBonusToHit), StrCat(InspectPlayer->InvBody[INVLOC_HAND_LEFT]._itype == ItemType::Bow ? InspectPlayer->GetRangedToHit() : InspectPlayer->GetMeleeToHit(), "%") }; },
	    []() { return StyledText { UiFlags::ColorWhite, StrCat(ComputeMercenaryStats().toHit, "%") }; } },
	{ N_("Damage"), { RightColumnLabelX, 219 }, 57, RightColumnLabelWidth, SheetBoth,
	    []() {
	        const auto [dmgMin, dmgMax] = GetDamage();
	        return StyledText { GetValueColor(InspectPlayer->_pIBonusDam), StrCat(dmgMin, "-", dmgMax) };
	    },
	    []() {
	        const MercenaryStats stats = ComputeMercenaryStats();
	        return StyledText { UiFlags::ColorWhite, StrCat(stats.minDamage, "-", stats.maxDamage) };
	    } },

	{ N_("Life"), { LeftColumnLabelX, 284 }, 45, LeftColumnLabelWidth, SheetBoth,
	    []() { return StyledText { GetMaxHealthColor(), StrCat(InspectPlayer->_pMaxHP.whole()) }; },
	    []() { return StyledText { UiFlags::ColorWhite, StrCat(ComputeMercenaryStats().maxHitPoints) }; } },
	{ "", { 135, 284 }, 45, 0, SheetBoth,
	    []() { return StyledText { (InspectPlayer->_pHitPoints != InspectPlayer->_pMaxHP ? UiFlags::ColorRed : GetMaxHealthColor()), StrCat(InspectPlayer->_pHitPoints.whole()) }; },
	    []() {
	        const int hitPoints = MercenaryHitPoints();
	        return StyledText { hitPoints != ComputeMercenaryStats().maxHitPoints ? UiFlags::ColorRed : UiFlags::ColorWhite, StrCat(hitPoints) };
	    } },
	{ N_("Mana"), { LeftColumnLabelX, 312 }, 45, LeftColumnLabelWidth, PanelSheet::Player,
	    []() { return StyledText { GetMaxManaColor(), StrCat(HasAnyOf(InspectPlayer->_pIFlags, ItemSpecialEffect::NoMana) ? 0 : InspectPlayer->_pMaxMana.whole()) }; } },
	{ "", { 135, 312 }, 45, 0, PanelSheet::Player,
	    []() { return StyledText { (InspectPlayer->_pMana != InspectPlayer->_pMaxMana ? UiFlags::ColorRed : GetMaxManaColor()), StrCat((HasAnyOf(InspectPlayer->_pIFlags, ItemSpecialEffect::NoMana) || InspectPlayer->hasNoMana()) ? 0 : InspectPlayer->_pMana.whole()) }; } },

	{ N_("Resist magic"), { RightColumnLabelX, 256 }, 57, RightColumnLabelWidth, SheetBoth,
	    []() { return GetResistInfo(InspectPlayer->_pMagResist); },
	    []() { return GetResistInfo(ComputeMercenaryStats().magicResistance); } },
	{ N_("Resist fire"), { RightColumnLabelX, 284 }, 57, RightColumnLabelWidth, SheetBoth,
	    []() { return GetResistInfo(InspectPlayer->_pFireResist); },
	    []() { return GetResistInfo(ComputeMercenaryStats().fireResistance); } },
	{ N_("Resist lightning"), { RightColumnLabelX, 313 }, 57, RightColumnLabelWidth, SheetBoth,
	    []() { return GetResistInfo(InspectPlayer->_pLghtResist); },
	    []() { return GetResistInfo(ComputeMercenaryStats().lightningResistance); } },
};

OptionalOwnedClxSpriteList Panel;
OptionalOwnedClxSpriteList MercenaryPanel;

constexpr int PanelFieldHeight = 24;
constexpr int PanelFieldPaddingTop = 3;
constexpr int PanelFieldPaddingBottom = 3;
constexpr int PanelFieldPaddingSide = 5;
constexpr int PanelFieldInnerHeight = PanelFieldHeight - PanelFieldPaddingTop - PanelFieldPaddingBottom;

void DrawPanelField(const Surface &out, Point pos, int len, ClxSprite left, ClxSprite middle, ClxSprite right)
{
	RenderClxSprite(out, left, pos);
	pos.x += left.width();
	len -= left.width() + right.width();
	RenderClxSprite(out.subregion(pos.x, pos.y, len, middle.height()), middle, Point { 0, 0 });
	pos.x += len;
	RenderClxSprite(out, right, pos);
}

void DrawShadowString(const Surface &out, const PanelEntry &entry)
{
	if (entry.label.empty())
		return;

	constexpr int Spacing = 0;
	const std::string_view textStr = LanguageTranslate(entry.label);
	std::string_view text;
	std::string wrapped;
	if (entry.labelLength > 0) {
		wrapped = WordWrapString(textStr, entry.labelLength, GameFont12, Spacing);
		text = wrapped;
	} else {
		text = textStr;
	}

	UiFlags style = UiFlags::VerticalCenter;

	Point labelPosition = entry.position;

	if (entry.length == 0) {
		style |= UiFlags::AlignCenter;
	} else {
		style |= UiFlags::AlignRight;
		labelPosition += Displacement { -entry.labelLength - (IsSmallFontTall() ? 2 : 3), 0 };
	}

	// If the text is less tall than the field, we center it vertically relative to the field.
	// Otherwise, we draw from the top of the field.
	const int textHeight = static_cast<int>((c_count(wrapped, '\n') + 1) * GetLineHeight(wrapped, GameFont12));
	const int labelHeight = std::max(PanelFieldHeight, textHeight);

	DrawString(out, text, { labelPosition + Displacement { -2, 2 }, { entry.labelLength, labelHeight } },
	    { .flags = style | UiFlags::ColorBlack, .spacing = Spacing });
	DrawString(out, text, { labelPosition, { entry.labelLength, labelHeight } },
	    { .flags = style | UiFlags::ColorWhite, .spacing = Spacing });
}

void DrawStatButtons(const Surface &out)
{
	if (InspectPlayer->_pStatPts > 0 && !IsInspectingPlayer()) {
		if (InspectPlayer->_pBaseStr < InspectPlayer->GetMaximumAttributeValue(CharacterAttribute::Strength))
			ClxDraw(out, GetPanelPosition(UiPanels::Character, { 137, 157 }), (*pChrButtons)[CharPanelButton[static_cast<size_t>(CharacterAttribute::Strength)] ? 2 : 1]);
		if (InspectPlayer->_pBaseMag < InspectPlayer->GetMaximumAttributeValue(CharacterAttribute::Magic))
			ClxDraw(out, GetPanelPosition(UiPanels::Character, { 137, 185 }), (*pChrButtons)[CharPanelButton[static_cast<size_t>(CharacterAttribute::Magic)] ? 4 : 3]);
		if (InspectPlayer->_pBaseDex < InspectPlayer->GetMaximumAttributeValue(CharacterAttribute::Dexterity))
			ClxDraw(out, GetPanelPosition(UiPanels::Character, { 137, 214 }), (*pChrButtons)[CharPanelButton[static_cast<size_t>(CharacterAttribute::Dexterity)] ? 6 : 5]);
		if (InspectPlayer->_pBaseVit < InspectPlayer->GetMaximumAttributeValue(CharacterAttribute::Vitality))
			ClxDraw(out, GetPanelPosition(UiPanels::Character, { 137, 242 }), (*pChrButtons)[CharPanelButton[static_cast<size_t>(CharacterAttribute::Vitality)] ? 8 : 7]);
	}
}

std::expected<OptionalOwnedClxSpriteList, std::string> BakeSheet(bool mercenary)
{
	ASSIGN_OR_RETURN(OptionalOwnedClxSpriteList background, LoadClxWithStatus("data\\charbg.clx"));
	OwnedSurface out((*background)[0].width(), (*background)[0].height());
	RenderClxSprite(out, (*background)[0], { 0, 0 });
	background = std::nullopt;

	ASSIGN_OR_RETURN(OwnedClxSpriteList boxLeft, LoadClxWithStatus("data\\boxleftend.clx"));
	ASSIGN_OR_RETURN(OwnedClxSpriteList boxMiddle, LoadClxWithStatus("data\\boxmiddle.clx"));
	ASSIGN_OR_RETURN(OwnedClxSpriteList boxRight, LoadClxWithStatus("data\\boxrightend.clx"));

	for (const PanelEntry &entry : panelEntries) {
		if (!ShowsOnSheet(entry, mercenary))
			continue;
		if (HasValueOnSheet(entry, mercenary))
			DrawPanelField(out, entry.position, entry.length, boxLeft[0], boxMiddle[0], boxRight[0]);
		DrawShadowString(out, entry);
	}

	return SurfaceToClx(out);
}

} // namespace

std::expected<void, std::string> LoadCharPanel()
{
	const bool isSmallFontTall = IsSmallFontTall();
	const int attributeHeadersY = isSmallFontTall ? 112 : 114;
	for (const unsigned i : AttributeHeaderEntryIndices) {
		panelEntries[i].position.y = attributeHeadersY;
	}
	panelEntries[GoldHeaderEntryIndex].position.y = isSmallFontTall ? 105 : 106;

	ASSIGN_OR_RETURN(OptionalOwnedClxSpriteList panel, BakeSheet(false));
	Panel = std::move(panel);
	ASSIGN_OR_RETURN(OptionalOwnedClxSpriteList mercenaryPanel, BakeSheet(true));
	MercenaryPanel = std::move(mercenaryPanel);
	return {};
}

void FreeCharPanel()
{
	Panel = std::nullopt;
	MercenaryPanel = std::nullopt;
}

void DrawChr(const Surface &out)
{
	const Point pos = GetPanelPosition(UiPanels::Character, { 0, 0 });
	RenderClxSprite(out, (*Panel)[0], pos);
	for (auto &entry : panelEntries) {
		if (entry.statDisplayFunc) {
			const StyledText tmp = (*entry.statDisplayFunc)();
			DrawString(
			    out,
			    tmp.text,
			    { entry.position + Displacement { pos.x + PanelFieldPaddingSide, pos.y + PanelFieldPaddingTop }, { entry.length - (PanelFieldPaddingSide * 2), PanelFieldInnerHeight } },
			    { .flags = UiFlags::KerningFitSpacing | UiFlags::AlignCenter | UiFlags::VerticalCenter | tmp.style });
		}
	}
	DrawStatButtons(out);
}

void DrawMercenaryChr(const Surface &out)
{
	if (!MercenaryPanel)
		return;

	const Point pos = GetPanelPosition(UiPanels::Character, { 0, 0 });
	RenderClxSprite(out, (*MercenaryPanel)[0], pos);
	for (auto &entry : panelEntries) {
		if (!entry.mercenaryStatDisplayFunc)
			continue;
		const StyledText tmp = (*entry.mercenaryStatDisplayFunc)();
		DrawString(
		    out,
		    tmp.text,
		    { entry.position + Displacement { pos.x + PanelFieldPaddingSide, pos.y + PanelFieldPaddingTop }, { entry.length - (PanelFieldPaddingSide * 2), PanelFieldInnerHeight } },
		    { .flags = UiFlags::KerningFitSpacing | UiFlags::AlignCenter | UiFlags::VerticalCenter | tmp.style });
	}
}

} // namespace devilution
