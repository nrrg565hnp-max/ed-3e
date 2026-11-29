# ed-3e — build notes

**ed-3e** (*Everyday Eat Eat Eat*) is a standalone derivative build of
DevilutionX, not a mod pack.

Base: `diasurgical/devilutionX` @ `0706e014d6a12ec8178a81fba549a68bd559f247`
(the commit the original `devilutionx.exe` in the game folder was built from).

## License obligations

`LICENSE.md` is the **Sustainable Use License v1.0** (Diasurgical). In short:

- personal / non-commercial use only; distribution must be free of charge;
- **must not alter, remove or obscure licensing, copyright or other notices**
  (keep `LICENSE.md`, keep the credits/support attribution);
- **a modified build must carry a prominent notice that it was modified**
  (this build shows `DevilutionX v… - ed-3e v0.1` in the menu and the window
  title, and this file records the changes);
- every recipient of a copy must also get the license terms;
- the license grants no trademark rights, so this build does not present itself
  as the official product.

Renaming the product in the UI is fine; deleting the license/credit notices is
not. "Diablo" is a Blizzard trademark and the game data is the player's own.

## What makes it ed-3e

| area | change |
|---|---|
| branding | window title `ed-3e`; menu line `ed-3e v<own>` (bottom-left, other DevilutionX credits untouched); executable `ed-3e.exe` |
| user data | `%APPDATA%\diasurgical\ed3e\` (separate from `...\devilution\`) |
| multiplayer id | `GetGameId()` returns `ED3E` instead of `DRTL` (cannot join vanilla games) |
| saves | extension `.e3s`, ed-3e-specific passwords, and one shared file (`single_#.e3s`) for single player and multiplayer |
| Hellfire | disabled entirely: no detection, no `hf` data mod, no way to enable it. `hellfire.mpq` / `hf*.mpq` may stay in the folder, they are ignored |
| gameplay | Warrior *Repair* and Sorcerer *Recharge* no longer reduce max durability / max charges |
| single player | no manual save/load (auto-save on level change, on quit and every 60 s); death revives in town; all quests enabled in both modes |
| data | Black Death (MT_YZOMBIE) is deleted from `txtdata/monsters/monstdat.tsv`, not special-cased in code |
| features | clock, Adria mana refill and the two floating-number features are always on; the Mods settings page and mod discovery are gone |
| text | missing/fuzzy/untranslated zh_CN strings live in `Translations/ed3e-zh_CN-extra.po`; `python Translations/build_zh.py out.mo` merges them with the upstream catalogue and the resulting `zh_CN.gmo` is patched into `devilutionx.mpq` by hand (no gettext in the build environment) |

## Building (Windows, MSVC 2022 BuildTools)

```
configure.bat        # cmake configure
build.bat            # cmake --build build
```

Output: `build\ed-3e.exe` (static CRT, static SDL2, needs `Tolk.dll`).

### Build flags

| flag | value | why |
|---|---|---|
| `CMAKE_BUILD_TYPE` | `RelWithDebInfo` | same as the base build |
| `CMAKE_MSVC_RUNTIME_LIBRARY` | `MultiThreaded` | static CRT, like the shipped exe (no MSVCP140.dll) |
| `GIT_COMMIT_HASH` | `0706e014d` | keeps the base version string stable |
| `SCREEN_READER_INTEGRATION` | `ON` | Tolk; ship the generated `Tolk.dll` next to the exe |
| `DISCORD_INTEGRATION` | `OFF` | cosmetic; skipped to avoid the Discord SDK download |
| `DISABLE_ZERO_TIER` | `ON` | libzt is a large git dependency; not needed for single player |
| `BUILD_ASSETS_MPQ` / `BUILD_MOD_MPQS` | `OFF` | the assets archive is patched separately (below) |
| `DEVILUTIONX_SYSTEM_*` | `OFF` | build every dependency from source |

### Dependencies

github.com is not reachable for CMake's downloader on this machine, so all
dependencies are pre-fetched into `deps/` and wired in with
`-DFETCHCONTENT_SOURCE_DIR_<NAME>=…` (see `configure.bat`).

- `fetch-deps2.ps1` downloads the GitHub tarballs through `gh-proxy.com`.
- `deps/libsodium` is `robinlinden/libsodium-cmake` with libsodium
  `1.0.18-RELEASE` dropped into its empty `libsodium/` subdirectory.
- `deps/SDL_audiolib/src/aulib_log.h` is replaced by DevilutionX's own
  `std::format` version (upstream's `PATCH_COMMAND` is skipped when using
  `FETCHCONTENT_SOURCE_DIR_*`).

## Asset archive (`devilutionx.mpq`)

`txtdata/monsters/monstdat.tsv` is edited in `assets/` and the shipped
`devilutionx.mpq` is patched in place by
`<game>\tools\patch_assets.py` (only the payload and block-table entry of that
one file are rewritten; hash table and every other block are copied as-is):

```
python tools\patch_assets.py devilutionx.mpq txtdata\monsters\monstdat.tsv <edited.tsv> <out.mpq>
```

## Installing into the game folder

```
build\ed-3e.exe                 ->  <game>\ed-3e.exe
build\_deps\tolk-build\Tolk.dll ->  <game>\Tolk.dll
patched devilutionx.mpq         ->  <game>\devilutionx.mpq   (keep a backup)
```

`fonts.mpq` and `DIABDAT.MPQ` stay as they are. Hellfire archives are ignored.

## Source changes (in commit order)

1. `repair/recharge no longer lower max durability/charges` — `Source/items.cpp`
2. `ed-3e branding, no Hellfire, isolated saves` —
   `CMakeLists.txt`, `Source/init.cpp`, `Source/utils/paths.cpp`,
   `Source/diablo.{h,cpp}`, `Source/options.cpp`, `Source/engine/assets.cpp`,
   `Source/pfile.cpp`
3. `product name keeps DevilutionX branding + ed-3e version` — `Source/diablo.cpp`
4. `Black Death removed from the data table` — `assets/txtdata/monsters/monstdat.tsv`

When upstream 1.6.0 is released, rebase these onto the tag. The conflict-prone
spots are `Source/items.cpp`, the `DiabloInit()` Hellfire block, the product
name line, and `pfile.cpp`'s save passwords / extension.
