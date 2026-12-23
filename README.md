# Strike Lite — C11 migration core

[Запуск Foundry и публикация на GitHub](START_RU.md)


This folder is the clean-C migration of the Strike Lite gameplay core and a small Raylib desktop frontend. Movement, settings, match rules/session, economy, objectives, match runtime, input, player combat, the fixed-step game loop, procedural audio synthesis, and the Linux UDP 1v1 transport are implemented in **ISO C11**. No C++ source files, C++ standard-library dependencies, or GLM dependency are required. The core and tests build without Raylib; the optional desktop target uses Raylib's C API when the library is installed.

> **Scope note:** the current frontend is a playable prototype with procedural weapons and simplified actors, not a visual-complete port of the original. It connects player input, movement, weapons, hitscan/melee combat, bots, objectives, HUD, pause/buy overlays, and procedural sound. The experimental `--host` / `--join` mode exchanges player snapshots and shot-visual events, but it is not server-authoritative gameplay: remote hits are not validated/applied to the peer's simulation, and the UDP protocol has no encryption or authentication. Original asset import, full menu/options parity, complete audio mix, and production-ready multiplayer remain unfinished.

## What is migrated

- Fixed-tick movement simulation: ground/air acceleration, friction, jump buffering, crouch/crouch-jump, bunnyhopping, jump-throw timing, and movement inaccuracy.
- Collision interface expressed as C function pointers (`mv_world`) instead of a C++ virtual class.
- Movement settings load/save using `key=value` configuration files.
- CS2-style weapon movement speed table.
- AABB, ray/AABB intersection, view-angle helpers, and deterministic PRNG utilities.
- Engine settings (`settings.cfg`): all original control, video, audio, crosshair, match, rules, and 1v1 fields; clamping; and backward-compatible version migration.
- Match rules and session: settings conversion, offline/1v1 defaults, mode-specific round duration, freeze/live/round-end/match-over phases, scoreboard, loss streaks and team reward payouts.
- Economy: money clamping and rewards, player purchases (weapons, armor, defuse kit), offline team restrictions, plus original bot rifle/armor/kit purchasing decisions.
- File logger: elapsed-time timestamps, stderr output, file flushing, rotating `game.log` backups, and a C11 atomic lock for thread-safe writes.
- Weapon catalog and runtime state: built-in definitions, `weapons.cfg` loading with default fallback, recoil patterns, firing, reload, cooldown, equip, inspect, and trick-spin timers.
- Player core: movement adapter (metres in gameplay / Source units in collision), view and recoil return, crouch camera smoothing, health, movement noise, weapon loadout and switching.
- Enemy bot core: visible/heard target selection, idle/patrol/chase/attack/dead state machine, path and collision callbacks, burst fire, hit chance, damage response, and body/head ray hitboxes.
- Level system: dynamic AABB geometry, collision resolution, auto step-up, raycasts, ordered ray-box hits, seeded random open-point sampling, and gameplay metadata.
- Navigation system: the original 64×64 one-metre grid, blocked-cell generation, nearest-free-cell recovery, A* with no diagonal corner cutting, low-obstacle line checks, path straightening, reusable scratch buffers, and callback adapters for the enemy world.
- Objective systems: dropped/carried/planted/defused/exploded bomb transitions, planting and defusing timers (including kits), beeps, bomb rewards, Push capture/decay, Base Defense core damage, bot objective holds and original win conditions.
- Headless match coordinator: map/nav setup, teams and bot roster, original difficulty presets (0.7/1.0/1.35), spawn rotation, round reset/loadout rules, bot buying, bot AI ticks, damage/armor/death handling, kill rewards and objective event forwarding.
- Five map layouts: Citadel, Depot, Silo, Obelisk and Foundry, including boxes, materials, atmosphere, spawn points, objective zones, and bot hold positions.
- Nineteen standalone C test executables covering movement, settings, match rules/session, logger, weapon/player/enemy, level/maps, A*, economy, objectives/runtime, input, combat, game loop/audio callbacks, procedural sound synthesis, and UDP loopback synchronization/event ACKs.

## Build

Requirements: CMake 3.16+ and a C11 compiler (GCC, Clang, or MSVC).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/movement_test
./build/settings_test
./build/match_rules_test
./build/log_test
./build/weapon_test
./build/player_test
./build/enemy_test
./build/level_test
./build/nav_test
./build/economy_test
./build/match_session_test
./build/objectives_test
./build/match_runtime_test
```

## Optional Raylib desktop app (Linux)

Install Raylib development files for your distribution (package names vary: commonly `libraylib-dev` on Debian/Ubuntu, `raylib` on Arch, or `raylib-devel` on Fedora). Then configure and build:

```sh
# Remove a previous failed Raylib build before reconfiguring.
rm -rf build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DSTRIKE_BUILD_RAYLIB_APP=ON -DSTRIKE_FETCH_RAYLIB=ON
cmake --build build --parallel
./build/strike_lite
```

`STRIKE_FETCH_RAYLIB=ON` makes CMake download Raylib 5.0 if it is not installed system-wide. This requires internet access and the Linux development packages required by GLFW/X11/OpenGL. For fetched Raylib builds on Linux, this CMake project sets the POSIX feature-test macros (`_POSIX_C_SOURCE=200809L` and `_DEFAULT_SOURCE`) on Raylib itself; the game code remains strict C11. To use a system-installed Raylib instead, omit `STRIKE_FETCH_RAYLIB`.

The app uses procedural map materials and team-specific first-person models. Actors use primitive geometry. It includes a basic first-person camera, HUD, pause screen, buy overlay, player movement/combat, procedural sounds and an experimental remote-player view.

### Experimental UDP 1v1 transport

On Linux, the POSIX UDP module is built even without Raylib. When the desktop app is available:

```sh
# Host on UDP port 27015 (default)
./build/strike_lite --host

# Or choose a port
./build/strike_lite --host 28015

# Join an IPv4 address or DNS name
./build/strike_lite --join 127.0.0.1:27015
```

The two peers exchange movement/round snapshots and shot-visual events using the original `SLMP` protocol version 2. This is currently a transport/visualization layer, not authoritative multiplayer combat. Forward the chosen UDP port through your router/firewall for internet play; both peers must use the same compatible map/rules. Do not expose this protocol to untrusted networks as a secure game server.

If Raylib is not installed, CMake prints a message and builds only the C11 libraries and tests. To explicitly disable the app target use `-DSTRIKE_BUILD_RAYLIB_APP=OFF`.

On Windows with a multi-configuration generator:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## C API sketch

```c
#include "Movement/movement_system.h"
#include "Movement/weapon_speeds.h"

mv_config config = mv_config_default();
mv_system movement;
mv_state player;
mv_system_init(&movement, &config);
mv_state_init(&player);

const mv_weapon_speed_def *ak_def = mv_find_weapon_speed("ak47");
mv_weapon_speed ak = mv_to_weapon_speed(ak_def);

/* Provide `mv_world` callbacks for collision and free-space tests, then call: */
/* mv_events ev = mv_system_tick(&movement, &player, &input, &ak, false, &world, -1.0f); */
```

## Navigation and enemy integration

The Nav module owns its scratch buffers and reuses them between path queries. It is intentionally single-threaded, matching the original game implementation. Bind all three enemy world callbacks to the same `strike_nav` context so movement/raycast use its Level and path requests use its A* grid:

```c
#include "Game/nav.h"
#include "Game/enemy.h"

strike_nav nav;
strike_enemy_world world;

if (!strike_nav_init(&nav, &level)) {
    /* handle allocation or map-build failure */
}
world.context = &nav;
world.raycast = strike_nav_raycast_callback;
world.move_character = strike_nav_move_callback;
world.find_path = strike_nav_find_path_callback;

/* Pass &world to strike_enemy_update(...). */
/* After replacing map geometry in-place, call strike_nav_rebuild(&nav). */

strike_nav_destroy(&nav);
```

## Layout

- `src/Movement/` — C11 movement model and movement configuration API.
- `src/Engine/` — C11 settings, match rules/session, logger, input bindings and procedural audio synthesis.
- `src/Game/` — C11 weapon, player, enemy, economy, level/map, navigation, objectives, match runtime, combat and game loop.
- `src/Net/` — Linux/POSIX UDP 1v1 transport and protocol-v2 packet serialization.
- `app/` — optional Raylib C desktop frontend and Raylib audio adapter.
- `src/Math/` — header-only C math helpers.
- `tests/` — nineteen independent test executables for gameplay modules, input/combat/game-loop integration, audio synthesis and UDP loopback.
- `assets/`, `resources/` — original project resources retained; the current prototype renders procedural surfaces and simplified actors.

## Remaining work for a full game port

1. Replace the prototype renderer with the original model/material/viewmodel pipeline, animation and effects.
2. Finish original menus, settings/options screens and HUD details.
3. Complete audio parity (positional mix, occlusion and all gameplay cues).
4. Make multiplayer authoritative: remote hit validation/application, round ownership, map/rule negotiation, prediction/interpolation, security and reconnect handling.
5. Add Windows networking/platform support and polished installers/packaging.
6. Run broader end-to-end gameplay comparisons against the original executable.

The original project and assets are not modified by this migration output.
