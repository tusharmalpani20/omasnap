#!/bin/bash
# Run only in a disposable Hyprland session with one static output.
# grim observes the compositor independently of Omasnap's hide request.
set -euo pipefail

if [[ ${1:-} != --disposable-session || -z ${HYPRLAND_INSTANCE_SIGNATURE:-} ]]; then
  echo "Run tests/preview-grab.sh --disposable-session on an isolated Hyprland desktop. It saves full screenshots." >&2
  exit 2
fi

cd "$(dirname "$0")/.."
app=${2:-build/omasnap}
mkdir -p build/smoke-output
out=$(mktemp -d "$PWD/build/smoke-output/preview-grab.XXXXXX")
echo "Screenshots in $out"
unset OMASNAP_TEST_CAPTURE OMASNAP_NOTIFY
export OMASNAP_RECENT_DIR="$out/recent" XDG_CONFIG_HOME="$out/config" QT_QPA_PLATFORM=wayland
magick -size 200x120 xc:magenta "$out/card.png"

capture() {
  OMASNAP_SCREENSHOT_DIR="$out/$1" "$app" --capture-fullscreen --save
  mv "$out/$1/"*.png "$out/$1.png"
}

card_pixels() {
  magick "$1" -alpha off -fill black +opaque magenta -fill white -opaque magenta \
    -format '%[fx:round(mean*w*h)]' info:
}

wait_for_card() {
  local count i
  for ((i=0; i<30; i++)); do
    kill -0 "$pid"
    grim "$out/$1.png"
    count=$(card_pixels "$out/$1.png")
    if (( count > 1000 )); then
      return
    fi
    sleep 0.05
  done
  echo "Missing visible card at $1" >&2
  exit 1
}

# Compare the dimensions and the signature of the decoded RGB pixels.
# Different encoders need not write identical PNG streams or metadata.
compare_frames() {
  local expected actual
  expected=$(magick "$out/$1.png" -alpha off -format '%wx%h:%#' info:)
  actual=$(magick "$out/$2.png" -alpha off -format '%wx%h:%#' info:)
  if [[ -z $expected || $actual != "$expected" ]]; then
    echo "$2.png does not match $1.png" >&2
    exit 1
  fi
  echo "$2.png matches $1.png"
}

capture clean
count=$(card_pixels "$out/clean.png")
if [[ $count != 0 ]]; then
  echo "Choose a desktop without magenta" >&2
  exit 1
fi

(
  "$app" --preview "$out/card.png" &
  pid=$!
  trap 'kill "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
  wait_for_card before
  capture timed
  wait_for_card restored
  compare_frames clean timed
)

(
  "$app" --pin "$out/card.png" &
  pid=$!
  trap 'kill "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
  wait_for_card pinned
  capture kept
  compare_frames pinned kept
)
