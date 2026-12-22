#!/bin/bash
set -euo pipefail
export CMAKE_BUILD_PARALLEL_LEVEL=4
prefix="$PWD/build/win-deps"
mkdir -p "$prefix" release
extension() {
  local project=$1 version=$2 hash=$3
  shift 3
  local src="build/$project"
  curl -fsSL --retry 3 "https://codeload.github.com/libsdl-org/$project/tar.gz/refs/tags/release-$version" -o "$src.tar.gz"
  echo "$hash  $src.tar.gz" | sha256sum -c -
  mkdir -p "$src"
  # Xcode framework symlinks aren't needed and cannot be created on this runner.
  tar xzf "$src.tar.gz" --exclude='*/Xcode/*' --strip-components=1 -C "$src"
  cmake -S "$src" -B "$src/out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=ON "$@"
  cmake --build "$src/out" --target install
}
extension SDL_image 2.8.8 2bd2c17cab3744ebfe7351ded8c70dc2078d8c7c24eb9f4ebb1b26a623e2a747 \
  -DSDL2IMAGE_SAMPLES=OFF -DSDL2IMAGE_TESTS=OFF -DSDL2IMAGE_WEBP=OFF -DSDL2IMAGE_JPG=OFF \
  -DSDL2IMAGE_TIF=OFF -DSDL2IMAGE_AVIF=OFF -DSDL2IMAGE_JXL=OFF -DSDL2IMAGE_DEPS_SHARED=OFF
extension SDL_mixer 2.8.1 63804b4b2ba503865c0853f102231aeff489b1dfc6dea4750a69e2a8ef54b2bb \
  -DSDL2MIXER_SAMPLES=OFF -DSDL2MIXER_MOD=OFF -DSDL2MIXER_OPUS=OFF -DSDL2MIXER_WAVPACK=OFF \
  -DSDL2MIXER_MIDI_FLUIDSYNTH=OFF -DSDL2MIXER_VORBIS=STB -DSDL2MIXER_GME=OFF
cmake -G Ninja -S . -B build/windows -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix"
cmake --build build/windows --target freesynd
pkg=build/OpenSynd
mkdir -p "$pkg/licenses"
cp build/windows/src/opensynd.exe "$prefix"/bin/*.dll "$pkg/"
# SDL2-compat loads SDL3 dynamically on recent MSYS2 installations.
if [[ -f "$MINGW_PREFIX/bin/SDL3.dll" ]]; then cp "$MINGW_PREFIX/bin/SDL3.dll" "$pkg/"; fi
cp -R data README.md INSTALL COPYING AUTHORS "$pkg/"
for project in SDL_image SDL_mixer; do
  cp "build/$project/LICENSE.txt" "$pkg/licenses/$project.txt"
done
# Walk the PE imports to include only the required MinGW runtime DLLs.
copy_deps() {
  local dll
  while read -r dll; do
    if [[ -f "$MINGW_PREFIX/bin/$dll" && ! -f "$pkg/$dll" ]]; then
      cp "$MINGW_PREFIX/bin/$dll" "$pkg/"
      copy_deps "$pkg/$dll"
    fi
  done < <(objdump -p "$1" | awk '/DLL Name:/ {print $3}' | tr -d '\r')
}
for binary in "$pkg"/*.exe "$pkg"/*.dll; do copy_deps "$binary"; done
for dir in "$MINGW_PREFIX"/share/licenses/{SDL*,sdl*,libpng,zlib,gcc*,libiconv*,winpthreads*,libwinpthread*}; do
  if [[ -d "$dir" ]]; then cp -r "$dir" "$pkg/licenses/"; fi
done
version=$("$pkg/opensynd.exe" --help | tr -d '\r' | sed -n '1s/^OpenSynd v//p')
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+$ ]]
cd build
zip -qr "../release/OpenSynd-$version-windows-x64.zip" OpenSynd
