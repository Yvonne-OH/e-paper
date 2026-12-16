#!/bin/sh
# Fetch only the pinned SDK directory into the working tree.
set -eu
cd "$(dirname "$0")/.."
sdk=SDK/17.1.0_ddde560
if [ -e "$sdk" ]; then
  test -f "$sdk/gcc_nrf52.ld" || { echo "Incomplete $sdk, check it before retrying" >&2; exit 1; }
  echo "Using existing $sdk"
  exit 0
fi
rev=06e5711cab290df9d880582433e6cd35b6e5f48f
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
git init -q "$tmp"
git -C "$tmp" fetch --quiet --depth 1 https://github.com/tsl0922/EPD-nRF5.git "$rev"
test "$(git -C "$tmp" rev-parse "FETCH_HEAD:$sdk")" = 5fefaaf73a06119a94f3b292db53401f9cd333f0
git -C "$tmp" archive -o "$tmp/sdk.tar" FETCH_HEAD "$sdk"
tar -xf "$tmp/sdk.tar"
