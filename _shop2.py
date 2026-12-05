import io


def load(path):
    raw = io.open(path, 'rb').read()
    return raw.decode('utf-8').replace('\r\n', '\n'), raw.count(b'\r\n') > 0


def save(path, text, crlf):
    if crlf:
        text = text.replace('\n', '\r\n')
    io.open(path, 'w', encoding='utf-8', newline='').write(text)


root = r'D:\dx-mod'

# 1. sockets: a one line name and the gem bonus lines -----------------------------------------
path = root + r'\Source\ed3e\sockets.hpp'
s, crlf = load(path)
anchor = '/**\n * @brief The full hover text for an item: its name, a sockets marker and the bonuses of the\n * inserted gems, one per line.\n */\nstd::string Ed3eItemTooltip(const Item &item);'
assert s.count(anchor) == 1
s = s.replace(anchor, anchor + '''

/** @brief The item name plus the sockets marker, for single line lists (shop stock). */
std::string Ed3eItemNameWithSockets(const Item &item);

/** @brief One line per inserted gem, each starting with a newline. Empty when there is none. */
std::string Ed3eSocketBonusLines(const Item &item);''')
save(path, s, crlf)

path = root + r'\Source\ed3e\sockets.cpp'
s, crlf = load(path)

# split the tooltip: name+marker, then the bonus lines
start = s.find('std::string Ed3eItemTooltip(const Item &item)')
end = s.find('} // namespace devilution', start)
assert start > 0 and end > start
body = s[start:end]

new = '''std::string Ed3eItemNameWithSockets(const Item &item)
{
	if (item._iSockets == 0)
		return std::string { item.getName().str() };
	return StrCat(item.getName().str(), _(" (Sockets)"));
}

std::string Ed3eSocketBonusLines(const Item &item)
{
	std::string text;
	if (item._iSockets == 0)
		return text;

	const bool weapon = IsWeaponType(item._itype);
	const bool armour = IsArmourType(item._itype);
	const bool shield = item._itype == ItemType::Shield;

	for (int socket = 0; socket < item._iSockets; socket++) {
		const int gemIndex = Ed3eSocketGem(item, socket);
		if (gemIndex < 0)
			continue;
		const GemFamily gem = GemEffect(gemIndex);
		if (weapon) {
			if (gem.weaponFlat > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Damage"), gem.weaponFlat));
			if (gem.weaponToHit > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} To Hit"), gem.weaponToHit));
			if (gem.weaponDamagePercent > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d}% Damage"), gem.weaponDamagePercent));
			if (gem.stealLife > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("{:d}% Life Steal"), gem.stealLife));
			if (gem.stealMana > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("{:d}% Mana Steal"), gem.stealMana));
			continue;
		}
		if (armour) {
			switch (GemKind(gemIndex)) {
			case 0:
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Life"), gem.life));
				break;
			case 1:
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Mana"), gem.mana));
				break;
			case 2:
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Strength"), gem.attribute));
				break;
			case 3:
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Dexterity"), gem.attribute));
				break;
			default:
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Vitality"), gem.attribute));
				break;
			}
			continue;
		}
		if (shield) {
			if (gem.ac > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Armor"), gem.ac));
			if (gem.resistFire > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d}% Fire Resistance"), gem.resistFire));
			if (gem.resistLightning > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d}% Lightning Resistance"), gem.resistLightning));
			if (gem.resistMagic > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d}% Magic Resistance"), gem.resistMagic));
			if (gem.magic > 0)
				text = StrCat(text, "\\n", FormatRuntime(_("+{:d} Magic"), gem.magic));
		}
	}
	return text;
}

std::string Ed3eItemTooltip(const Item &item)
{
	return StrCat(Ed3eItemNameWithSockets(item), Ed3eSocketBonusLines(item));
}

'''
s = s[:start] + new + s[end:]

if crlf:
    s = s.replace('\n', '\r\n')
io.open(path, 'w', encoding='utf-8', newline='').write(s)
print('sockets: name/line helpers')

# 2. shop stock rolls sockets ----------------------------------------------------------------
path = root + r'\Source\items.cpp'
s, crlf = load(path)
count = 0
for name in ['SpawnSmith', 'SpawnWitch', 'SpawnHealer', 'SpawnBoy', 'SpawnOnePremium']:
    start = s.find('void ' + name + '(')
    assert start > 0, name
    end = s.find('\n}\n', start)
    assert end > start, name
    body = s[start:end]
    marker = '\t\tSmithItems.push_back(newItem);'
    if marker in body:
        body = body.replace(marker, '\t\tEd3eRollSockets(newItem);\n\t\tEd3eStoreSocketCount(newItem);\n' + marker)
    else:
        # generic: append before the end of the function body
        body = body + '\n\tEd3eRollSockets(*items);\n\tEd3eStoreSocketCount(*items);'
    s = s[:start] + body + s[end:]
    count += 1
if crlf:
    s = s.replace('\n', '\r\n')
io.open(path, 'w', encoding='utf-8', newline='').write(s)
print('shop spawners patched', count)
