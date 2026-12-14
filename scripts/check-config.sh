#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
python3 -B "$ROOT/tests/test_config.py"
python3 -B "$ROOT/tests/package_configs.py"
python3 -B "$ROOT/tests/test_tflow_config.py"
python3 -B "$ROOT/tests/test_inspirair_config.py"
python3 -B "$ROOT/tests/test_uart_config.py"
