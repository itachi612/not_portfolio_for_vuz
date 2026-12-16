#!/bin/bash
set -e
cd "$(dirname "$0")"
if [[ -x ./server && -x ./client && -x ./rules && -x ./check && -x ./transport ]]; then
    export ORBIT_BIN_DIR="$PWD"
    exec bash tests/run.sh
fi
exec make -j2 test
