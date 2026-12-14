"""Code generation for CDC and ordinary UART; no hardware claim or upload."""
import subprocess
from package_configs import ROOT, prepare, write, config, validate
prepare()
for profile in ("tone-air", "tflow", "inspirair", "discovery"):
    if profile == "inspirair":
        data=config("tone-air")
        data["packages"]={"gateway":"__INCLUDE__packages/inspirair.yaml"}
    else:
        data=config(profile)
    data["esphome"]={"build_path":str(ROOT / "build/native-uart-codegen" / profile)}
    path=write("native-uart-"+profile,data)
    subprocess.run(["esphome","compile","--only-generate",str(path)],check=True)
    text=(ROOT / "build/native-uart-codegen" / profile / "src/main.cpp").read_text()
    assert "set_uart_parent(aldes_uart)" in text and "aldes_usb_config::configure(aldes_native_usb)" in text
    assert "set_link_available" in text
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
hardware["uart"]["debug"]={"dummy_receiver":True}
validate("reject-second-uart-reader",hardware,False)
print("PASS native CDC profiles and classic ESP32 hardware UART without USB dependency")
