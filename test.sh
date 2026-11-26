#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
./build.sh
compiler=cc
if [[ -x .tools/host-cc ]]; then
    compiler=.tools/host-cc
fi
"${CC:-$compiler}" -std=c11 -Wall -Wextra -Werror -Isrc src/dds.c tests/dds_test.c -o build/dds-test
./build/dds-test
python3 - <<'PY'
import struct
from pathlib import Path

image = Path("build/smoke.bin").read_bytes()
stack, reset = struct.unpack_from("<II", image)
assert stack == 0x2000c000
assert 304 <= len(image) <= 256 * 1024
assert reset & 1 and 0x08000130 <= reset < 0x08000000 + len(image)
print(f"STM32 image, initial stack and Thumb reset vector passed ({len(image)} bytes).")
PY
