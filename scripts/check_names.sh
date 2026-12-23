#!/usr/bin/env bash
# Fails when a word that must not be in this project is in a file or its name.
#
#   check_names.sh [folder...]     default: this repository
#
# The words are written in parts, so this script does not find itself.
set -uo pipefail
cd "$(dirname "$0")/.."

words="sel""tron|sel""control|heat""next|samo""benko|\bST""PS\b"
status=0

if [ $# -eq 0 ]; then
    list=$(find . \( -path ./.git -o -path ./build -o -path ./release -o -path ./dist \) -prune -o -type f -print)
else
    list=$(find "$@" -type f -print)
fi

names=$(printf '%s\n' "$list" | sed 's|.*/||' | grep -iE "$words" || true)
found=$(printf '%s\n' "$list" | tr '\n' '\0' | xargs -0 grep -laiE "$words" || true)

[ -z "$names" ] || { echo "In file names:"; echo "$names"; status=1; }
[ -z "$found" ] || { echo "In files:"; echo "$found"; status=1; }
[ $status -ne 0 ] || echo "Names: clean"
exit $status
