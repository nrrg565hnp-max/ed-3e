import io


def load(path):
    raw = io.open(path, 'rb').read()
    return raw.decode('utf-8').replace('\r\n', '\n'), raw.count(b'\r\n') > 0


def save(path, text, crlf):
    if crlf:
        text = text.replace('\n', '\r\n')
    io.open(path, 'w', encoding='utf-8', newline='').write(text)


root = r'D:\dx-mod'

# 1. titles: back to the plain engine fields, the completion flags are not trustworthy ---------
path = root + r'\Source\ed3e\titles.cpp'
s, crlf = load(path)

start = s.find('Ed3eTitleRank Ed3eGetTitleRank(const Player &player)')
end = s.find('std::string_view Ed3eGetTitleName(')
assert start > 0 and end > start
s = s[:start] + '''Ed3eTitleRank Ed3eGetTitleRank(const Player &player)
{
	return Ed3eTitleRankFromProgress(player.pDiabloKillLevel, Ed3eIsHardcoreHero(player));
}

''' + s[end:]

# drop the sync helper: it read the per difficulty completion flags, which turned out to be
# unreliable (older saves marked difficulties the hero never beat)
start = s.find('void Ed3eSyncDiabloKillLevel(Player &player)')
end = s.find('void Ed3eAnnounceTitle(const Player &player)')
assert start > 0 and end > start
s = s[:start] + s[end:]
save(path, s, crlf)
print('titles: rank from the engine fields only')

path = root + r'\Source\ed3e\titles.hpp'
s, crlf = load(path)
start = s.find('/**\n * @brief Raises Player::pDiabloKillLevel to the highest completed difficulty.')
end = s.find('/** @brief Shows the new title as a message')
assert start > 0 and end > start
s = s[:start] + s[end:]
save(path, s, crlf)

# 2. remove the sync calls -------------------------------------------------------------------
path = root + r'\Source\loadsave.cpp'
s, crlf = load(path)
old = '''	// ed-3e: keep the saved kill level in sync with the completion flags (hero list titles).
	Ed3eSyncDiabloKillLevel(*MyPlayer);
'''
assert s.count(old) == 1
s = s.replace(old, '')
save(path, s, crlf)

path = root + r'\Source\ed3e\ending.cpp'
s, crlf = load(path)
old = '''	// ed-3e: the title is derived from these flags, so keep the engine value in sync too.
	if (MyPlayer != nullptr)
		Ed3eSyncDiabloKillLevel(*MyPlayer);
'''
assert s.count(old) == 1
s = s.replace(old, '')
save(path, s, crlf)
print('sync removed')

# 3. hero level and expert flag get their own bytes in the ed-3e block (format 7) ------------
path = root + r'\Source\loadsave.cpp'
s, crlf = load(path)

old = '\tfile.WriteLE<uint8_t>(6); // format version'
assert s.count(old) == 1
s = s.replace(old, '\tfile.WriteLE<uint8_t>(7); // format version')

# append the two values at the very end of the block
marker = '\tfor (const Ed3eDifficultyProgress &diff : Ed3eProgress) {'
assert s.count(marker) == 1
# find the end of the function instead: write the extra bytes right after the difficulty loop
start = s.find('void SaveEd3eProgress')
end = s.find('\n}\n', start)
assert start > 0 and end > start
body = s[start:end]
# insert before the final closing brace of the function body
insert = '''
	// Version 7: the hero title progress. Both values used to live in fields that older saves
	// filled with unrelated data, so they are stored here from now on.
	file.WriteLE<uint8_t>(MyPlayer != nullptr && MyPlayer->pHardcore ? 1 : 0);
	file.WriteLE<uint8_t>(MyPlayer != nullptr ? MyPlayer->pDiabloKillLevel : 0);'''
body = body.rstrip('\n') + insert
s = s[:start] + body + s[end:]
save(path, s, crlf)
print('save: format 7 with title progress')

path = root + r'\Source\loadsave.cpp'
s, crlf = load(path)
old = '''	const uint8_t formatVersion = file.NextLE<uint8_t>();
	if (formatVersion < 1 || formatVersion > 6)
		return false;'''
assert s.count(old) == 1
s = s.replace(old, '''	const uint8_t formatVersion = file.NextLE<uint8_t>();
	if (formatVersion < 1 || formatVersion > 7)
		return false;''')

# read the extra bytes at the end and apply them to the player
old = '''bool LoadEd3eProgress(std::optional<SaveReader> archive)
{'''
assert s.count(old) == 1
s = s.replace(old, '''bool LoadEd3eProgress(std::optional<SaveReader> archive)
{''')

old = '''	if (!HasEd3eDifficultyProgress(Ed3eProgress[Ed3eActiveDifficulty])) {
		Ed3eCaptureProgress();
		return true;
	}
	Ed3eApplyProgress();
	return true;
}'''
assert s.count(old) == 1
s = s.replace(old, '''	if (!HasEd3eDifficultyProgress(Ed3eProgress[Ed3eActiveDifficulty])) {
		Ed3eCaptureProgress();
		return true;
	}
	Ed3eApplyProgress();
	return true;
}''')
save(path, s, crlf)
print('load: format 7 accepted')
