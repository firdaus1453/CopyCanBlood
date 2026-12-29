#!/bin/bash
# Packs a built binary as a .tar.gz that unpacks into a prefix such as ~/.local or /usr/local.
#
#   packaging/linux.sh BINARY OUT.tar.gz
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
install -Dm755 "$1" "$stage/bin/copycan"
install -Dm644 packaging/copycan.desktop "$stage/share/applications/copycan.desktop"
install -Dm644 assets/CopyCan.png "$stage/share/icons/hicolor/1024x1024/apps/copycan.png"
tar -czf "$2" -C "$stage" bin share
