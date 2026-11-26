#!/bin/sh
# Optional research only. Firmware and tests have no dependency on these clones.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/.references"
clone() {
  repo=$1
  sha=$2
  destination="$ROOT/.references/${repo##*/}"
  if [ -d "$destination" ]; then
    actual=$(git -C "$destination" rev-parse HEAD)
    if [ "$actual" != "$sha" ]; then
      printf '%s\n' "Existing reference differs: $destination ($actual); left untouched" >&2
      exit 1
    fi
  else
    git clone --no-checkout "https://github.com/$repo.git" "$destination"
    git -C "$destination" checkout --detach "$sha"
  fi
}
clone kikisarem/aldes-pilot-community 17f6ae941552a4dd8db7d1866445fdb7361c05a8
clone guix77/esphome-aldes-tone 26d9831b84075c555bbf35ef14734e37141b211e
