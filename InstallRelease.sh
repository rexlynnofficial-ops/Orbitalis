#!/bin/bash
set -euo pipefail
[[ ${2:-Release} == Release ]] || exit 0
src="$1"
dir=/Library/Audio/Plug-Ins/VST3
dst="$dir/Orbitalis.vst3"
codesign --verify --deep --strict "$src"
if diff -qr "$src" "$dst" >/dev/null 2>&1; then exit 0; fi
backup=$(mktemp -d "$(dirname "$0")/Backup-$(date +%Y%m%d-%H%M%S)-XXXXXX")
if [[ -d "$dst" ]]; then
    ditto "$dst" "$backup/Orbitalis.vst3"
    diff -qr "$dst" "$backup/Orbitalis.vst3"
    echo "Backup: $backup"
fi
stage=$(mktemp -d "$dir/.orbitalis-XXXXXX")
trap 'if [[ ! -e "$dst" && -d "$stage/old" ]]; then mv "$stage/old" "$dst"; fi; rmdir "$stage" 2>/dev/null || true' EXIT
ditto "$src" "$stage/new.vst3"
diff -qr "$src" "$stage/new.vst3"
codesign --verify --deep --strict "$stage/new.vst3"
if [[ -d "$dst" ]]; then mv "$dst" "$stage/old"; fi
mv "$stage/new.vst3" "$dst"
codesign --verify --deep --strict "$dst"
if [[ -d "$stage/old" ]]; then rm -rf "$stage/old"; fi
echo "Installed $dst"
