/**
 * @file portal.cpp
 *
 * Implementation of functionality for handling town portals.
 */
#include "portal.h"

#include "lighting.h"
#include "missiles.h"
#include "multi.h"
#include "ed3e/cow_level.hpp"
#include "levels/gendung.h"
#include "msg.h"
#include "player.h"
#include "tables/misdat.h"

namespace devilution {

/** In-game state of portals. */
Portal Portals[MAXPORTAL];

namespace {

/** Current portal number (a portal array index). */
size_t portalindex;

/**
 * @brief ed-3e: the portal tile the player clicked, waiting for the hero to walk onto it.
 *
 * A plain tile walk never enters a portal any more; only a click (or a controller click, which
 * walks there) does. The kind and owner are captured at click time because the missile itself may
 * disappear (town portals expire) while the hero is still walking.
 */
enum class PortalClickKind {
	None,
	TownPortal,
	CowEnter,
	CowExit,
};

Point ClickedPortalTile;
PortalClickKind ClickedKind = PortalClickKind::None;
int ClickedPortalOwner = -1;

bool FindPortalAt(Point position, PortalClickKind &kind, int &owner)
{
	for (const Missile &missile : Missiles) {
		if (missile.position.tile != position)
			continue;
		if (missile._mitype == MissileID::TownPortal) {
			// A town portal sharing the tile wins: it leads back exactly where the town side of the
			// portal is, which is where the hero entered the cow level from.
			kind = PortalClickKind::TownPortal;
			owner = missile._misource;
			return true;
		}
		if (missile._mitype == MissileID::RedPortal) {
			if (Ed3eIsCowExitPosition(position)) {
				kind = PortalClickKind::CowExit;
				owner = -1;
				return true;
			}
			if (Ed3eIsCowPortalPosition(position)) {
				kind = PortalClickKind::CowEnter;
				owner = -1;
				return true;
			}
		}
	}
	return false;
}

void ActivateClickedPortal(Player &player)
{
	const PortalClickKind kind = ClickedKind;
	const int owner = ClickedPortalOwner;
	CancelPortalClick();

	switch (kind) {
	case PortalClickKind::TownPortal:
		if (owner < 0 || owner >= MAXPORTAL || !Portals[owner].open)
			return;
		NetSendCmdParam1(true, CMD_WARP, owner);
		player._pmode = PM_NEWLVL;
		break;
	case PortalClickKind::CowEnter:
		Ed3eEnterCowLevel();
		break;
	case PortalClickKind::CowExit:
		Ed3eLeaveCowLevel();
		break;
	case PortalClickKind::None:
		break;
	}
}

} // namespace

bool TryClickPortal(Player &player, Point position)
{
	PortalClickKind kind = PortalClickKind::None;
	int owner = -1;
	if (!FindPortalAt(position, kind, owner))
		return false;

	ClickedPortalTile = position;
	ClickedKind = kind;
	ClickedPortalOwner = owner;
	if (player.position.tile == position)
		ActivateClickedPortal(player);
	return true;
}

void PortalClickTick(Player &player)
{
	if (ClickedKind == PortalClickKind::None)
		return;
	// The click starts a normal walk; any later click, movement command or level change cancels it
	// (see CancelPortalClick() callers). Reaching the tile finishes the portal use.
	if (player.position.tile == ClickedPortalTile)
		ActivateClickedPortal(player);
}

void CancelPortalClick()
{
	ClickedKind = PortalClickKind::None;
	ClickedPortalOwner = -1;
}

namespace {

/** Coordinate of each player's portal in town. */
Point PortalTownPosition[MAXPORTAL] = {
	{ 57, 40 },
	{ 59, 40 },
	{ 61, 40 },
	{ 63, 40 },
};

} // namespace

void InitPortals()
{
	CancelPortalClick();
	for (auto &portal : Portals) {
		portal.open = false;
	}
}

void SetPortalStats(int i, bool o, Point position, int lvl, dungeon_type lvltype, bool isSetLevel)
{
	Portals[i].open = o;
	Portals[i].position = position;
	Portals[i].level = lvl;
	Portals[i].ltype = lvltype;
	Portals[i].setlvl = isSetLevel;
}

void AddPortalMissile(const Player &player, Point position, bool sync)
{
	auto *missile = AddMissile({ 0, 0 }, position, Direction::South, MissileID::TownPortal, TARGET_MONSTERS, player, 0, 0, /*parent=*/nullptr, SfxID::None);
	if (missile != nullptr) {
		// Don't show portal opening animation if we sync existing portals
		if (sync)
			missile->setFrameGroup<PortalFrame>(PortalFrame::Idle);

		if (leveltype != DTYPE_TOWN)
			missile->_mlid = AddLight(missile->position.tile, 15);
	}
}

void SyncPortals()
{
	for (int i = 0; i < MAXPORTAL; i++) {
		if (!Portals[i].open)
			continue;
		const Player &player = Players[i];
		if (leveltype == DTYPE_TOWN)
			AddPortalMissile(player, PortalTownPosition[i], true);
		else {
			int lvl = currlevel;
			if (setlevel)
				lvl = setlvlnum;
			if (Portals[i].level == lvl && Portals[i].setlvl == setlevel)
				AddPortalMissile(player, Portals[i].position, true);
		}
	}
}

void AddPortalInTown(const Player &player)
{
	AddPortalMissile(player, PortalTownPosition[player.getId()], false);
}

void ActivatePortal(const Player &player, Point position, int lvl, dungeon_type dungeonType, bool isSetLevel)
{
	Portal &portal = Portals[player.getId()];
	portal.open = true;

	if (lvl != 0) {
		portal.position = position;
		portal.level = lvl;
		portal.ltype = dungeonType;
		portal.setlvl = isSetLevel;
	}
}

void DeactivatePortal(const Player &player)
{
	Portals[player.getId()].open = false;
}

bool PortalOnLevel(const Player &player)
{
	const Portal &portal = Portals[player.getId()];
	if (portal.setlvl == setlevel && portal.level == (setlevel ? static_cast<int>(setlvlnum) : currlevel))
		return true;

	return leveltype == DTYPE_TOWN;
}

void RemovePortalMissile(const Player &player)
{
	const size_t id = player.getId();
	Missiles.remove_if([id](Missile &missile) {
		if (missile._mitype == MissileID::TownPortal && missile._misource == static_cast<int>(id)) {
			dFlags[missile.position.tile.x][missile.position.tile.y] &= ~DungeonFlag::Missile;

			if (Portals[id].level != 0)
				AddUnLight(missile._mlid);

			return true;
		}
		return false;
	});
}

void SetCurrentPortal(size_t p)
{
	portalindex = p;
}

void GetPortalLevel()
{
	// ed-3e: the cow level borrows the town tileset, but a portal cast there still leads back to
	// town, exactly like one cast in a dungeon.
	if (leveltype != DTYPE_TOWN || Ed3eInCowLevel()) {
		setlevel = false;
		currlevel = 0;
		MyPlayer->setLevel(0);
		leveltype = DTYPE_TOWN;
		return;
	}

	if (Portals[portalindex].setlvl) {
		setlevel = true;
		setlvlnum = (_setlevels)Portals[portalindex].level;
		currlevel = Portals[portalindex].level;
		MyPlayer->setLevel(setlvlnum);
		setlvltype = leveltype = Portals[portalindex].ltype;
	} else {
		setlevel = false;
		currlevel = Portals[portalindex].level;
		MyPlayer->setLevel(currlevel);
		leveltype = Portals[portalindex].ltype;
	}

	if (portalindex == MyPlayerId) {
		// ed-3e: using a town portal consumes it, the cow level included. The cow level has its own
		// permanent red door, so a used blue door must not survive inside it (it used to stay open
		// and reappear on the spot where the hero cast it).
		if (Portals[portalindex].setlvl && Portals[portalindex].level == SL_COW) {
			// If the hero leaves the cow level through the red door, put them back at the town side
			// of the blue door they used to enter, not on the drunkard.
			Ed3eSetCowReturnPosition(PortalTownPosition[portalindex] + Displacement { 1, 1 });
		}
		NetSendCmd(true, CMD_DEACTIVATEPORTAL);
		DeactivatePortal(*MyPlayer);
	}
}

void GetPortalLvlPos()
{
	// ed-3e: a portal into the cow level must land on the tile it was cast on, even though the
	// cow level reports the town level type.
	if (leveltype == DTYPE_TOWN && !setlevel) {
		ViewPosition = PortalTownPosition[portalindex] + Displacement { 1, 1 };
	} else {
		ViewPosition = Portals[portalindex].position;

		if (portalindex != MyPlayerId) {
			ViewPosition.x++;
			ViewPosition.y++;
		}
	}
}

bool PosOkPortal(int lvl, Point position)
{
	for (auto &portal : Portals) {
		if (portal.open
		    && portal.level == lvl
		    && ((portal.position == position)
		        || (portal.position == position - Displacement { 1, 1 })))
			return true;
	}
	return false;
}

} // namespace devilution
