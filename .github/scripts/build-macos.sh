#!/bin/bash
set -euo pipefail
export CMAKE_BUILD_PARALLEL_LEVEL=4
prefix="$PWD/build/deps"
mkdir -p "$prefix"
build_sdl() {
  local project=$1 version=$2 hash=$3
  shift 3
  local src="build/$project-$version"
  curl -fsSL --retry 3 "https://codeload.github.com/libsdl-org/$project/tar.gz/refs/tags/release-$version" -o "$src.tar.gz"
  echo "$hash  $src.tar.gz" | shasum -a 256 -c -
  mkdir -p "$src"
  tar xzf "$src.tar.gz" --strip-components=1 -C "$src"
  cmake -S "$src" -B "$src/out" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=ON "$@"
  cmake --build "$src/out" --target install
  cp "$src/LICENSE.txt" "$prefix/$project.txt"
}

# Keep codec dependencies inside the two SDL extensions.
build_sdl SDL_image 2.8.8 2bd2c17cab3744ebfe7351ded8c70dc2078d8c7c24eb9f4ebb1b26a623e2a747 \
  -DSDL2IMAGE_SAMPLES=OFF -DSDL2IMAGE_TESTS=OFF -DSDL2IMAGE_WEBP=OFF \
  -DSDL2IMAGE_TIF=OFF -DSDL2IMAGE_AVIF=OFF -DSDL2IMAGE_JXL=OFF
build_sdl SDL_mixer 2.8.1 63804b4b2ba503865c0853f102231aeff489b1dfc6dea4750a69e2a8ef54b2bb \
  -DSDL2MIXER_SAMPLES=OFF -DSDL2MIXER_MOD=OFF -DSDL2MIXER_OPUS=OFF -DSDL2MIXER_WAVPACK=OFF \
  -DSDL2MIXER_MIDI_FLUIDSYNTH=OFF -DSDL2MIXER_VORBIS=STB -DSDL2MIXER_GME=OFF
cmake -S . -B build/dist -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$prefix;$(brew --prefix)" \
  -DPNG_PNG_INCLUDE_DIR="$(brew --prefix libpng)/include"
cmake --build build/dist --target freesynd
app=build/dist/src/OpenSynd.app
licenses="$app/Contents/Resources/Licenses"
mkdir -p "$licenses"
cp COPYING "$prefix"/SDL_*.txt "$licenses/"
cp "$(brew --prefix sdl2)/LICENSE.txt" "$licenses/SDL2.txt"
cp "$(brew --prefix libpng)/LICENSE" "$licenses/libpng.txt"
python3 .github/scripts/bundle-macos.py "$app" "$prefix/lib"
