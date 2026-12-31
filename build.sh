#!/usr/bin/env bash
# Builds "dist/Marekovo CNFko.exe" on Linux. The version number comes from the VERSION file.
# The compiler (llvm-mingw) is a plain folder in ~/.cache, downloaded on first use.
# With --test the program looks for cnftest.exe instead of cnf.exe and is saved as "dist/test.exe".
set -euo pipefail
cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
COMPILER_VERSION=llvm-mingw-20261215-msvcrt-ubuntu-22.04-x86_64
COMPILER=~/.cache/$COMPILER_VERSION/bin/x86_64-w64-mingw32
if [[ ! -x $COMPILER-clang++ ]]; then
  curl -fsSL "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$COMPILER_VERSION.tar.xz" | tar xJ -C ~/.cache
fi

version=$(<VERSION)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "VERSION must look like 1.2.3, not '$version'" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cat > "$work/version.h" <<H
#define APP_VERSION "$version"
#define APP_VERSION_WIDE L"$version"
#define APP_VERSION_NUMBERS ${version//./,},0
H

options=(-O2 -s -static -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000008
  -Wno-c23-extensions "-I$work")
output="dist/Marekovo CNFko.exe"
if [[ ${1:-} == --test ]]; then options+=(-DTEST_BUILD); output=dist/test.exe; fi

for source in third_party/minhook/src/*.c third_party/minhook/src/hde/hde64.c; do
  "$COMPILER-clang" -O2 -c "$source" -o "$work/$(basename "$source").o"
done
"$COMPILER-clang++" "${options[@]}" -std=c++23 -shared src/dark-dll.cpp "$work"/*.o -o "$work/dark.dll" \
  -lcomctl32 -luxtheme -ldwmapi -lgdi32
(cd src && "$COMPILER-windres" "-I$work" launcher.rc "$work/launcher.res.o")
mkdir -p dist
"$COMPILER-clang++" "${options[@]}" -std=c++23 -municode -mwindows "--embed-dir=$work" src/launcher.cpp \
  "$work/launcher.res.o" -o "$output" -lshell32 -lgdi32
echo "Built $output, version $version"
