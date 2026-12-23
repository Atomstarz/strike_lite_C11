# Porting status

This is a progressively migrated C11 version of Strike Lite. It now includes a headless C11 gameplay core, an optional Raylib desktop prototype, procedural sound synthesis, and a Linux/POSIX UDP transport.

- [x] C-only CMake project (`LANGUAGES C`), ISO C11, strict warnings
- [x] Movement data model, simulation, configuration load/save and weapon speed table
- [x] AABB/ray geometry helpers and deterministic RNG
- [x] Engine settings load/save, bounds validation and legacy-format migration
- [x] Match rules and session state machine: freeze/live/round-end/match-over, scoreboard, loss streaks and team payouts
- [x] File logger with rotation, stderr mirroring, flush-on-write and C11 atomic locking
- [x] Weapon catalog/configuration, recoil pattern, firing/reload/equip state
- [x] Economy: capped wallet, player weapon/armor/kit purchases and bot buy decisions
- [x] Player core: movement integration, view/recoil, health, noise, loadout and switching
- [x] Enemy bot core: target sensing, patrol/chase/attack states, burst fire, hit probability and damage/hitboxes
- [x] Level geometry/collision and eight arenas and a practice range
- [x] Navigation grid and A* pathfinding, path straightening and Level/Enemy callback adapters
- [x] Objective state machines: bomb pickup/drop/plant/beep/defuse/explosion, Push capture and Base Defense core damage
- [x] Headless match runtime: map/nav setup, player/bot roster, team spawns, round reset, bot buying, bot AI ticking, damage/death handling and objective updates
- [x] Input system: configurable bindings, keyboard/mouse actions, mouse capture and toggle controls
- [x] Player hitscan/melee combat: spread, head/body ray hits, material penetration, range falloff, armor, tracers and impacts
- [x] Fixed-step game loop: input, movement, weapon state, scoping, firing/reload, buy/pause and match updates
- [x] Procedural C11 PCM sound synthesis for the original 11 sound cues
- [x] Raylib 5.x desktop prototype: first-person camera, material shaders and simplified actors, HUD, pause and buy overlays
- [x] Raylib audio adapter with generated weapon/UI/hit sounds
- [x] Linux/POSIX UDP transport compatible with original `SLMP` protocol v2: host/join, state snapshots, ping, event ACK/retry and timeout
- [x] 18 standalone CTest executables, including loopback network, audio synthesis and game-loop callback tests
- [x] C11 weapon poses, 17 weapon variants, per-item finishes and path checks
- [ ] Full visual parity: original models, textures/material pipeline, viewmodels and animation system
- [ ] Full menus/options and original UI/UX parity
- [ ] Authoritative multiplayer: remote hit validation/application, server-owned rounds, map/rule negotiation, prediction/interpolation and robust reconnect UX
- [ ] Network security: authentication, anti-replay, packet validation limits and optional encryption
- [ ] Complete audio behavior parity: positional sound mix, occlusion, all gameplay events and quality tuning
- [ ] Windows networking/platform layer and polished installers/packaging
- [ ] End-to-end gameplay parity tests against the original executable

## Arsenal verification

GCC and the supplied Raylib 5.0 static library built the Linux client. The 21 test binaries cover gameplay, inventory persistence, network loopback and duel logic. Two additional EGL programs check the menu interactions and 3D presentation. See docs/verification.txt. Window input on hardware, physical audio, local network play between two machines and laptop frame timing remain unverified.

## Linux Raylib build fix

The optional fetched-Raylib build now adds `_POSIX_C_SOURCE=200809L` and `_DEFAULT_SOURCE` to the Raylib target only. This keeps POSIX declarations (`struct timespec`, `nanosleep`, `clock_gettime`, and `readlink`) visible while the Strike Lite sources remain strict C11. A clean `build/` directory is recommended after updating this CMake change. GCC `-Wstringop-overflow` diagnostics from Raylib's bundled `jar_mod.h` are third-party warnings and were not the fatal errors shown in the reported build log.
