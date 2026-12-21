#!/bin/bash
set -euo pipefail
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-6}
export MACOSX_DEPLOYMENT_TARGET=15.0
sdk=$(xcrun --show-sdk-path)
arches='arm64;x86_64'
prefix="$PWD/build/deps"
mkdir -p "$prefix"
build_dependency() {
  local repo=$1 version=$2 hash=$3
  local project=${repo##*/}
  shift 3
  local src="build/$project-$version"
  curl -fsSL --retry 3 "https://codeload.github.com/$repo/tar.gz/refs/tags/$version" -o "$src.tar.gz"
  echo "$hash  $src.tar.gz" | shasum -a 256 -c -
  mkdir -p "$src"
  tar xzf "$src.tar.gz" --strip-components=1 -C "$src"
  cmake -S "$src" -B "$src/out" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_SYSROOT="$sdk" \
    -DCMAKE_OSX_ARCHITECTURES="$arches" -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_PREFIX_PATH="$prefix" -DBUILD_SHARED_LIBS=ON "$@"
  cmake --build "$src/out" --target install
  if [[ "$project" == libpng ]]; then
    cp "$src/LICENSE" "$prefix/libpng.txt"
  else
    cp "$src/LICENSE.txt" "$prefix/$project.txt"
  fi
}

# Homebrew bottles may require a newer macOS than the app itself.
build_dependency libsdl-org/SDL release-2.32.10 03f9d7c191a837525c9cda6406af2f2e48be02b5e7eb03d949cc9f1e9ca41c8b \
  -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_TESTS=OFF
build_dependency pnggroup/libpng v1.6.59 2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5 \
  -DPNG_HARDWARE_OPTIMIZATIONS=OFF -DPNG_STATIC=OFF -DPNG_FRAMEWORK=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DZLIB_ROOT="$sdk/usr"
# Keep codec dependencies inside the two SDL extensions.
build_dependency libsdl-org/SDL_image release-2.8.8 2bd2c17cab3744ebfe7351ded8c70dc2078d8c7c24eb9f4ebb1b26a623e2a747 \
  -DSDL2IMAGE_SAMPLES=OFF -DSDL2IMAGE_TESTS=OFF -DSDL2IMAGE_WEBP=OFF \
  -DSDL2IMAGE_TIF=OFF -DSDL2IMAGE_AVIF=OFF -DSDL2IMAGE_JXL=OFF
build_dependency libsdl-org/SDL_mixer release-2.8.1 63804b4b2ba503865c0853f102231aeff489b1dfc6dea4750a69e2a8ef54b2bb \
  -DSDL2MIXER_SAMPLES=OFF -DSDL2MIXER_MOD=OFF -DSDL2MIXER_OPUS=OFF -DSDL2MIXER_WAVPACK=OFF \
  -DSDL2MIXER_MIDI_FLUIDSYNTH=OFF -DSDL2MIXER_VORBIS=STB -DSDL2MIXER_GME=OFF
cmake -S . -B build/dist -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_SYSROOT="$sdk" \
  -DCMAKE_OSX_ARCHITECTURES="$arches" -DCMAKE_PREFIX_PATH="$prefix" -DZLIB_ROOT="$sdk/usr" \
  -DPNG_PNG_INCLUDE_DIR="$prefix/include" -DPNG_LIBRARY_RELEASE="$prefix/lib/libpng16.16.dylib"
cmake --build build/dist --target freesynd
app=build/dist/src/OpenSynd.app
licenses="$app/Contents/Resources/Licenses"
mkdir -p "$licenses"
cp COPYING "$prefix"/SDL*.txt "$prefix/libpng.txt" "$licenses/"
python3 .github/scripts/bundle-macos.py "$app" "$prefix/lib"
