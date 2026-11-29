/**
 * @file mercenary_entity.cpp
 *
 * ed-3e mercenary world entity. The mercenary is a standalone Player object
 * (not part of Players[]) so it can reuse the player sprites, animations and
 * item code without touching the network player slots.
 */
#include "ed3e/mercenary_entity.hpp"

#include "diablo.h"
#include "ed3e/mercenary.hpp"
#include "levels/gendung.h"
#include "player.h"
#include "tables/playerdat.hpp"

namespace devilution {

namespace {

Player MercenaryPlayer;
bool MercenarySpawned = false;

HeroClass ClassForMercenary(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior:
		return HeroClass::Warrior;
	case MercenaryClass::Rogue:
		return HeroClass::Rogue;
	case MercenaryClass::Sorcerer:
		return HeroClass::Sorcerer;
	}
	return HeroClass::Warrior;
}

/** @brief Places the mercenary on the first walkable tile next to the player. */
void PlaceNearPlayer()
{
	Player &merc = MercenaryPlayer;
	const Point base = MyPlayer->position.tile;

	static const Displacement Offsets[] = {
		{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }
	};

	for (const Displacement &offset : Offsets) {
		const Point candidate = base + offset;
		if (PosOkPlayer(*MyPlayer, candidate)) {
			merc.position.tile = candidate;
			merc.position.future = candidate;
			merc.position.old = candidate;
			merc.position.last = candidate;
			return;
		}
	}

	merc.position.tile = base;
	merc.position.future = base;
	merc.position.old = base;
	merc.position.last = base;
}

} // namespace

bool IsMercenarySpawned()
{
	return MercenarySpawned;
}

Player &GetMercenaryPlayer()
{
	return MercenaryPlayer;
}

void RemoveMercenaryEntity()
{
	MercenarySpawned = false;
}

void UpdateMercenaryEntity()
{
	if (!MercenaryStateData.hired || MyPlayerIsDead) {
		MercenarySpawned = false;
		return;
	}

	Player &merc = MercenaryPlayer;

	if (!MercenarySpawned) {
		merc = Player {};
		merc._pClass = ClassForMercenary(MercenaryStateData.activeClass);
		merc.plractive = true;
		merc._pdir = Direction::South;
		merc._pmode = PM_STAND;
		merc.position.tile = MyPlayer->position.tile;
		merc.position.future = merc.position.tile;
		merc.position.old = merc.position.tile;
		merc.position.last = merc.position.tile;
		merc.setLevel(MyPlayer->plrlevel);
		InitPlayerGFX(merc);
		SetPlrAnims(merc);
		NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
		PlaceNearPlayer();
		MercenarySpawned = true;
	}

	// Follow the player across levels and long distances.
	if (leveltype != DTYPE_TOWN && merc.plrlevel != MyPlayer->plrlevel) {
		merc.setLevel(MyPlayer->plrlevel);
		PlaceNearPlayer();
	} else if (merc.position.tile.WalkingDistance(MyPlayer->position.tile) > 12) {
		PlaceNearPlayer();
	}
}

} // namespace devilution
