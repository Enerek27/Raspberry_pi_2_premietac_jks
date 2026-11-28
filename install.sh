#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INSTALL_DIR="/opt/premietac_pi"
BIN_LINK="/usr/local/bin/premietac_pi"
OPENGL_VERSION="${OPENGL_VERSION:-2.1}"
RAYLIB_TMP_DIR="/tmp/raylib-build-src"

echo "=== [1/4] Inštalácia systémových závislostí ==="
sudo apt-get update
sudo apt-get install -y \
  build-essential \
  cmake \
  git \
  pkg-config \
  libasound2-dev \
  libx11-dev \
  libxrandr-dev \
  libxi-dev \
  libgl1-mesa-dev \
  libglu1-mesa-dev \
  libxcursor-dev \
  libxinerama-dev \
  libwayland-dev \
  libxkbcommon-dev

echo "=== [2/4] Kontrola / inštalácia knižnice raylib ==="
if [ ! -f /usr/local/lib/cmake/raylib/raylib-config.cmake ] && [ ! -f /usr/lib/cmake/raylib/raylib-config.cmake ]; then
  echo "raylib CMake konfigurácia nenájdená, kompilujem raylib (OPENGL_VERSION=${OPENGL_VERSION})..."
  rm -rf "$RAYLIB_TMP_DIR"
  git clone --depth 1 https://github.com/raysan5/raylib.git "$RAYLIB_TMP_DIR"
  cmake -S "$RAYLIB_TMP_DIR" -B "$RAYLIB_TMP_DIR/build" \
    -DPLATFORM=Desktop \
    -DOPENGL_VERSION="${OPENGL_VERSION}" \
    -DBUILD_EXAMPLES=OFF \
    -DBUILD_SHARED_LIBS=OFF
  cmake --build "$RAYLIB_TMP_DIR/build" -j"$(nproc)"
  sudo cmake --install "$RAYLIB_TMP_DIR/build"
  sudo ldconfig
  rm -rf "$RAYLIB_TMP_DIR"
else
  echo "raylib je už nainštalovaný, preskakujem kompiláciu raylibu."
fi

echo "=== [3/4] Build aplikácie premietac_pi (Release) ==="
cmake -S "$SCRIPT_DIR" -B "$SCRIPT_DIR/build-release" -DCMAKE_BUILD_TYPE=Release
cmake --build "$SCRIPT_DIR/build-release" -j"$(nproc)"

echo "=== [4/4] Inštalácia aplikácie do ${INSTALL_DIR} ==="
sudo mkdir -p "$INSTALL_DIR"
sudo cp "$SCRIPT_DIR/build-release/premietac_pi" "$INSTALL_DIR/premietac_pi"

if [ -f "$SCRIPT_DIR/NotoSans-Bold.ttf" ]; then
  sudo cp "$SCRIPT_DIR/NotoSans-Bold.ttf" "$INSTALL_DIR/NotoSans-Bold.ttf"
elif [ -f "$SCRIPT_DIR/build/NotoSans-Bold.ttf" ]; then
  sudo cp "$SCRIPT_DIR/build/NotoSans-Bold.ttf" "$INSTALL_DIR/NotoSans-Bold.ttf"
else
  echo "UPOZORNENIE: NotoSans-Bold.ttf sa nenašiel, skopíruj ho ručne do ${INSTALL_DIR}/"
fi

if [ -f "$SCRIPT_DIR/pozadie.png" ]; then
  sudo cp "$SCRIPT_DIR/pozadie.png" "$INSTALL_DIR/pozadie.png"
else
  echo "UPOZORNENIE: pozadie.png sa nenašlo, skopíruj ho ručne do ${INSTALL_DIR}/"
fi

if [ -f "$SCRIPT_DIR/ikona.png" ]; then
  sudo cp "$SCRIPT_DIR/ikona.png" "$INSTALL_DIR/ikona.png"
  sudo cp "$SCRIPT_DIR/ikona.png" /usr/share/pixmaps/premietac_pi.png
fi

sudo chmod +x "$INSTALL_DIR/premietac_pi"
sudo ln -sf "$INSTALL_DIR/premietac_pi" "$BIN_LINK"

echo "=== [5/5] Vytvorenie odkazu a ikony na ploche ==="
DESKTOP_CONTENT="[Desktop Entry]
Version=1.0
Type=Application
Name=Premietac
Comment=Premietanie textov piesni
Exec=${INSTALL_DIR}/premietac_pi
Icon=${INSTALL_DIR}/ikona.png
Terminal=false
Categories=AudioVideo;Utility;
"

echo "$DESKTOP_CONTENT" | sudo tee /usr/share/applications/premietac_pi.desktop >/dev/null

DESKTOP_DIR=""
if command -v xdg-user-dir >/dev/null 2>&1; then
  DESKTOP_DIR="$(xdg-user-dir DESKTOP || true)"
fi
if [ -z "$DESKTOP_DIR" ] || [ ! -d "$DESKTOP_DIR" ]; then
  if [ -d "$HOME/Desktop" ]; then
    DESKTOP_DIR="$HOME/Desktop"
  elif [ -d "$HOME/Plocha" ]; then
    DESKTOP_DIR="$HOME/Plocha"
  fi
fi

if [ -n "$DESKTOP_DIR" ] && [ -d "$DESKTOP_DIR" ]; then
  DESKTOP_FILE="${DESKTOP_DIR}/premietac_pi.desktop"
  printf '%s' "$DESKTOP_CONTENT" > "$DESKTOP_FILE"
  chmod +x "$DESKTOP_FILE"
  if command -v gio >/dev/null 2>&1; then
    gio set "$DESKTOP_FILE" metadata::trusted true 2>/dev/null || true
  fi
  echo "Odkaz vytvorený na ploche: ${DESKTOP_FILE}"
else
  echo "UPOZORNENIE: Priečinok plochy sa nenašiel, odkaz je len v menu aplikácií."
fi

echo ""
echo "Hotovo! Aplikácia je nainštalovaná."
echo "Spustíš ju z plochy, z menu aplikácií, alebo z terminálu príkazom:  premietac_pi"
echo "(Ak ju spúšťaš cez SSH, použi:      DISPLAY=:0 premietac_pi)"
