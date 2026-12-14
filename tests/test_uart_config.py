"""Code generation for CDC and ordinary UART; no hardware claim or upload."""
import copy
import subprocess
from package_configs import ROOT, prepare, write, config, validate
prepare()
for profile in ("tone-air", "tflow", "inspirair", "discovery"):
    if profile == "inspirair":
        data=config("tone-air")
        data["packages"]={"gateway":"__INCLUDE__packages/inspirair.yaml"}
    else:
        data=config(profile)
    for custom_id in (None, "custom_gateway"):
        case=copy.deepcopy(data)
        label=profile+("-custom-id" if custom_id else "")
        if custom_id:
            case["aldes_usb"]={"id":custom_id}
        case["esphome"]={"build_path":str(ROOT / "build/native-uart-codegen" / label)}
        path=write("native-uart-"+label,case)
        subprocess.run(["esphome","compile","--only-generate",str(path)],check=True)
        text=(ROOT / "build/native-uart-codegen" / label / "src/main.cpp").read_text()
        assert "set_uart_parent(aldes_uart)" in text and "aldes_usb_config::configure(aldes_native_usb)" in text
        assert "aldes_usb_config::LinkMonitor(aldes_native_usb," in text
        expected_id=custom_id or {"tone-air":"gateway", "tflow":"tflow_gateway", "inspirair":"inspirair_gateway", "discovery":"usb_discovery"}[profile]
        assert expected_id+"->set_link_available(available);" in text
        assert "HasLoopOverride<aldes_usb_config::LinkMonitor>::value" in text
hardware={"esphome":{"name":"aldes-hardware-uart","build_path":str(ROOT/"build/native-uart-codegen/hardware")},
          "esp32":{"board":"esp32dev","framework":{"type":"esp-idf"}},
          "logger":{"baud_rate":0},
          "external_components":[{"source":{"type":"local","path":str(ROOT/"components")},"components":["aldes_usb"]}],
          "uart":{"id":"serial_bus","tx_pin":1,"rx_pin":3,"baud_rate":115200,"rx_buffer_size":1024},
          "aldes_usb":{"id":"gateway","uart_id":"serial_bus","profile":"TONE"}}
path=write("hardware-uart",hardware)
subprocess.run(["esphome","compile","--only-generate",str(path)],check=True)
text=(ROOT/"build/native-uart-codegen/hardware/src/main.cpp").read_text()
assert "set_uart_parent(serial_bus)" in text and "aldes_usb_config::configure(" not in text
assert not (ROOT/"build/native-uart-codegen/hardware/src/esphome/components/tinyusb").exists()
assert "LinkMonitor" not in text
hardware["uart"]["debug"]={"dummy_receiver":True}
validate("reject-second-uart-reader",hardware,False)
print("PASS native CDC profiles and classic ESP32 hardware UART without USB dependency")
