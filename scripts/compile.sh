#!/bin/sh
# Build in the existing container without changing its image or configuration.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CONTAINER=${ESPHOME_CONTAINER:-esphome}
STAGE=/config/esphome-aldes-usb-gateway-build
SECRETS=
if [ "${1:-}" = "--secrets" ]; then
  if [ "$#" -lt 2 ]; then printf '%s\n' 'Usage: compile.sh [--secrets PATH]' >&2; exit 2; fi
  SECRETS=$2
  shift 2
fi
if [ "$#" -ne 0 ]; then
  printf '%s\n' 'Usage: compile.sh [--secrets PATH]' >&2
  exit 2
fi
docker exec "$CONTAINER" mkdir -p "$STAGE/examples" "$STAGE/components"
docker cp "$ROOT/components/aldes_usb" "$CONTAINER:$STAGE/components/"
docker cp "$ROOT/examples/full.yaml" "$CONTAINER:$STAGE/examples/full.yaml"
if [ -n "$SECRETS" ]; then
  docker cp "$SECRETS" "$CONTAINER:$STAGE/examples/secrets.yaml"
else
  # Deliberately fictional credentials: this binary proves compilation only.
  docker exec -i "$CONTAINER" sh -c 'cat > /config/esphome-aldes-usb-gateway-build/examples/secrets.yaml' <<'EOF'
wifi_ssid: "ALDES_BUILD_ONLY"
wifi_password: "not-a-real-wifi-password"
api_encryption_key: "AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA="
ota_password: "not-a-real-ota-password"
EOF
fi
docker exec "$CONTAINER" esphome compile "$STAGE/examples/full.yaml"
ARTIFACTS="$ROOT/build/artifacts"
mkdir -p "$ARTIFACTS"
for artifact in firmware.factory.bin firmware.ota.bin firmware.elf; do
  docker cp "$CONTAINER:$STAGE/examples/.esphome/build/aldes-gateway/build/$artifact" "$ARTIFACTS/$artifact"
done
docker cp "$CONTAINER:$STAGE/examples/.esphome/build/aldes-gateway/dependencies.lock" "$ARTIFACTS/dependencies.lock"
docker cp "$CONTAINER:$STAGE/examples/.esphome/build/aldes-gateway/sdkconfig.aldes-gateway" "$ARTIFACTS/sdkconfig"
if [ -n "$SECRETS" ]; then
  python3 -B "$ROOT/scripts/build-report.py" --configured
else
  python3 -B "$ROOT/scripts/build-report.py"
fi
