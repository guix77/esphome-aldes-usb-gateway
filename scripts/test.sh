#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/build/tests"
python3 -B "$ROOT/tests/test_queue_captures.py"
python3 -B "$ROOT/tests/test_field_evidence.py"
python3 -B "$ROOT/tests/test_capture_privacy.py"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/components/aldes_usb" "$ROOT/components/aldes_usb/protocol.cpp" \
  "$ROOT/tests/test_protocol.cpp" -o "$ROOT/build/tests/protocol"
"$ROOT/build/tests/protocol"
python3 -B "$ROOT/tests/test_vectors.py" "$ROOT/build/tests/protocol"
"${CXX:-c++}" -DUSE_ALDES_USB_APPLICATION_TX -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/protocol.cpp" "$ROOT/components/aldes_usb/aldes_usb.cpp" \
  "$ROOT/tests/test_component.cpp" -o "$ROOT/build/tests/component"
"$ROOT/build/tests/component"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
  "$ROOT/components/aldes_usb/discovery.cpp" "$ROOT/tests/test_discovery.cpp" -o "$ROOT/build/tests/discovery"
"$ROOT/build/tests/discovery"
python3 -B "$ROOT/tests/test_discovery_export.py"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -I "$ROOT/components/aldes_usb" "$ROOT/components/aldes_usb/tflow_protocol.cpp" \
  "$ROOT/tests/test_tflow_protocol.cpp" -o "$ROOT/build/tests/tflow_protocol"
"$ROOT/build/tests/tflow_protocol"
python3 -B "$ROOT/tests/test_tflow_vectors.py"
for TFLOW_TEST in test_tflow test_tflow_commands; do
  "${CXX:-c++}" -DUSE_ALDES_USB_TFLOW -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
    -I "$ROOT/tests/stubs" -I "$ROOT/components/aldes_usb" \
    "$ROOT/components/aldes_usb/tflow_protocol.cpp" "$ROOT/components/aldes_usb/tflow.cpp" \
    "$ROOT/tests/$TFLOW_TEST.cpp" -o "$ROOT/build/tests/$TFLOW_TEST"
  "$ROOT/build/tests/$TFLOW_TEST"
done
sh "$ROOT/scripts/test-inspirair.sh"
