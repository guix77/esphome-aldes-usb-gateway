#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/build/tests"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/components/aldes_usb" "$ROOT/components/aldes_usb/inspirair_protocol.cpp" \
  "$ROOT/tests/test_inspirair_protocol.cpp" -o "$ROOT/build/tests/inspirair_protocol"
"$ROOT/build/tests/inspirair_protocol"
for EXTRA_FLAGS in "-DUSE_ALDES_USB_INSPIRAIR_TX" "" \
  "-DUSE_ALDES_USB_INSPIRAIR_TX -DUSE_ALDES_USB_APPLICATION_TX" \
  "-DUSE_ALDES_USB_INSPIRAIR_TX -DUSE_ALDES_USB_DISCOVERY" \
  "-DUSE_ALDES_USB_INSPIRAIR_TX -DUSE_ALDES_USB_TFLOW -DUSE_ALDES_USB_TFLOW_TX"; do
  "${CXX:-c++}" -DUSE_ALDES_USB_INSPIRAIR $EXTRA_FLAGS -std=c++17 -Wall -Wextra -Werror \
    -Wno-missing-field-initializers -g -fsanitize=address,undefined \
    -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
    "$ROOT/components/aldes_usb/usb_transport.cpp" "$ROOT/components/aldes_usb/usb_diagnostics.cpp" \
    "$ROOT/components/aldes_usb/inspirair_protocol.cpp" "$ROOT/components/aldes_usb/inspirair.cpp" \
    "$ROOT/tests/test_inspirair.cpp" -o "$ROOT/build/tests/inspirair"
  for SCENARIO in normal deferred_health delivery_timeout armed_timeout response_timeout generation gap validation rx_error disconnect; do
    "$ROOT/build/tests/inspirair" "$SCENARIO"
  done
done

"${CXX:-c++}" -DUSE_ALDES_USB_INSPIRAIR -DUSE_ALDES_USB_INSPIRAIR_TX -std=c++17 -Wall -Wextra -Werror \
  -Wno-missing-field-initializers -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/inspirair_protocol.cpp" "$ROOT/tests/test_inspirair_tx.cpp" \
  -o "$ROOT/build/tests/inspirair_tx"
"$ROOT/build/tests/inspirair_tx"
echo "PASS InspirAIR protocol, adapter, immediate/deferred TX guards and profile conflicts"
