#!/usr/bin/env bash
# Standalone Linux validation without CMake. Never run tests in the settings folder.
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d "$PWD/build-check.XXXXXX")
trap 'rm -rf -- "$out"' EXIT
compiler=${CC:-cc}
flags=(-std=c11 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -ffp-contract=off -Isrc -Iapp)
for file in src/*/*.c; do
    "$compiler" "${flags[@]}" -c "$file" -o "$out/$(basename "${file%.c}").o"
done
passed=0
for test in tests/*.c; do
    "$compiler" "${flags[@]}" "$test" "$out"/*.o -lm -pthread -o "$out/test"
    echo "$test"
    (cd "$out"; ./test)
    ((passed+=1))
done
echo "$passed tests passed"
if [[ -n ${RAYLIB_DIR:-} ]]; then
    mkdir -p build
    flags+=("-I$RAYLIB_DIR/include")
    libs=("$RAYLIB_DIR/libraylib.a" -lm -ldl -pthread -l:libGL.so.1)
    "$compiler" "${flags[@]}" app/*.c "$out"/*.o "${libs[@]}" -o "$out/strike_lite"
    if [[ ${PREVIEW:-0} == 1 ]]; then
        "$compiler" "${flags[@]}" tools/preview_egl.c app/surfaces.c app/viewmodel.c "$out"/*.o "${libs[@]}" -l:libEGL.so.1 -o "$out/render"
        "$compiler" "${flags[@]}" tools/ui_egl.c app/interface.c app/operator.c app/surfaces.c app/viewmodel.c "$out"/*.o "${libs[@]}" -l:libEGL.so.1 -o "$out/ui"
        # Меню сохраняет настройки только в изолированном каталоге.
        ln -s "$PWD/assets" "$out/assets"
        ln -s "$PWD/build" "$out/build"
        (cd "$out"; EGL_PLATFORM=surfaceless ./ui)
        "$compiler" "${flags[@]}" -DW=1280 -DH=720 tools/ui_egl.c app/interface.c app/operator.c app/surfaces.c app/viewmodel.c "$out"/*.o "${libs[@]}" -l:libEGL.so.1 -o "$out/ui720"
        (cd "$out"; EGL_PLATFORM=surfaceless ./ui720)
        EGL_PLATFORM=surfaceless "$out/render" movie
    fi
    mv "$out/strike_lite" build/strike_lite
fi
