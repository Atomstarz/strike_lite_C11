# C11 migration notes

## Design decisions

- C++ namespaces became file/module prefixes (`mv_`, `strike_`).
- Aggregate C++ classes used as value types became C `struct` types with explicit initializers.
- `MovementSystem` became `mv_system`, an ordinary value type initialized with `mv_system_init()`.
- The C++ `IWorldCollision` virtual interface became `mv_world`, which carries a context pointer and two function pointers. This keeps collision ownership outside the movement code and allows game, test, or server implementations to supply their own world.
- C++ vectors and operator overloads became small inline operations over `mv_vec3`.
- `MovementConfig` member-pointer reflection was replaced by explicit field tables implemented with C preprocessor lists. The on-disk `key=value` names are kept compatible with the original movement configuration format.
- The source used `<random>`/`std::mt19937`; the new optional math helper uses an explicitly seeded small PRNG. It is deterministic and dependency-free, but its sequence is not intended to match `std::mt19937`.
- The test harness is C11 and keeps assertions enabled in Release builds so CTest actually checks conditions.

## Compatibility boundaries

The movement model preserves the original formulas and order of operations, including the fixed simulation tick, half-step gravity, air acceleration cap, jump buffer, landing window, and sub-tick jump correction. It still requires a host-provided collision implementation. This module does not include the original renderer, map collision implementation, bot navigation, weapon firing, or game loop yet.

## Engine settings and logging

- `Settings` became `strike_settings`, a plain C11 struct. `strike_settings_default`, `strike_settings_load`, `strike_settings_clamp`, and `strike_settings_save` replace constructors, static methods, and `std::clamp` usage. Existing `key=value` names and the `sens_v`, `disp_v`, and `keys_v` migration behavior are retained. The multiplayer address uses a bounded C character array.
- `Log` became `strike_log_*`. It uses C stdio, POSIX directory creation on Linux, monotonic POSIX timestamps, rotating `game.log` backups, and a C11 `atomic_flag` lock instead of `std::mutex`. The Windows timestamp fallback uses C11 `timespec_get`; the platform layer can later provide any stricter native timing requirement.
- `settings_test` and `log_test` validate file round trips, legacy settings versions, range clamping, missing-file behavior, log formatting, and backup rotation.


## Weapon and player gameplay core

- `WeaponDef`/`Weapon` became `strike_weapon_def` and `strike_weapon`, using bounded C arrays for names, asset paths, and recoil patterns. The weapon catalog reads the original version-4 `weapons.cfg` key/value format and falls back to the built-in configuration. Runtime state covers magazine/reserve ammo, cooldown, reload, equip, inspect, spray index, and deterministic recoil RNG.
- `Player` became `strike_player`. The public gameplay position/velocity are in metres, while the movement simulation and collision callbacks remain in Source movement units (40 units per metre); `strike_player_tick` is the explicit adapter between the two. View angles, recoil return, crouch camera smoothing, health, footstep/landing noise, loadout ownership, and weapon switching are represented as C functions over a plain struct.
- `weapon_test` and `player_test` cover configuration fallback/migration, firing and reload behavior, recoil determinism, loadout ownership/switching, view/recoil smoothing, and movement integration against a small test collision world.


## Enemy AI core

- `Enemy` became `strike_enemy`, a C11 state struct with an explicit seeded PRNG. The update function preserves target selection by visibility/hearing, last-known-position memory, Idle/Patrol/Chase/Attack/Dead transitions, strafing, burst fire cadence, hit probability, damage generation, stuck recovery, and dead-time tracking.
- `Level` and `Nav` dependencies are represented by `strike_enemy_world` callbacks for raycasts, character collision movement, and path queries. This avoids coupling AI logic to a C++ map class and lets tests provide a deterministic mock world. The real level and navigation modules must implement these callbacks during later integration.
- Body/head ray tests use the shared C `strike_aabb` and `strike_ray_aabb` helpers. `enemy_test` checks sensing, state transitions, firing, navigation callback use, damage/death, and hitbox selection.


## Match rules and economy modules (C11)

`Engine/match_rules.{h,c}` extracts the original `Game::applyRules` and `Game::reward` calculations. `strike_match_rules_from_settings` preserves offline versus 1v1 fallback values; `strike_match_round_duration` preserves the 115/120/150-second mode defaults and 120-second 1v1 default.

`Game/economy.{h,c}` extracts the original money cap, `Game::tryBuy`, and `Game::botBuy` decision rules. A `strike_economy` wallet holds the player's cash independently of `strike_player`; bot cash remains in `strike_enemy.money`, as in the original data model. Bot kit chance uses an explicitly supplied `strike_rng` so tests and replays are deterministic.

These modules are intentionally not yet wired into a complete `strike_game` coordinator: the round lifecycle, bomb/push/core objective state machines, score distribution, and the renderer/UI integration remain separate porting tasks.


## Match session, objectives and runtime coordinator

- `Game::updateMatch`, `startMatch`, `startRound` and `endRound` are split across `Engine/match_session.{h,c}` and `Game/match_runtime.{h,c}`. The session owns the round phase timer, score, loss streaks, match winner and reward formula; a payout callback applies money to the player wallet and team bots.
- `Game::updateObjectives` is represented by `Game/objectives.{h,c}`. It handles dropped-bomb pickup, planting progress, planted-bomb timer/beep cadence, kit/non-kit defuse progress, Push capture/decay, bot core attacks, player core damage entry point and the original elimination/time win conditions.
- `strike_match_runtime` owns the headless match's map/nav, player, enemy roster, weapon catalog, wallet, session and objectives. It builds target lists and ticks each bot before objective resolution, just as the original `GameMatch.cpp` update order does. It also exposes buy/damage/team/alive-count methods for the future input and weapon layers.
- Raylib drawing, HUD feed strings, audio playback, player input and the complete player shooting pipeline are intentionally outside this headless coordinator. The runtime forwards objective, bot-shot, hurt and death events through a callback for those future systems.
- `match_session_test`, `objectives_test` and `match_runtime_test` cover phase transitions, rewards/streaks, bomb plant/defuse/explosion, dropped-bomb pickup, zone capture, core damage, team spawns, bot roster, purchases, damage and round completion.


## Input, combat and fixed-step game loop

- `Engine/input.{h,c}` replaces the C++ input handler with configurable C action bindings and a backend callback table. The Raylib adapter supplies keyboard, mouse, wheel and cursor-capture functions.
- `Game/combat.{h,c}` implements the player hitscan/melee path in C: seeded spread, level obstruction rays, ordered material penetration, body/head hits, armor/range damage, tracers, impact rings and recoil punch.
- `Game/game_loop.{h,c}` coordinates input, the fixed player tick, view/scope, weapon timers, player fire/reload, bot/objective/match updates, pause and the freeze-time buy panel. Audio is exposed as a callback so headless tests remain independent of Raylib.

## Procedural audio

`Engine/audio.{h,c}` synthesizes the original eleven short mono 16-bit cues procedurally. It has no external sound-file dependency and is tested for deterministic output. `app/audio_raylib.{h,c}` converts those samples into Raylib `Sound` objects and plays them through the C API.

## UDP 1v1 transport

`Net/net_udp.{h,c}` is a Linux/POSIX C port of the original `Net1v1` protocol-v2 transport. It keeps the original `SLMP` packet magic and state/event field order, sends nonblocking UDP snapshots, tracks ping/timeout, acknowledges event IDs, suppresses duplicate events and retries unacknowledged events. Its loopback test exercises a local host/client connection and event delivery. This is a transport layer only: it is not an authoritative anti-cheat/server simulation and is not encrypted or authenticated.

## Optional Raylib prototype

`app/main_raylib.c` is a C11 desktop shell built when CMake finds Raylib. It integrates the game loop, first-person camera, primitive map/actor rendering, HUD, pause/buy overlays, procedural audio, and optional `--host` / `--join` UDP snapshot display. The app is a gameplay prototype, not yet a complete visual recreation: original animated models/viewmodels, material pipeline, complete menu/options UI and fully authoritative multiplayer remain out of scope.
