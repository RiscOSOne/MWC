#!/bin/sh
# Copyright (c) RISC OS Technologies 2026. All rights reserved.
# SPDX-License-Identifier: CDDL-1.0
set -eu
cd "$(dirname "$0")/.."
dest=${1:-A15Jobs}
mkdir -p "$dest/!Cores"
for pair in A15Jobs:MWCJobs Cores:!Cores/!RunImage Mandel:MandelB TestB:TestB ExamplesB:ExamplesB; do
  "${TOKENIZE:-tokenize}" "basic/${pair%:*}.bas" -out "$dest/${pair#*:},ffb"
done
# The two upstream tests omit empty records but preserve line numbers.
python3 - "$dest/TestB,ffb" "$dest/ExamplesB,ffb" <<'PY'
from pathlib import Path
import sys
for arg in sys.argv[1:]:
    path = Path(arg)
    data = path.read_bytes()
    result = bytearray()
    while len(data) > 2:
        if data[0] != 13 or not 4 <= data[3] <= len(data):
            raise ValueError(path)
        if data[3] > 4:
            result.extend(data[:data[3]])
        data = data[data[3]:]
    if data != b'\r\xff':
        raise ValueError(path)
    path.write_bytes(result + data)
PY
