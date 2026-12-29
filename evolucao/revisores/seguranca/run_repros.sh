#!/bin/sh
# Isolated reviewer repros: builds ONLY into this directory, runs the host
# server on loopback, never touches the PS5 or the delivered v1-v3.
set -eu
cd "$(dirname "$0")"
APP=../../..
CORE="$APP/src/kbm_engine.c $APP/src/kbm_keys.c $APP/src/kbm_config.c $APP/src/kbm_custom.c $APP/src/kbm_pad.c $APP/src/kbm_wheel.c $APP/src/kbm_gta6.c $APP/src/kbm_migrate.c $APP/src/kbm_hidfix.c $APP/src/kbm_dsoff.c $APP/src/kbm_netin.c $APP/src/kbm_test.c $APP/src/kbm_hidcompat.c $APP/src/kbm_builtin_gen.c $APP/src/kbm_luna.c"

echo "== C repros (kbm_test) =="
cc -std=c11 -O1 -g -Wall -Wextra -D_DEFAULT_SOURCE \
   -fsanitize=address,undefined -fno-sanitize-recover=all \
   -o test_repro_seguranca test_repro_seguranca.c "$APP/src/kbm_test.c" "$APP/src/kbm_luna.c"
./test_repro_seguranca

echo "== host server (real kbm_http+kbm_api, UBSan) =="
cc -std=c11 -O1 -g -Wall -Wextra -D_DEFAULT_SOURCE -pthread \
   -fsanitize=address,undefined \
   -o host_server_ubsan "$APP/tests/host_server.c" "$APP/src/kbm_http.c" \
   "$APP/src/kbm_api.c" "$APP/src/kbm_profiles_io.c" $CORE

mkdir -p profiles-tmp
KBM_PROFILES_DIR="$PWD/profiles-tmp" KBM_NETIN_PORT=19099 \
  ./host_server_ubsan 18099 - PPSA38500 >host_server.log 2>&1 &
SRV=$!
trap 'kill $SRV 2>/dev/null || true' EXIT
sleep 1
python3 repro_http.py

echo "== UBSan probe: GET /api/layer?l=-1 (shift UB in kbm_api.c) =="
python3 - <<'PY'
import urllib.request, urllib.error
try:
    with urllib.request.urlopen("http://127.0.0.1:18099/api/layer?l=-1", timeout=5) as r:
        print("layer l=-1 ->", r.status, r.read()[:80])
except Exception as e:
    print("layer l=-1 ->", type(e).__name__, e)
PY
sleep 0.3
grep -i "runtime error" host_server.log && echo "UBSAN: shift UB REPRODUCED" || echo "UBSAN: no runtime error captured (check host_server.log)"
kill $SRV 2>/dev/null || true
trap - EXIT
echo "DONE"
