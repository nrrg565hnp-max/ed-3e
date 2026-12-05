import io


def load(path):
    raw = io.open(path, 'rb').read()
    return raw.decode('utf-8').replace('\r\n', '\n'), raw.count(b'\r\n') > 0


def save(path, text, crlf):
    if crlf:
        text = text.replace('\n', '\r\n')
    io.open(path, 'w', encoding='utf-8', newline='').write(text)


root = r'D:\dx-mod'
path = root + r'\Source\missiles.cpp'
s, crlf = load(path)

# 1. per hit damage down to about a fireball ---------------------------------------------------
old = '''	case MissileSource::Player: {
		const Player &player = *missile.sourcePlayer();
		const int dmg = GenerateRndSum(20, player.getCharacterLevel() + 1) + player.getCharacterLevel() + 1;
		missile._midam = ScaleSpellEffect(dmg, missile._mispllvl);
		missile._midam += missile._midam / 2;
	} break;'''
assert s.count(old) == 1
s = s.replace(old, '''	case MissileSource::Player: {
		const Player &player = *missile.sourcePlayer();
		// ed-3e: the flash sweeps three times now, so one sweep is worth about a fireball:
		// the old count grew with every character level and was six times that.
		const int levels = player.getCharacterLevel() / 6 + 1;
		const int dmg = GenerateRndSum(20, levels) + levels;
		missile._midam = ScaleSpellEffect(dmg, missile._mispllvl);
		missile._midam += missile._midam / 2;
	} break;''')

old = '''	if (missile._micaster == TARGET_MONSTERS) {
		if (!missile.IsTrap()) {
			int dmg = Players[missile._misource].getCharacterLevel() + 1;
			dmg += GenerateRndSum(20, dmg);
			missile._midam = ScaleSpellEffect(dmg, missile._mispllvl);
			missile._midam += missile._midam / 2;
		} else {
			missile._midam = currlevel / 2;
		}
	}'''
assert s.count(old) == 1
s = s.replace(old, '''	if (missile._micaster == TARGET_MONSTERS) {
		if (!missile.IsTrap()) {
			// ed-3e: same scale as FlashBottom, one sweep is about a fireball.
			const int levels = Players[missile._misource].getCharacterLevel() / 6 + 1;
			int dmg = levels;
			dmg += GenerateRndSum(20, levels);
			missile._midam = ScaleSpellEffect(dmg, missile._mispllvl);
			missile._midam += missile._midam / 2;
		} else {
			missile._midam = currlevel / 2;
		}
	}''')

# 2. three sweeps instead of nineteen: a hit window every six ticks -----------------------------
for func in ('void ProcessFlashBottom(Missile &missile)', 'void ProcessFlashTop(Missile &missile)'):
    start = s.find(func)
    assert start > 0, func
    end = s.find('\tfor (const Direction offset : Offsets)', start)
    assert end > start, func
    head = s[start:end]
    marker = '\tmissile.duration--;\n'
    assert head.count(marker) == 1, func
    head = head.replace(marker, '''	missile.duration--;
	// ed-3e: the flash now sweeps three times (every six ticks) instead of hitting once for
	// nineteen ticks. Clearing the collision hash opens a new hit window for every target.
	const bool sweepsNow = missile.duration % 6 == 0;
	if (sweepsNow)
		missile.lastCollisionTargetHash = 0;
''', 1)
    # wrap the collision loop in the sweep condition
    loop_end = s.find('\t\tCheckMissileCol(missile, GetMissileData(missile._mitype).damageType(), missile._midam, missile._midam, true, missile.position.tile + offset, true);', end)
    assert loop_end > end, func
    loop_end += len('\t\tCheckMissileCol(missile, GetMissileData(missile._mitype).damageType(), missile._midam, missile._midam, true, missile.position.tile + offset, true);')
    body = s[start:loop_end]
    body_start = body.find('\tfor (const Direction offset : Offsets)')
    loop = body[body_start:]
    body = body[:body_start] + '\tif (sweepsNow) {\n' + loop.replace('\n\t', '\n\t\t') + '\n\t}'
    s = s[:start] + head + body[len(head):] + s[loop_end:]
save(path, s, crlf)
print('flash: three sweeps, fireball scale damage')
