#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin="${ORBIT_BIN_DIR:-$PWD/build}"
"$bin/rules"
"$bin/transport"
work=$(mktemp -d "${TMPDIR:-/tmp}/orbit-test.XXXXXXXX")
port=$((44000 + RANDOM % 10000))
cd "$work"
echo "Isolated test DB and SDL captures: $work"
pid=''
stop(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null || true; wait "$pid" || true;pid='';fi; }
trap stop EXIT
start(){ "$bin/server" 127.0.0.1 "$port" >server.log 2>&1 & pid=$!; sleep .5;kill -0 "$pid"; }
start
"$bin/check" "$port" | tee network.log
name=$(awk '/^RELOGIN/{print $2}' network.log)
if grep -aFq "$name" orbit.db || grep -aFq "orbit-pass" orbit.db;then echo "DB contains plaintext";exit 1;fi
echo "PASS SQLite plaintext check"
stop
start
"$bin/check" "$port" "$name"
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy "$bin/client" 127.0.0.1 "$port" --smoke
for capture in access lobby flight;do test -s "$capture.bmp";done
echo "PASS real SDL client -> login -> lobby -> bot -> flight frame"
