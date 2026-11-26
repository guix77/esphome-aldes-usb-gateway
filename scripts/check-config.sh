#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CONTAINER=${ESPHOME_CONTAINER:-esphome}
STAGE=/config/aldes-gateway-build
docker exec "$CONTAINER" mkdir -p "$STAGE/examples" "$STAGE/components" "$STAGE/tests"
docker cp "$ROOT/components/aldes_usb" "$CONTAINER:$STAGE/components/"
docker cp "$ROOT/examples/three-zones.yaml" "$CONTAINER:$STAGE/examples/three-zones.yaml"
docker cp "$ROOT/tests/test_config.py" "$CONTAINER:$STAGE/tests/test_config.py"
docker exec "$CONTAINER" python -B "$STAGE/tests/test_config.py"
