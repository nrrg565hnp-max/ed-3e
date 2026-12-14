# ed-3e Changelog

*ed-3e* ("Everyday Eat Eat Eat") is a standalone Diablo mod built on DevilutionX.
This file records only the changes players can see; the per-change development log is in the repository's `CHANGELOG.md`.

---

## v1.0.1

**Current version: 1.0.1**

### Fixes

- Classic (non-expansion) heroes no longer generate the Gem Shrine, so they cannot obtain or upgrade gems through it; gem and rune drops were already limited to expansion heroes.
- Gems and runes already present in old saves are not removed.

## v1.0

**Version: 1.0**

v1.0 includes all v0.3 content (gems and socketing, the fourteen shrines, titles, the stat reset, and the reworked spells and companions). On top of that it adds a full bug-fixing pass that removed every problem that could affect saves or character growth. Runes are new in v1.0.

### New: Rune Words (18)

Arrange runes in sockets in the correct order and the whole item becomes a rune word; the item name changes to the rune word's name.

Rules:
- **Exact socket count**: a 3-socket item can never make a 2-socket rune word.
- **Order matters**: correct runes in the wrong order do nothing.
- **Item type matters**: the "Item type" column decides which items can hold the rune word.
- A rune word's effect **already includes its base runes**: once formed, the table's effect is what applies; the individual rune effects are not added on top
  (for example, "Condemnation" = En + Ar; on a completed sword the effect is +100% To Hit / +20 Light Radius / Knockback).
- A completed item shows only the rune word's own effects (no per-rune listing), and its name is the rune word's name.

The table uses English renderings of the in-game Chinese names.

| Name | Sockets | Order | Item type | Effect |
|---|---|---|---|---|
| Condemnation | 2 | En + Ar | Axe / Sword / Mace | +100% To Hit / +20 Light Radius / Knockback |
| Glory Edge | 3 | Kael + Om + En | Axe / Sword / Mace | +10 Strength / Indestructible / +50% To Hit / +100% Damage |
| Bone Rot | 3 | Tharn + Zorak + Is | Axe / Sword / Mace | Very Fast Attack Speed / 7% Life Steal / +150% Damage to Undead / -10% To Hit |
| Gale | 2 | En + En | Bow | +100% To Hit / Fast Attack Speed |
| Truefeather | 3 | En + Kael + Om | Bow | +150% To Hit / +8 Strength / +50 Durability / Knockback |
| Shadowhunt | 3 | Tharn + En + Myrren | Bow | Very Fast Attack Speed / +75% To Hit / +10 All Attributes / +100% Damage to Demons |
| Storm Sigil | 2 | Om + Ar | Staff | +50 Durability / +20% Light Radius / 1-10 Lightning Damage |
| Reverie | 3 | Kael + Om + Zur | Staff | +10 Strength / Indestructible / +2 Spell Levels |
| Echo | 3 | Myrren + Zur + Ren | Staff | +10 All Attributes / +5 Charges / +2 Spell Levels / +20 Magic |
| Iron Wall | 2 | En + Is | Armor | +10 Armor / -2 Damage from Enemies / +10 Durability |
| Bedrock | 3 | Vor + Tharn + Is | Armor | Fast Block / Very Fast Hit Recovery / -2 Damage from Enemies / Indestructible |
| Ambition | 3 | Zorak + Myrren + Kael | Armor | +100 Life / +10 All Resistances / +10 Dexterity / +10 Vitality |
| Dawn | 2 | Ar + En | Helm | +10 Armor / +20% Light Radius / +5 Dexterity |
| Insight | 2 | Ren + Ar | Helm | +20% Light Radius / Absorb Half Trap Damage / +20 Life |
| Vigil | 2 | Tharn + Zur | Helm | Very Fast Hit Recovery / Attacker Takes 1-3 Damage / Indestructible |
| Oath | 2 | Om + Is | Shield | Indestructible / -2 Damage from Enemies |
| Bulwark | 3 | Vor + Tharn + Ren | Shield | Very Fast Hit Recovery / Absorb Half Trap Damage / Fast Block / +10 Armor |
| Sanctuary | 3 | Myrren + Zorak + En | Shield | +20 All Resistances / +100 Life / +10 Armor / -20 Magic / -40% Light Radius |

### Optional: Diablo II icons for gems and runes

- If your game folder contains both `d2data.mpq` and `d2exp.mpq` (the data files from a legitimate Diablo II installation), gems and runes automatically switch to Diablo II icons.
  These two files are read only from your own installation; this mod ships no Blizzard artwork.
- With only one of them, or neither, the mod keeps using its own redrawn icons. Functionality is identical.

### Art redraw (gems and runes) and the source of spell icons

- **All 25 gems and 12 runes are redrawn**: gems have a cut-stone look (5 colors × 5 qualities; Chipped has cracks, Perfect has a starburst), and runes are stone tablets carved with a rune (four per tier: copper / silver / gold). The old Diablo II images have been removed from the repository.
- **Spell icons are now read from your own `hellfire.mpq`**: the mod no longer ships any Blizzard images.
  - Put `hellfire.mpq` in the game folder (next to `devilutionx.mpq`).
  - The mod **opens that file on its own** and reads only two icon sheets (`data\spelicon.cel`, `data\spelli2.cel`). It does not enable the Hellfire expansion and does not read its monster, item, class, or spell data.
  - **Without `hellfire.mpq` you cannot start the game**: after character selection a "hellfire.mpq is missing" prompt appears and returns you to the main menu, so you cannot enter the game with incomplete spell icons.

### Change: all negative (cursed) affixes removed

- All the negative magic affixes from the original game (Tin, Brass, Useless, Bent, Weak, Clumsy, Dull, Vulnerable, Rusted, Hyena's, Frog's, plus the suffixes pain, tears, frailty, weakness, paralysis, atrophy, the fool, dyslexia, illness, disease, trouble, the pit, the vulture, the jackal, fragility, brittleness, the dark, the night, and corruption) **have been removed from the affix table, 30 rows in total**.
- New magic items from drops or shops can only carry positive affixes; cursed items already present in old saves stay exactly as they are (their names and values are stored).
- `Sharp` (adds damage and a small amount of To Hit; the original table's `useful` flag was wrong) **is kept**.
- The current affix table is in `docs/词缀表.md` (Chinese).

### New: the Smith's "Combine" window

- The Smith (Griswold) now has a **Combine** entry in his dialog menu.
- It opens a 3-column × 4-row grid window styled after the Horadric Cube: dark stone frame, gold inner border, 3×4 recessed cells, and a button at the bottom.
- **Items can be placed in the cells; size uses Diablo's real grid**: a Short Sword is 1 wide × 3 high and Chain Mail is 2 wide × 3 high, not one cell each.
  - Click an item in the inventory to pick it up → click a cell to place it; click the cell holding the item to pick it up again.
  - **Where you click is where it goes**: placement is anchored on the cell you clicked and only shifts inward by one cell at an edge (a 1×3 sword clicked on the bottom row moves up as needed but stays in the same column; a 2×3 item clicked on the rightmost column moves left by one). **It never jumps to the top-left corner.** If the target area is occupied, the nearest free position is used; if there is none, the message "There is no room in the cells" appears.
- **Clicking the combine window also opens the inventory**, so items can be moved directly; **closing the inventory also closes the combine window** (the two are bound together, so no half-open state can remain).
- The combine window occupies only its own area: clicks in the inventory area **around** the window still perform inventory actions (pick up / drop) and are not stolen by the window.
- **Hovering over an item in a cell shows its tooltip** (name / stats / affixes).
- The **Combine** button at the bottom is clickable. **Recipes** (three identical items → one item one tier higher):
  - **Runes**: 3 runes of the same tier → 1 rune of the next tier (3× tier 1 → 1× tier 2, 3× tier 2 → 1× tier 3, …). **3× tier 12 (Myrren) cannot be combined.**
  - **Gems**: 3 gems of the **same color and quality** → 1 gem of the same color one quality higher (3 Chipped → 1 Flawed, 3 Flawed → 1 Normal, 3 Normal → 1 Flawless, 3 Flawless → 1 Perfect). **3 Perfect gems cannot be combined.**
  - **Potion**: 1 small red (Healing Potion) + 1 small blue (Mana Potion) + **any one gem** (any color, any quality) → 1 small yellow (Rejuvenation Potion).
  - **Potion**: 3 small yellow (Rejuvenation Potions) → 1 large yellow (Full Rejuvenation Potion).
  - Other combinations (mixed gem colors, mixed rune tiers, gems and runes together, not exactly 3 items) show "These items cannot be combined."
- When closing (ESC or clicking outside), items in the cells are **automatically returned to the inventory**; if the inventory is full the window does not close and shows "The inventory cannot hold the items in the cells" — nothing is lost.

### New: Runes (12)

Runes are socketed into white items' sockets exactly like gems (one socket holds one gem **or** one rune). Effects are split into two columns by item type:

| No. | Name | Weapon (Sword / Axe / Mace / Staff / Bow) | Other (Armor / Helm / Shield) |
|---|---|---|---|
| 1 | Ar | +20% Light Radius | +20% Light Radius |
| 2 | En | +20 To Hit | +10 Armor |
| 3 | Is | +50% Damage to Undead | -2 Damage from Enemies |
| 4 | Om | +50 Maximum Durability | +50 Maximum Durability |
| 5 | Vor | Knockback | Fast Block |
| 6 | Ren | +3 Spell Charges (the item must already have a charged spell) | Absorb Half Trap Damage |
| 7 | Kael | +7 Strength | +7 Dexterity |
| 8 | Zur | +2 Spell Levels | Attacker Takes 1-3 Damage |
| 9 | Tharn | Very Fast Attack Speed | Very Fast Hit Recovery |
| 10 | Velm | 5% Mana Steal | +50 Mana |
| 11 | Zorak | 5% Life Steal | +50 Life |
| 12 | Myrren | +10 All Attributes | +10 All Resistances |

- **Drops**: each kill rolls independently (separate from gems).
  - Normal: normal monsters 0.1%–0.2%, unique monsters 1%–2%.
  - Nightmare: normal monsters 0.2%–0.5%, unique monsters 2%–4%.
  - Hell: normal monsters 0.5%–1%, unique monsters 4%–6%.
  - Deeper monsters are closer to the upper end of the range.
- **Tier weights** (switch by difficulty; the four runes in a tier split evenly):
  - Tier 1 (Ar / En / Is / Om): Normal 90%, Nightmare 65%, Hell 38%.
  - Tier 2 (Vor / Ren / Kael / Zur): Normal 10%, Nightmare 32%, Hell 48%.
  - Tier 3 (Tharn / Velm / Zorak / Myrren): Normal 0%, Nightmare 3%, Hell 14%.
- A socketed rune item's name gets the "Rune-Socketed" prefix; runes themselves cannot be used or socketed into another rune.
- En's +20 To Hit: the design table says +50%; for 1.0 balance it is set to **+20 points**.
- "Attacker Takes 1-3 Damage" appears only in the other column (Zur): it is passive retaliation when a monster hits you, not the "knockback target" line on unique items.
- "Very Fast attack speed / Very Fast hit recovery" uses the existing **Very Fast** tier (Fast → Faster → Very Fast → Fastest), not the Fastest tier.

### Changes

- **Skull gems now work exactly as designed**: a skull in a weapon steals a **percentage of damage** (not a chance).
  - Life steal: Chipped / Flawed 2%, Normal / Flawless 3%, Perfect 4%.
  - Mana steal: Chipped 1%, Flawed / Normal 2%, Flawless / Perfect 3%.
  - Same type stacks (two Perfect Skulls = 8% life steal + 6% mana steal); the tooltip shows the real values.
  - Works for melee, bows, and weapons in a mercenary's hands alike: on a hit, heal / restore mana based on that hit's damage.
- **Summons can hit now**: previously Blood Knights and revived monsters **never hit** (to-hit was calculated as 0); only ranged spells worked.
- **Blood Knight is now a pure tank**: 1 damage per attack (previously miscoded as 64). HP is still 200 / 350 / 500 by difficulty.
- **Magma Demon fireball damage fixed**: values used to be truncated, causing either no damage at all or several times the intended damage.
- **Diamond only grants Damage to Undead on a weapon**: previously it also silently added up to +300% in helms, armor, and shields, without showing in the tooltip.
- **Bone Spirit no longer chases your own summons** (previously it wasted a cast).
- **Hellfire damage display fixed** (the spellbook showed one eighth of the real damage).

### Fixes

**Gold and economy**
- Buying / repairing / recharging / identifying / hiring / stat reset are **no longer free**: prices are actually deducted from your own gold, and stash gold cannot go negative.

**Gems and sockets**
- Gem bonuses **no longer double every time a save is loaded**.
- Socketed gear in the stash **no longer loses sockets or gems on load**.
- Gems dropped on the ground **no longer swallow the item already lying there**.
- Gem icons / names no longer show sockets (gems themselves are not socketable gear).

**Attributes and saves**
- Stats above 255 **no longer revert to small numbers on load**.
- Bad saves no longer hang or crash (stash pages, inventory entry counts, stash cell references, and quick-load slot state are validated).
- Save format is the same as v0.3: old saves can be continued directly.

**Quest items (one-time and anti-softlock)**
- All quest rewards are **granted only once**: Magic Rock, Tavern Sign, Golden Elixir, Anvil of Fury, Black Mushroom, Brain, Fungal Tome, Spectral Elixir, Blood Stone, Staff of Lazarus, Optic Amulet, Arkaine's Valor, Veil of Steel, Harlequin Crest.
- Key items are **automatically replaced after being lost**: Book, Brain, Spectral Elixir, Golden Elixir, Blood Stone (so quests cannot become permanently stuck).
- Quest scenes **disappear after completion**: Magic Rock pedestal, Black Mushroom patch, Halls of the Blind, Blood Altar, Anvil of Fury chamber, Ogden's camp (including the chest and Snotspill).
- Quest items **cannot be placed in the stash** (the stash is shared).
- **Arkaine's Valor / Veil of Steel**: completing the quest requires picking them up; if lost afterwards they are not replaced.
- **Lachdanan**: no longer appears after the quest is complete; even if the dialogue is interrupted by quitting, it can be finished normally on return.
- **Gharbad the Weak** and **Snotspill**: no longer respawn after the quest, and no longer give duplicate rewards.
- **Lazarus**: meeting him again no longer rolls quest progress back (which used to make Cain's closing dialogue disappear).

**Pickup**
- Stacks of potions on the ground can now be picked up continuously: no more "clicking does nothing" or having to wait before the next pickup.
- When several items share a tile, picking one up leaves the rest pickable.

**Visuals and text**
- The purified town fountain **no longer turns back into dirty water after loading**.
- The stash UI **no longer gets stuck and refuses to open after closing**.
- Mercenary hire prices and mercenary death messages are now in Chinese.
- Restored **29 translations** that had been missing from the translation catalog.

**Known issues that are not fixed automatically**
- If you already stacked gem bonuses in v0.3, those values are written into the items; there is no way to tell which are normal. You will need new gear.

## v0.3

### New

**Gems and socketing**
- 25 gems: Ruby / Topaz / Amethyst / Diamond / Skull, each in Chipped / Flawed / Normal / Flawless / Perfect qualities.
- Kills drop extra gems: the deeper the level and the stronger the monster, the better the gem; unique monsters and quest bosses have clearly higher chances.
- White items (Sword / Axe / Mace / Staff / Bow / Shield / Armor / Helm) can have 1–3 sockets (Helms have at most 2); white items sold in shops can also have sockets.
- Hold a gem and click socketed gear to socket it; once socketed it cannot be removed. Hovering shows the sockets and each gem's effect.
- Gem effects (same type stacks):
  | Gem | Weapon | Helm / Armor | Shield |
  |---|---|---|---|
  | Ruby | 1–2 to 5–6 Fire Damage | +5 to +25 Life | +5 to +25 Fire Resistance |
  | Topaz | 1–2 to 5–6 Lightning Damage | +5 to +25 Mana | +5 to +25 Lightning Resistance |
  | Amethyst | +5 to +30 To Hit | +1 to +10 Strength | +5 to +25 Armor |
  | Diamond | +20% to +100% Damage to Undead | +1 to +10 Dexterity | +5 to +25 Magic Resistance |
  | Skull | 2%–4% Life Steal, 1%–3% Mana Steal | +1 to +10 Vitality | +1 to +10 Magic |
- Fire / lightning gems deal **true elemental damage**, resolved against fire / lightning resistance; works for melee and bows (if ruby and topaz are both socketed, both are applied).
- Diamond only adds Damage to Undead: skeletons, zombies, and similar undead take the full bonus; other monsters are unaffected, and spells are unaffected too.

**Fourteen new shrines**
- All 34 original shrines are replaced by: Mana, Stone, Lore, Empowerment, Fantasy, Arcane, Oddity, Divinity, Blessing, Spirit, Otherworld, Experience, Town, Gem.
- The **Gem Shrine**: with no gems it gives one Chipped gem; with gems it randomly upgrades one gem by one tier.

**Title system**
- Defeating Diablo grants a title, shown before the character name.
  | Difficulty | Normal character | Expert character |
  |---|---|---|
  | Normal | Sir / Madam | Count / Countess |
  | Nightmare | Lord / Lady | Duke / Duchess |
  | Hell | Baron / Baroness | King / Queen |
- Titles only go up: replaying a lower difficulty does not drop you back to a lower title.

**Stat reset**
- In Adria's menu you can pay 10,000 gold to reset Strength / Magic / Dexterity / Vitality to your class's starting values; all spent points are returned as assignable points.

### Changes

- **Attribute cap changed from 8-bit to 16-bit**: the four attributes no longer have a hard cap like 250, and the "very low cap for non-class attributes" difference is gone (a Warrior can train Magic, a Sorcerer can train Strength); the real limit is the 5 points per level.
- **Strength / Magic / Dexterity / Vitality potions no longer appear**: monsters, chests, and quests do not drop them, and Pepin and Adria no longer sell them.
- **Heal Other works in single player** (spellbook, staff, scroll, sold by Pepin) and can heal mercenaries.
- **Player spells no longer hurt your own side**: other players, mercenaries, and your summons take no damage (monster attacks are unchanged).
- **Inferno** is now aimed: it creates a fire pillar at the mouse position and continues in that direction.
- **Lightning / Chain Lightning** damage is greatly increased and scales with spell level.
- **Blood Star / Bone Spirit** no longer cost life; the cost is folded into mana.
- **Bone Spirit** now deals damage based on the target's current life at the moment of impact and always deals at least 1 damage (no more failing to finish low-HP monsters).
- **Phasing is now "Warp"**: teleports directly to the current level's stairs (unavailable in town).
- **Golem is now "Summon Blood Knight"**: a magic-immune / fire-resistant / lightning-immune tank, HP 200 / 350 / 500 by difficulty.
- **Etherealize is now "Fire Ring"**: lays a ring of Fire Walls centered on the cast point; it does not burn the caster.
- **Lightning Wall replaces Apocalypse**: Apocalypse can no longer be obtained in normal play; spellbook page 4, slot 4 is now Lightning Wall.
- **Nova spell books are available again** (from dungeon level 9); their level is saved correctly.
- **Mercenary growth**: automatic points per level (Warrior +2 Strength / +3 Vitality, Rogue +2 Strength / +3 Dexterity, Sorcerer +2 Strength / +3 Magic), and they must meet item requirements to equip gear.
- **Mercenaries can drink Full Healing Potions and Full Rejuvenation Potions**; feeding them a Mana Potion shows "The mercenary has no use for this."
- **Minimum 1 experience per kill**: when the level difference would reduce experience to 0, kills still grant 1.

### Fixes

- **Quest items could be obtained repeatedly**: this game's saves do not store the dungeon, so quitting and re-entering regenerates the map, and many quest rewards had no "only once" record. The following can now be obtained only once: Magic Rock, Tavern Sign, Golden Elixir, Anvil of Fury, Black Mushroom, Brain, Fungal Tome, Spectral Elixir, Blood Stone, Staff of Lazarus, Optic Amulet, Arkaine's Valor, Veil of Steel, Harlequin Crest.
- **Quest scenes now disappear**: the Magic Rock pedestal, Black Mushroom patch, Halls of the Blind, Blood Altar, Anvil of Fury chamber, and Ogden's camp (including the sign chest and Snotspill) are no longer generated after the quest is complete.
- **Losing a quest item softlocked the quest**: the Book / Brain / Spectral Elixir are reissued after being lost, so the quest chain cannot break.
- **Quest items cannot be stored in the stash** (the stash is shared); Ctrl+click shows the reason.
- **Gem display and socketing**: gems no longer show sockets and are no longer treated as socketable gear.
- **Gold issues**: gold piles in the inventory no longer become visible items; withdrawing more than 5,000 is not swallowed; spending gold or resetting stats no longer creates another gold pile.
- **Ghost items / duplication**: when the inventory was full, the belt could "duplicate" the item just placed (an out-of-bounds cell); fixed.
- **Text and value issues** such as the gold-deposit dialog appearing in English and stash withdrawals being zeroed.
- **Crash when selecting an existing character**: a missing item icon configuration on load; fixed.
- **All quest entrances were broken**: the quest table was not rebuilt after loading, so the Poisoned Water Supply, Skeleton King's Lair, Chamber of Bone, Unholy Altar, and level 16 were inaccessible.
- **Lachdanan still spawned after the quest was complete.**

## v0.2

### New

**Diablo II-style progress and difficulty**
- Three difficulties: Normal / Nightmare / Hell. Defeating Diablo on the current difficulty unlocks the next; the unlocked state is stored per character.
- Saves store only the character and quest progress: quitting and re-entering starts in town with a regenerated map.
- Choose a character, then a difficulty; quests on the same difficulty are not granted twice.

**Diablo ending**
- After Diablo dies, his death animation plays, followed by a 60-second countdown (you can act freely during it); when the countdown ends, the ending cinematic plays.
- The countdown runs on game time: it stops while menus are open, the window is unfocused, or the game is otherwise paused.

**Mercenaries**
- You can hire a Warrior / Rogue / Sorcerer from Ogden; only one at a time; price = character level × 500.
- Each class has its own equipment slots and a 40-slot inventory, with weapons restricted by class; the mercenary's level follows the character's level.
- Press U to open the mercenary's equipment, and O to open the mercenary's stats (layout matches the character panel).
- The mercenary's portrait and health bar are shown in the top-left corner; drag a potion onto the portrait or press Shift + 1–8 to feed the mercenary.
- The mercenary follows you and attacks nearby enemies; if your inventory is full, items on the ground go into the mercenary's inventory first.
- No mercenaries in multiplayer.

**Second weapon set**
- Each hand has a second weapon set; press W to switch. After switching, damage, To Hit, armor, resistances, and the character's appearance are recalculated immediately from the current set.
- In the inventory, above the two hand slots there is a small slot showing the standby set (a two-handed weapon is shown in both slots).

**Expert mode**
- You can check "Expert mode" when creating a character: the character cannot be revived after death; the save is not deleted but marked dead and kept in the character list.
- A dead character cannot enter the game but can be deleted; the death screen uses Diablo II's three-line text.
- Works in single player and multiplayer.

**Gold and stash**
- Gold no longer occupies inventory cells: the inventory has a dedicated gold area at the bottom-left; normal items cannot go there, and gold goes only there.
- The gold cap is removed.
- In the stash interface, click the gold area to deposit gold, and click the gold button on the stash to withdraw it.

### Changes
- Walking speed is fixed at standard speed; running is unchanged.
- Auto-save: on level change, on quitting the game, and every 60 seconds; save files no longer grow without bound.
- The character-selection screen shows level and stats directly; selecting a saved character continues immediately (no more "new game / load game" prompt).
- The difficulty-selection layout matches the character-selection screen; the help screen (F1) now covers mercenaries and controls.
- Completed the Chinese translation.

### Fixes
- Freeze after defeating Diablo, and being unable to act after entering a cleared difficulty.
- New-difficulty quests all being lost, and being able to select the next difficulty without clearing the current one.
- Mercenary pathing stutter / walking through walls, equipment lost after loading, and incorrect repair and recharge costs.
- Stash gold anomalies (negative amounts, gold being swallowed).
- Crash when creating a multiplayer room.
- Mercenary portrait quality degrading after entering a dungeon.

## v0.1

### New
- Established the ed-3e mod: independent name and version, independent save directory, independent multiplayer identity (cannot play with vanilla or other mods), independent save encryption.

### Changes
- Disabled the Hellfire expansion (the related files may remain in the game folder, but the expansion cannot be enabled in-game).
- The Warrior's "Repair" and the Sorcerer's "Recharge" no longer reduce maximum durability / charges.
- Removed the Black Death monster.
- Hid the Bard and Barbarian classes.
- Built-in clock, Adria's mana refill, and floating damage and experience numbers are all enabled by default.
- The main menu shows the mod version.
- Completed the Chinese translation.
