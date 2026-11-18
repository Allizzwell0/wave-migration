#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=undefined -I"$HERE/src" \
  "$HERE/tests/test_soft_i2c.c" "$HERE/src/soft_i2c.c" -o "$TMP_DIR/test_soft_i2c"
"$TMP_DIR/test_soft_i2c"
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=undefined -I"$HERE/src" \
  "$HERE/tests/test_wave_acq.c" "$HERE/src/wave_acq.c" "$HERE/src/ms5837_30ba_math.c" \
  -lm -o "$TMP_DIR/test_wave_acq"
"$TMP_DIR/test_wave_acq"
cc -std=c11 -Wall -Wextra -Werror -I"$HERE/tests/stubs" -I"$HERE/src" \
  -c "$HERE/src/f407_hal_adapter.c" -o "$TMP_DIR/adapter.o"
printf '%s\n' 'F407 adapter syntax compiled with host-only HAL stubs; this step uses no target hardware.'
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=undefined -I"$HERE/tests/stubs" -I"$HERE/src" \
  "$HERE/tests/test_board.c" "$HERE/src/f407_wave_board.c" "$HERE/src/f407_hal_adapter.c" "$HERE/src/soft_i2c.c" "$HERE/src/wave_acq.c" "$HERE/src/ms5837_30ba_math.c" -lm -o "$TMP_DIR/board"
"$TMP_DIR/board"
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=undefined -I"$HERE/src" \
  "$HERE/tests/wire_vectors.c" "$HERE/src/wave_wire.c" "$HERE/src/wave_acq.c" "$HERE/src/ms5837_30ba_math.c" -lm -o "$TMP_DIR/wire"
PYTHONDONTWRITEBYTECODE=1 python3 "$HERE/tests/test_wire.py" "$TMP_DIR/wire"
for mode in 1 2; do
 cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=undefined -DWAVE_LINK=$mode -I"$HERE/tests/link_stubs" -I"$HERE/src" -I"$HERE/target" \
  "$HERE/tests/test_link.c" "$HERE/target/bench_link.c" "$HERE/src/wave_wire.c" "$HERE/src/wave_acq.c" "$HERE/src/ms5837_30ba_math.c" -lm -o "$TMP_DIR/test_link"
 "$TMP_DIR/test_link"
done
