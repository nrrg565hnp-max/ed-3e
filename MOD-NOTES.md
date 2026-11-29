# ed-3e — build notes

**ed-3e** (*Everyday Eat Eat Eat*) is a standalone derivative build of
DevilutionX, not a mod pack.

Base: `diasurgical/devilutionX` @ `0706e014d6a12ec8178a81fba549a68bd559f247`
(the commit the original `devilutionx.exe` in the game folder was built from).

License: DevilutionX ships under the **Sustainable Use License**. This build is
for personal / non-commercial use, is distributed free of charge, and keeps
`LICENSE.md` and the in-game credits intact. "Diablo" is a Blizzard trademark;
this build does not claim to be Diablo or DevilutionX.

## What makes it ed-3e

| area | change |
|---|---|
| branding | window title `ed-3e`, executable `ed-3e.exe`, CMake project `ed-3e` |
| user data | `%APPDATA%\diasurgical\ed3e\` (separate from `...\devilution\`) |
| multiplayer id | `GetGameId()` returns `ED3E` instead of `DRTL` (cannot join vanilla games) |
| saves | extension `.e3s` and different archive passwords — vanilla Diablo/DevilutionX cannot read ed-3e saves and vice versa |
| Hellfire | disabled entirely: no detection, no `hf` data mod, no way to enable it. `hellfire.mpq` / `hf*.mpq` may stay in the folder, they are ignored |
| gameplay | Warrior *Repair* and Sorcerer *Recharge* no longer reduce max durability / max charges; Black Death (MT_YZOMBIE) never spawns |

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
| `GIT_COMMIT_HASH` | `0706e014d` | keeps the version string stable |
| `SCREEN_READER_INTEGRATION` | `ON` | Tolk; ship the generated `Tolk.dll` next to the exe |
| `DISCORD_INTEGRATION` | `OFF` | cosmetic; skipped to avoid the Discord SDK download |
| `DISABLE_ZERO_TIER` | `ON` | libzt is a large git dependency; not needed for single player |
| `BUILD_ASSETS_MPQ` / `BUILD_MOD_MPQS` | `OFF` | reuse the shipped `devilutionx.mpq` |
| `DEVILUTIONX_SYSTEM_*` | `OFF` | build every dependency from source |

### Dependencies

github.com is not reachable for CMake's downloader on this machine, so all
dependencies are pre-fetched into `deps/` and wired in with
`-DFETCHCONTENT_SOURCE_DIR_<NAME>=…` (see `configure.bat`).

- `fetch-deps2.ps1` downloads the GitHub tarballs through `gh-proxy.com`.
- `deps/libsodium` is `robinlinden/libsodium-cmake` with libsodium
  `1.0.18-RELEASE` dropped into its empty `libsodium/` submodule directory.
- `deps/SDL_audiolib/src/aulib_log.h` is replaced by DevilutionX's own
  `std::format` version. Upstream does this with a `PATCH_COMMAND` that is
  skipped when `FETCHCONTENT_SOURCE_DIR_*` is used, so it is applied by hand.

## Installing into the game folder

```
build\ed-3e.exe                 ->  <game>\ed-3e.exe
build\_deps\tolk-build\Tolk.dll ->  <game>\Tolk.dll
```

No other file changes are needed: the shipped `devilutionx.mpq`, `fonts.mpq`
and `DIABDAT.MPQ` work as-is. Hellfire archives are ignored.

## Source changes (in commit order)

1. `repair/recharge no longer lower max durability/charges` — `Source/items.cpp`
2. `ed-3e branding, no Hellfire, isolated saves` —
   `CMakeLists.txt`, `Source/init.cpp`, `Source/utils/paths.cpp`,
   `Source/diablo.{h,cpp}`, `Source/options.cpp`, `Source/engine/assets.cpp`,
   `Source/pfile.cpp`, `Source/monster.cpp`

When upstream 1.6.0 is released, rebase these onto the tag. The conflict-prone
spots are `Source/items.cpp`, the `DiabloInit()` Hellfire block, and
`pfile.cpp`'s save passwords / extension.
