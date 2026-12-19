#!/usr/bin/env bash
# Library Manager reads library.properties at the root of each tagged tree.
set -euo pipefail
library="$(realpath "$1")"
version="$(sed -n 's/^version=//p' "$library/library.properties")"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
test -f "$library/src/LovyanGFX.hpp"
test ! -e "$library/.git"
git -C "$library" init -q
git -C "$library" add --force --all
git -C "$library" -c user.name=github-actions\[bot\] \
  -c user.email=41898282+github-actions[bot]@users.noreply.github.com \
  commit -qm "TICKEY Arduino $version"
git fetch --no-tags "$library" HEAD
git push "$2" "FETCH_HEAD:refs/tags/arduino-v$version"
