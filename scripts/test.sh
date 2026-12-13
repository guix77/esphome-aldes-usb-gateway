#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/build/tests"
python3 -B "$ROOT/tests/test_queue_captures.py"
python3 -B "$ROOT/tests/test_field_evidence.py"
python3 -B "$ROOT/tests/test_capture_privacy.py"
"${CXX:-c++}" -DUSE_ALDES_USB_APPLICATION_TX -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/components/aldes_usb" "$ROOT/components/aldes_usb/protocol.cpp" \
  "$ROOT/tests/test_protocol.cpp" -o "$ROOT/build/tests/protocol"
"$ROOT/build/tests/protocol"
python3 "$ROOT/tests/test_vectors.py" "$ROOT/build/tests/protocol"
"${CXX:-c++}" -DUSE_ALDES_USB_APPLICATION_TX -std=c++17 -Wall -Wextra -Werror -Wno-missing-field-initializers -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/usb_transport.cpp" "$ROOT/tests/test_usb_transport.cpp" \
  -o "$ROOT/build/tests/usb_transport"
"$ROOT/build/tests/usb_transport"
"$ROOT/build/tests/usb_transport" --no-trace
"${CXX:-c++}" -DUSE_ALDES_USB_APPLICATION_TX -std=c++17 -Wall -Wextra -Werror -Wno-missing-field-initializers -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/protocol.cpp" "$ROOT/components/aldes_usb/usb_transport.cpp" "$ROOT/components/aldes_usb/usb_diagnostics.cpp" \
  "$ROOT/components/aldes_usb/aldes_usb.cpp" "$ROOT/tests/test_component.cpp" \
  -o "$ROOT/build/tests/component"
"$ROOT/build/tests/component"
# Fail-closed transport, including an intentionally conflicting TX define.
for DISCOVERY_FLAGS in "" "-DUSE_ALDES_USB_APPLICATION_TX -DUSE_ALDES_USB_DISCOVERY" "-DUSE_ALDES_USB_TFLOW -DUSE_ALDES_USB_TFLOW_TX -DUSE_ALDES_USB_DISCOVERY"; do
  "${CXX:-c++}" $DISCOVERY_FLAGS -std=c++17 -Wall -Wextra -Werror -Wno-missing-field-initializers -g -fsanitize=address,undefined \
    -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
    "$ROOT/components/aldes_usb/usb_transport.cpp" "$ROOT/components/aldes_usb/usb_diagnostics.cpp" \
    "$ROOT/components/aldes_usb/discovery.cpp" "$ROOT/tests/test_discovery.cpp" \
    -o "$ROOT/build/tests/discovery"
  "$ROOT/build/tests/discovery"
done
python3 -B "$ROOT/tests/test_discovery_export.py"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/components/aldes_usb" "$ROOT/components/aldes_usb/tflow_protocol.cpp" \
  "$ROOT/tests/test_tflow_protocol.cpp" -o "$ROOT/build/tests/tflow_protocol"
"$ROOT/build/tests/tflow_protocol"
python3 -B "$ROOT/tests/test_tflow_vectors.py"
for TFLOW_FLAGS in "-DUSE_ALDES_USB_TFLOW" "-DUSE_ALDES_USB_TFLOW -DUSE_ALDES_USB_APPLICATION_TX"; do
  "${CXX:-c++}" $TFLOW_FLAGS -std=c++17 -Wall -Wextra -Werror -Wno-missing-field-initializers -g -fsanitize=address,undefined \
    -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
    "$ROOT/components/aldes_usb/usb_transport.cpp" "$ROOT/components/aldes_usb/usb_diagnostics.cpp" \
    "$ROOT/components/aldes_usb/tflow_protocol.cpp" "$ROOT/components/aldes_usb/tflow.cpp" \
    "$ROOT/tests/test_tflow.cpp" -o "$ROOT/build/tests/tflow"
  "$ROOT/build/tests/tflow"
done

# Native T.Flow commands require their own define; legacy/conflicting T.One TX
# above must still fail closed. Discovery takes precedence even over this define.
"${CXX:-c++}" -DUSE_ALDES_USB_TFLOW -DUSE_ALDES_USB_TFLOW_TX -std=c++17 -Wall -Wextra -Werror -Wno-missing-field-initializers -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/usb_transport.cpp" "$ROOT/components/aldes_usb/usb_diagnostics.cpp" \
  "$ROOT/components/aldes_usb/tflow_protocol.cpp" "$ROOT/components/aldes_usb/tflow.cpp" \
  "$ROOT/tests/test_tflow_commands.cpp" -o "$ROOT/build/tests/tflow_commands"
"$ROOT/build/tests/tflow_commands"

sh "$ROOT/scripts/test-inspirair.sh"
