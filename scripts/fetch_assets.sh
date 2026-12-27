#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT/third_party" "$ROOT/assets/sprites" "$ROOT/assets/fonts"

# 1. Fetch raylib 5.5 source if not present
if [ ! -d "$ROOT/third_party/raylib-5.5" ]; then
  echo "Downloading raylib 5.5..."
  curl -fsSL "https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz" -o "$ROOT/third_party/raylib-5.5.tar.gz"
  tar -xzf "$ROOT/third_party/raylib-5.5.tar.gz" -C "$ROOT/third_party"
  rm -f "$ROOT/third_party/raylib-5.5.tar.gz"
fi

# 2. Fetch official Pokemon FireRed/LeafGreen + Gen-III Emerald baby sprites (64x64 transparent PNGs)
IDS=(
  4 6 7 9 1 3 25 133
  18 15 74 68 34 143 123 112
  65 94 131 130 82 59 149 142
  144 145 146 150 151 95 132 101
  16 19 10 13 21 23 27 32
  39 41 43 52 54 58 63 129
)
BABY_IDS=(
  172 173 174 175 236 238 239 240
)

BASE_URL="https://raw.githubusercontent.com/PokeAPI/sprites/master/sprites/pokemon/versions/generation-iii/firered-leafgreen"
for id in "${IDS[@]}"; do
  out="$ROOT/assets/sprites/${id}.png"
  if [ ! -s "$out" ]; then
    echo "Fetching FireRed sprite #${id}..."
    curl -fsSL --retry 5 --retry-delay 1 --retry-all-errors "${BASE_URL}/${id}.png" -o "$out"
  fi
done

EM_URL="https://raw.githubusercontent.com/PokeAPI/sprites/master/sprites/pokemon/versions/generation-iii/emerald"
for id in "${BABY_IDS[@]}"; do
  out="$ROOT/assets/sprites/${id}.png"
  if [ ! -s "$out" ]; then
    echo "Fetching Gen-III Emerald baby sprite #${id}..."
    curl -fsSL --retry 5 --retry-delay 1 --retry-all-errors "${EM_URL}/${id}.png" -o "$out"
  fi
done

# 3. Fetch crisp open-source fonts for Battle Draw style UI + chunky title
if [ ! -s "$ROOT/assets/fonts/Nunito-Bold.ttf" ]; then
  curl -fsSL "https://github.com/google/fonts/raw/main/ofl/nunito/Nunito%5Bwght%5D.ttf" -o "$ROOT/assets/fonts/Nunito.ttf" || true
fi
if [ ! -s "$ROOT/assets/fonts/Fredoka-Bold.ttf" ]; then
  curl -fsSL "https://github.com/google/fonts/raw/main/ofl/fredoka/Fredoka%5Bwdth%2Cwght%5D.ttf" -o "$ROOT/assets/fonts/Fredoka.ttf" || true
fi
if [ ! -s "$ROOT/assets/fonts/PlusJakartaSans-SemiBold.ttf" ]; then
  curl -fsSL "https://github.com/google/fonts/raw/main/ofl/plusjakartasans/static/PlusJakartaSans-SemiBold.ttf" -o "$ROOT/assets/fonts/PlusJakartaSans-SemiBold.ttf" || true
  curl -fsSL "https://github.com/google/fonts/raw/main/ofl/plusjakartasans/static/PlusJakartaSans-Bold.ttf" -o "$ROOT/assets/fonts/PlusJakartaSans-Bold.ttf" || true
  curl -fsSL "https://github.com/google/fonts/raw/main/ofl/plusjakartasans/static/PlusJakartaSans-ExtraBold.ttf" -o "$ROOT/assets/fonts/PlusJakartaSans-ExtraBold.ttf" || true
fi
if [ ! -s "$ROOT/assets/fonts/Bungee-Regular.ttf" ]; then
  curl -fsSL "https://github.com/google/fonts/raw/main/ofl/bungee/Bungee-Regular.ttf" -o "$ROOT/assets/fonts/Bungee-Regular.ttf" || true
fi

echo "Done fetching assets!"
ls -lh "$ROOT/assets/sprites" | wc -l
ls -lh "$ROOT/assets/fonts"
