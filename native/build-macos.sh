#!/bin/zsh
set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/native/build"
APP="$ROOT/build/macos/Shellstrike.app"

export PATH="$HOME/Library/Python/3.9/bin:$PATH"

if [[ ! -f "$ROOT/native/vendor/sdl3/include/SDL3/SDL.h" ]]; then
  SDL_TMP="$(mktemp -d)"
  SDL_SRC="$SDL_TMP/SDL-release-3.4.22"
  SDL_BUILD="$SDL_TMP/sdl-build"
  SDL_PREFIX="$ROOT/native/vendor/sdl3"
  curl -fL "https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.4.22.tar.gz" -o "$SDL_TMP/sdl.tar.gz"
  tar -xzf "$SDL_TMP/sdl.tar.gz" -C "$SDL_TMP"
  cmake -S "$SDL_SRC" -B "$SDL_BUILD" -G Ninja -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
  cmake --build "$SDL_BUILD" --parallel 4
  cmake --install "$SDL_BUILD" --prefix "$SDL_PREFIX"
  rm -rf "$SDL_TMP"
fi

cmake -S "$ROOT/native" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --parallel 4

mkdir -p "$ROOT/build/macos"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$APP/Contents/Frameworks"
cp "$BUILD/Shellstrike.app/Contents/MacOS/Shellstrike" "$APP/Contents/MacOS/Shellstrike"
cp "$ROOT/native/vendor/sdl3/lib/libSDL3.dylib" "$APP/Contents/Frameworks/libSDL3.dylib"
chmod +x "$APP/Contents/Frameworks/libSDL3.dylib"
cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>Shellstrike</string>
  <key>CFBundleDisplayName</key><string>Shellstrike: Frost Arena</string>
  <key>CFBundleExecutable</key><string>Shellstrike</string>
  <key>CFBundleIdentifier</key><string>com.kanzlerphilippe.shellstrike</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>0.2.0</string>
  <key>CFBundleVersion</key><string>2</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

chmod +x "$APP/Contents/MacOS/Shellstrike"
echo "Built $APP"
