#!/bin/sh
# Compile a configured local YAML. This script never uploads or copies secrets.
set -eu
if [ "$#" -ne 1 ]; then
  echo 'Usage: scripts/compile.sh PATH_TO_DEVICE.yaml' >&2
  exit 2
fi
exec esphome compile "$1"
