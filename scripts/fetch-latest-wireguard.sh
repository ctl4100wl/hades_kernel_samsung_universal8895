#!/bin/bash
set -euo pipefail

exec 9>.wireguard-fetch-lock
flock 9

revision=743eef2350294de37411d2492d03edf0d913af31
destination=net/wireguard
if [[ -f "$destination/Kconfig" && -f "$destination/.revision" &&
      "$(< "$destination/.revision")" == "$revision" ]]; then
	exit 0
fi

tmp=$(mktemp -d net/.wireguard.XXXXXX)
finish() { rm -rf -- "$tmp"; }
trap finish EXIT

git init --quiet "$tmp/source"
git -C "$tmp/source" fetch --quiet --depth=1 https://github.com/WireGuard/wireguard-linux-compat.git "$revision"
test "$(git -C "$tmp/source" rev-parse FETCH_HEAD)" = "$revision"
mkdir "$tmp/src"
git -C "$tmp/source" archive FETCH_HEAD:src | tar -x -C "$tmp/src"
sed -i 's/tristate/bool/;s/default m/default y/;' "$tmp/src/Kconfig"
printf '%s\n' "$revision" > "$tmp/src/.revision"
mkdir -p "$destination"
cp -a "$tmp/src/." "$destination/"
