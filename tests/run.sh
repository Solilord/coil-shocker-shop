#!/usr/bin/env bash
# Offline tests against a simulated host (Linux or WSL, g++). They do not start the game.
set -e
cd "$(dirname "$0")"
out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
for t in root owned ammo; do
  g++ -std=c++20 -g -fsanitize=undefined -I../sdk -I../src -o "$out/$t" "test_$t.cpp"
  echo "== $t"; "$out/$t" | tail -n 1
done
