# Strike Lite C11 · Foundry

## Запуск

В каталоге готовой Linux-сборки выполните одну из команд.

```sh
./strike_lite --foundry ct
./strike_lite --foundry t
./strike_lite
```

Первая команда запускает карту за КТ, вторая за атаку. Третья берёт карту и сторону из settings.cfg. Для постоянного выбора Foundry укажите map=4. Аргументы --foundry действуют только на время запуска. Сборка для Linux x86-64 требует glibc 2.38 или новее, графический сеанс X11 или XWayland и OpenGL 3.3. При потере прав на запуск выполните chmod +x strike_lite.

Клавиша B открывает закупку, F запускает осмотр, R перезаряжает оружие или вращает нож. Колесо переключает оружие. В начальном раунде покупка дорогой винтовки зависит от бюджета. Урон и цены не менялись.

На A ведёт западный проход вдоль крепостной стены. Галерея доступна по лестнице в дальнем углу. Путь к B проходит под балками турбинного зала. В центре контейнеры прерывают прямую линию огня. Серые проёмы соединяют центр с флангами.

## Сборка из исходников

На Linux с GCC и Bash команда `bash tools/check.sh` проверяет 19 модулей и интеграционных сценариев. Для сборки клиента нужны CMake, Git, компилятор, библиотеки разработки X11 и OpenGL. Команды для Debian и Ubuntu с загрузкой Raylib 5.0 из GitHub приведены ниже.

```sh
sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxi-dev libgl1-mesa-dev libglu1-mesa-dev libxcursor-dev libxinerama-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DSTRIKE_BUILD_RAYLIB_APP=ON -DSTRIKE_FETCH_RAYLIB=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
./build/strike_lite --foundry ct
```

Запускайте из корня проекта, где лежат assets и settings.cfg. При наличии распакованного архива с прежней сборкой Raylib 5.0 доступен проверенный вариант без CMake. Передайте путь к каталогу, содержащему include и libraylib.a, через переменную RAYLIB_DIR.

```sh
RAYLIB_DIR=/path/to/raylib bash tools/check.sh
```

Для внеэкранной проверки добавьте переменную PREVIEW=1. Нужны Mesa EGL и libGL. Скрипт запишет 360 кадров build/frame000.ppm … build/frame359.ppm, заменяя файлы с этими именами. Демонстрация использует заданные камеры и состояния оружия. Матч обновляется параллельно при 64 тактах в секунду. Для воспроизведения видео используйте ffmpeg.

```sh
ffmpeg -framerate 30 -i build/frame%03d.ppm -frames:v 360 -c:v libx264 -crf 17 -pix_fmt yuv420p Foundry.mp4
```

## Изменения и ограничения

- src/Game/pose.c вычисляет положение оружия по таймерам игрока. Проверки находятся в tests/pose_test.c.
- app/viewmodel.c строит геометрию пяти моделей и перчаток. app/surfaces.c содержит материалы, разметку и тени. Отделка зависит от команды.
- src/Game/level_maps.c задаёт коллизии и игровые зоны Foundry. tests/nav_test.c проверяет доступность обеих точек для десяти стартовых позиций.
- Игровая логика и клиент написаны на C11. Персонажи в мире остаются упрощёнными. Меню исходной C++-версии, звук и сетевая игра перенесены частично. Онлайн-режим экспериментальный.
- В текущей среде проверены GCC, Raylib 5.0 и внеэкранный OpenGL Mesa. Оконный режим, ввод с физических устройств, вывод звука и загрузка зависимостей через CMake требуют отдельной проверки на компьютере с графическим сеансом.

## Публикация на GitHub

Если рядом с этим файлом лежит StrikeLite.bundle, из его каталога выполните команды ниже. Git создаст новую папку с проектом и историей. Команда push создаёт ветку foundry-c11. Если на GitHub уже есть код, сначала сравните ветки. При независимых историях перенесите изменения в отдельную ветку существующего клона.

```sh
git clone StrikeLite.bundle strike_lite_C11
cd strike_lite_C11
git remote set-url origin https://github.com/Atomstarz/strike_lite_C11.git
git push -u origin HEAD:foundry-c11
```

Для публикации в пустом репозитории сразу в main можно заменить последнюю команду на `git push -u origin HEAD:main`. Если push отклонён, не используйте --force.
