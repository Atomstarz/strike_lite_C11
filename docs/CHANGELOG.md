# Изменения относительно 8054116

## [IMPLEMENTED] 0.2 Gunplay Reforged

- [DONE] Для 13 стволов зафиксированы параметры первой пули. У пяти автоматов отдельные рисунки. Убраны зависимость от номера варианта и скачок разброса. Усилены штрафы при падении и приземлении.
- [DONE] Ограничено поглощение урона. В магазине появились шлем, комплект и ремонт. Защита выжившего сохраняется. В бесплатном 5×5 стартовый комплект полный.
- [DONE] Введены семь поворачивающихся зон, общие множители урона, правила материалов и буфер пересечений карты. В дуэли учитывается присед. Для ботов с обычным оружием убраны фиксированные 30 и 22 единицы урона.
- [PARTIAL] Оставшиеся ограничения и объём проверок приведены в KNOWN_ISSUES.md и TEST_REPORT.md.

### [DONE] Созданы

- `assets/weapons/gunplay.cfg`
- `docs/ARCHITECTURE.md`
- `docs/CHANGELOG.md`
- `docs/KNOWN_ISSUES.md`
- `docs/ROADMAP.md`
- `docs/TECHNICAL_AUDIT.md`
- `docs/TEST_REPORT.md`
- `src/Game/gunplay.inc`
- `tests/gunplay_test.c`
- `tools/embed_gunplay.py`

### [DONE] Изменены

- `.gitignore`
- `CMakeLists.txt`
- `app/interface.c`
- `app/main_raylib.c`
- `docs/BOXES_RU.md`
- `docs/CONSOLE_RU.md`
- `src/Game/armory.c`
- `src/Game/combat.c`
- `src/Game/duel.c`
- `src/Game/economy.c`
- `src/Game/economy.h`
- `src/Game/enemy.c`
- `src/Game/enemy.h`
- `src/Game/game_loop.c`
- `src/Game/level.c`
- `src/Game/level.h`
- `src/Game/match_runtime.c`
- `src/Game/match_runtime.h`
- `src/Game/player.c`
- `src/Game/player.h`
- `src/Game/pose.c`
- `src/Game/weapon.c`
- `src/Game/weapon.h`
- `tests/boxes_test.c`
- `tests/duel_test.c`
- `tests/enemy_test.c`
- `tests/game_loop_test.c`
- `tests/player_test.c`
- `tests/weapon_test.c`
