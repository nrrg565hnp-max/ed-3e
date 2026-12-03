/**
 * @file hardcore.cpp
 *
 * ed-3e expert (hardcore) mode. The flag travels inside the hero record (the reserved bytes
 * of PlayerPack), so it survives every save and it is available to the hero selection screen
 * without loading the game data.
 */
#include "ed3e/hardcore.hpp"

#include "gamemenu.h"
#include "game_mode.hpp"
#include "menu.h"
#include "pfile.h"
#include "utils/log.hpp"

namespace devilution {

bool Ed3eIsHardcoreHero(const Player &player)
{
	if (gbIsMultiplayer)
		return false;
	return player.pHardcore;
}

void Ed3eOnHeroDied()
{
	if (MyPlayer == nullptr || !Ed3eIsHardcoreHero(*MyPlayer))
		return;
	if (MyPlayer->pDead)
		return;

	// ed-3e: the death is permanent, so it has to reach the save immediately. Writing the
	// hero only is enough (a dead run never loads its game data again) and it keeps the
	// write short, which matters while the death animation is still running.
	MyPlayer->pDead = true;
	pfile_write_hero(/*writeGameData=*/false);
	LogInfo("ed-3e: expert hero died, save slot {} is marked as dead", gSaveNumber);
}

void Ed3eEndHardcoreRun()
{
	// ed-3e: restarting in town would revive the character, so the run ends here and the
	// player returns to the hero selection screen. The save stays on disk, marked as dead.
	LogInfo("ed-3e: expert hero died, the run is over (save slot {})", gSaveNumber);
	gamemenu_exit_game(false);
}

} // namespace devilution
