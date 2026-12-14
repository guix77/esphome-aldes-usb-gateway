#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/build/tests"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/components/aldes_usb" "$ROOT/components/aldes_usb/inspirair_protocol.cpp" \
  "$ROOT/tests/test_inspirair_protocol.cpp" -o "$ROOT/build/tests/inspirair_protocol"
"$ROOT/build/tests/inspirair_protocol"
"${CXX:-c++}" -DUSE_ALDES_USB_INSPIRAIR -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/inspirair_protocol.cpp" "$ROOT/components/aldes_usb/inspirair.cpp" \
  "$ROOT/tests/test_inspirair.cpp" -o "$ROOT/build/tests/inspirair"
"$ROOT/build/tests/inspirair"
echo "PASS InspirAIR protocol, read-only UART polling and halt without retry"
