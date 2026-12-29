#!/bin/sh
# Host-only review tests. Builds from ./snapshot copies; writes only to ./build
# and ./results. Never touches the main source, a PS5, or a real USB device.
set -eu
cd "$(dirname "$0")"
mkdir -p build results
CC=${CC:-cc}
CFLAGS="-std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"

echo "== existing suite (snapshot copies) =="
# test_hidcompat from the main tree, re-pointed at the snapshot header/source
sed 's#\.\./src/kbm_hidcompat\.h#snapshot/kbm_hidcompat.h#' \
    ../../../tests/test_hidcompat.c > build/test_hidcompat_snapshot.c
$CC $CFLAGS -I. -o build/test_hidcompat build/test_hidcompat_snapshot.c snapshot/kbm_hidcompat.c
./build/test_hidcompat | tee results/existing-hidcompat.txt

echo "== independent regressions (desired behaviour; BUG lines = reproduced) =="
$CC $CFLAGS -DKBM_HOST_TEST -Isnapshot -o build/test_regressions \
    test_regressions.c snapshot/kbm_hidcompat.c snapshot/kbm_engine.c \
    snapshot/kbm_keys.c snapshot/kbm_luna.c snapshot/kbm_usbfs.c
set +e
./build/test_regressions > results/regressions.txt
rc=$?
set -e
cat results/regressions.txt
echo "regressions exit=$rc (nonzero while reproduced bugs remain)"

echo "== fuzz =="
$CC $CFLAGS -o build/fuzz_hid fuzz_hid.c snapshot/kbm_hidcompat.c
./build/fuzz_hid "${FUZZ_ITERS:-200000}" | tee results/fuzz.txt

echo "== static checks on snapshot =="
$CC -std=c11 -O2 -Wall -Wextra -Werror -fanalyzer -c snapshot/kbm_hidcompat.c -o build/hidcompat-analyzer.o
$CC -std=c11 -O2 -Wall -Wextra -Werror -DKBM_HOST_TEST -Isnapshot -fanalyzer \
    -c snapshot/kbm_usbfs.c -o build/usbfs-analyzer.o
echo "gcc -fanalyzer: clean"
