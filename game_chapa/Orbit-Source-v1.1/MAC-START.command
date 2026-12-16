#!/bin/bash
set -e
cd "$(dirname "$0")"
if [[ "$(uname -s)" != Darwin ]]; then
    echo "This entry point is for macOS. For Linux, use ./START_UNIX.sh." >&2
    exit 1
fi
if [[ -x ./server && -x ./client && -d ./Frameworks && -f ./assets/font.ttf ]]; then
    ./server 127.0.0.1 42042 &
    pid=$!
    trap 'kill "$pid" 2>/dev/null || true' EXIT
    sleep .5
    if ! kill -0 "$pid" 2>/dev/null; then
        echo "Server failed to start. Try ./client if another local server is already running." >&2
        exit 1
    fi
    ./client
else
    exec ./START_UNIX.sh
fi
