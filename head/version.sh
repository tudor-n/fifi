#!/bin/sh
# Her version for the menu, from the git tags (fi2.5.7), into version.txt: ESP-IDF builds that into the firmware.
# A "+" behind it: this build has changes that are newer than that version. Tag first, then build, and the "+" is gone.
cd "$(dirname "$0")" || exit 1
v=$(git tag --list 'fi[0-9]*' --merged HEAD --sort=-version:refname 2>/dev/null | head -n 1)
if [ -z "$v" ]; then v="no version"
elif [ "$(git rev-parse "$v^{commit}")" != "$(git rev-parse HEAD)" ] || [ -n "$(git status --porcelain --untracked-files=no)" ]; then v="$v+"; fi
[ "$(cat version.txt 2>/dev/null)" = "$v" ] || echo "$v" > version.txt      # untouched when the same: no needless rebuild
