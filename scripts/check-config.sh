#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CONTAINER=${ESPHOME_CONTAINER:-esphome}
STAGE=/config/esphome-aldes-usb-gateway-build
docker exec "$CONTAINER" mkdir -p "$STAGE/examples" "$STAGE/components" "$STAGE/tests"
docker cp "$ROOT/components/aldes_usb" "$CONTAINER:$STAGE/components/"
docker cp "$ROOT/examples/developer.yaml" "$CONTAINER:$STAGE/examples/developer.yaml"
docker cp "$ROOT/examples/full.yaml" "$CONTAINER:$STAGE/examples/full.yaml"
docker cp "$ROOT/tests/test_config.py" "$CONTAINER:$STAGE/tests/test_config.py"
docker exec "$CONTAINER" python -B "$STAGE/tests/test_config.py"
