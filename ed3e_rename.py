import io
import re
import sys

ROOT = r'D:\dx-mod'


def patch(rel, old, new, count=1):
    path = ROOT + '\\' + rel
    text = io.open(path, encoding='utf-8').read()
    found = text.count(old)
    if found != count:
        raise SystemExit('%s: expected %d occurrence(s) of %r, found %d' % (rel, count, old[:60], found))
    io.open(path, 'w', encoding='utf-8', newline='').write(text.replace(old, new))
    print('patched', rel)


# --- branding: project / executable name -------------------------------------
patch('CMakeLists.txt', 'project(DevilutionX\n', 'project(ed-3e\n')
patch('CMakeLists.txt', 'set(BIN_TARGET devilutionx)', 'set(BIN_TARGET ed-3e)')

# --- branding: user data directory (%APPDATA%\diasurgical\ed3e) ---------------
patch('Source/utils/paths.cpp',
      'SDL_GetPrefPath("diasurgical", "devilution")',
      'SDL_GetPrefPath("diasurgical", "ed3e")', count=2)

# --- branding: multiplayer game id ------------------------------------------
patch('Source/diablo.h',
      'constexpr uint32_t GameIdDiabloFull = LoadBE32("DRTL");  // Diablo Retail (full game)',
      'constexpr uint32_t GameIdDiabloFull = LoadBE32("DRTL");  // Diablo Retail (full game)\n'
      'constexpr uint32_t GameIdEd3e = LoadBE32("ED3E");        // ed-3e (this build)')
patch('Source/diablo.cpp',
      'return gbIsSpawn ? GameIdDiabloSpawn : GameIdDiabloFull;',
      'return gbIsSpawn ? GameIdDiabloSpawn : GameIdEd3e;')

# --- no Hellfire: nothing loads or enables it -------------------------------
patch('Source/diablo.cpp', '''	bool wasHellfireDiscovered = false;
	if (!forceDiablo && !forceHellfire)
		wasHellfireDiscovered = (HaveHellfire() && *GetOptions().GameMode.gameMode == StartUpGameMode::Ask);
	bool enableHellfire = forceHellfire || wasHellfireDiscovered;
	if (!forceDiablo && *GetOptions().GameMode.gameMode == StartUpGameMode::Hellfire) { // Migrate legacy options
		GetOptions().GameMode.gameMode.SetValue(StartUpGameMode::Diablo);
		enableHellfire = true;
	}
	if (forceDiablo || enableHellfire) {
		GetOptions().Mods.SetHellfireEnabled(enableHellfire);
	}
''', '''	// ed-3e: no Hellfire. The hf*.mpq files may still sit next to the game, but
	// nothing loads them and the expansion cannot be enabled.
	const bool wasHellfireDiscovered = false;
	GetOptions().GameMode.gameMode.SetValue(StartUpGameMode::Diablo);
	GetOptions().Mods.SetHellfireEnabled(false);
''')

patch('Source/options.cpp', '''	if (HaveHellfire()) {
		modNames.insert("hf");
	}
''', '''	// ed-3e: the Hellfire data mod is never offered.
''')

# --- save compatibility: neither vanilla nor this build can read the other's -
patch('Source/pfile.cpp', '''#define PASSWORD_SPAWN_SINGLE "adslhfb1"
#define PASSWORD_SPAWN_MULTI "lshbkfg1"
#define PASSWORD_SINGLE "xrgyrkj1"
#define PASSWORD_MULTI "szqnlsk1"''', '''// ed-3e: save passwords are intentionally different from DevilutionX/Diablo so
// that neither build can read the other's save files.
#define PASSWORD_SPAWN_SINGLE "e3spwnsg"
#define PASSWORD_SPAWN_MULTI "e3spwnml"
#define PASSWORD_SINGLE "e3snglng"
#define PASSWORD_MULTI "e3multpl"''')

patch('Source/pfile.cpp', 'return modExtension.empty() ? std::string_view("sv") : modExtension;',
      'return modExtension.empty() ? std::string_view("e3s") : modExtension;')

# --- ed-3e: Black Death never spawns ----------------------------------------
patch('Source/monster.cpp', '''bool IsMonsterAvailable(const MonsterData &monsterData)
{
	if (monsterData.availability == MonsterAvailability::Never)
		return false;''', '''bool IsMonsterAvailable(const MonsterData &monsterData)
{
	if (monsterData.availability == MonsterAvailability::Never)
		return false;

	// ed-3e: Black Death is removed from the spawn table.
	if (monsterData.type == MT_YZOMBIE)
		return false;''')

print('done')
