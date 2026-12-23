# Build Strike Lite C11 on Linux

The C11 core and tests do not require Raylib. The optional desktop prototype requires Raylib 5.x development files.

## 1. Install build tools

### Ubuntu / Debian / Linux Mint
```bash
sudo apt update
sudo apt install build-essential cmake unzip
# Optional desktop frontend; package availability depends on distro release:
sudo apt install libraylib-dev
```

### Fedora
```bash
sudo dnf install gcc clang cmake make unzip
# Optional desktop frontend:
sudo dnf install raylib-devel
```

### Arch Linux / Manjaro
```bash
sudo pacman -S --needed base-devel cmake unzip
# Optional desktop frontend:
sudo pacman -S --needed raylib
```

### openSUSE
```bash
sudo zypper install gcc clang cmake make unzip
# Optional desktop frontend (package/repository availability varies):
sudo zypper install raylib-devel
```

## 2. Extract the project

```bash
cd ~/Downloads
unzip -o strike_lite_c11_linux_full.zip
cd strike_lite_c11
```

## 3. Build and run all tests

```bash
# Remove the previous failed build directory so CMake regenerates everything.
rm -rf build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DSTRIKE_BUILD_RAYLIB_APP=ON -DSTRIKE_FETCH_RAYLIB=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

There are 18 CTest tests. `STRIKE_FETCH_RAYLIB=ON` downloads Raylib 5.0 when it is not installed system-wide (requires internet access and X11/OpenGL development packages). On Linux, CMake defines `_POSIX_C_SOURCE=200809L` and `_DEFAULT_SOURCE` **only for the fetched Raylib target**, so its `timespec`, `nanosleep`, `clock_gettime` and `readlink` declarations remain visible while the game code stays strict C11. If you omit this option and Raylib is not installed, CMake still builds the C11 libraries and tests and prints that the optional desktop app is skipped.

Run individual checks:

```bash
ctest --test-dir build -R movement_core --output-on-failure
ctest --test-dir build -R game_combat --output-on-failure
ctest --test-dir build -R engine_audio_synthesis --output-on-failure
ctest --test-dir build -R net_udp_loopback --output-on-failure
```

## 4. Run the desktop prototype (requires Raylib)

```bash
./build/strike_lite
```

The app is currently a functional prototype with primitive 3D geometry, first-person camera, input, movement, bots, weapon firing, HUD, pause and a basic buy panel. Models, viewmodels, full menus and complete original visual/audio parity are still in progress.

## 5. Experimental UDP 1v1 mode (requires Raylib for the app)

Host:
```bash
./build/strike_lite --host
# Or specify a UDP port:
./build/strike_lite --host 28015
```

Join:
```bash
./build/strike_lite --join 127.0.0.1:27015
# DNS names are also accepted:
./build/strike_lite --join example.playit.gg:28015
```

The UDP library can also be used independently of the desktop app through `Net/net_udp.h`. It exchanges state snapshots and acknowledged shot-visual events using the original SLMP v2 packet format. It is not yet server-authoritative combat and does not provide authentication/encryption. For internet use, configure router/firewall forwarding for the host's UDP port.

## 6. Sanitizer build

```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build-sanitize --parallel
ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-sanitize --output-on-failure
```

## 7. Make targets

```bash
make build
make test
make clean
```
