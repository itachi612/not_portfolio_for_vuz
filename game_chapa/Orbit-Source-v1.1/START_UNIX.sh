#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
if ! pkg-config --exists 'sdl2 >= 2.0.18' 'libsodium >= 1.0.18'; then
 echo "Install SDL2, libsodium and pkg-config first (see README.md)."; exit 1
fi
make -j4
./build/server 127.0.0.1 42042 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
sleep .5
if ! kill -0 "$pid" 2>/dev/null; then echo "Server failed; if another server is running, use ./build/client.";exit 1;fi
./build/client

