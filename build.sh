#!/bin/sh
# Bhasagotchi Template build helper.
#   ./build.sh              compile the firmware for XIAO ESP32-S3
#   ./build.sh upload       compile and flash
#   ./build.sh assets       regenerate sprite & label headers from sprites_src/
set -e
cd "$(dirname "$0")"

PROFILE=xiao
say() { printf '\n==> %s\n' "$1"; }

find_port() {
    arduino-cli board list | awk '/Serial Port \(USB\)/ { print $1; exit }'
}

build_firmware() {
    say "firmware (profile: $PROFILE)"
    arduino-cli compile --profile "$PROFILE" .
}

upload_firmware() {
    port="${PORT:-$(find_port)}"
    [ -n "$port" ] || { echo "no board found; set PORT=/dev/cu.usbmodemXXXX" >&2; exit 1; }
    say "upload to $port"
    arduino-cli compile --profile "$PROFILE" --upload -p "$port" .
}

build_assets() {
    say "placeholder / custom sprites from sprites_src/"
    for set in main happy idle_happy food clean play need_hunger need_energy need_clean need_many; do
        python3 tools/gen_sprites.py "churpi_$set" "sprites_src/$set"/*.png
    done

    say "labels"
    python3 tools/gen_label.py credit   "template"        120 400 0      16
    python3 tools/gen_label.py greeting "Hello, friend!"  210 600 0      22
    python3 tools/gen_label.py kcha     "Ready to learn?" 210 600 italic 20
}

case "${1:-firmware}" in
    firmware) build_firmware ;;
    upload)   upload_firmware ;;
    assets)   build_assets ;;
    *)        echo "usage: $0 [firmware|upload|assets]" >&2; exit 1 ;;
esac

say "done"
