# Hardware UART through MCP2221 / TOUG

## Reported hardware observations

The maintainer relays the following observations from djtef's T.One AquaAIR,
connected through a TOUG (ESP32 hardware UART and MCP2221 USB CDC). The problem
was reproduced on two TOUG boards.

- Reception works, including valid `0x21` reports containing thermostat setpoints.
- No setting write has been confirmed by the PAC.
- ACK20 and ACK25 appear in the UART TX logs, but the PAC remains on `0x20` or
  `0x25` despite recovery attempts. UART TX logging establishes neither physical
  delivery to the bridge nor USB delivery to the PAC.
- A `0x20` to `0x25` transition was observed. Its causal relationship with ACK20
  has not been established.
- Identical `0x20` reports arrive approximately 40 ms after some ACK20 emission
  requests. This timing alone does not establish acceptance or rejection.
- The TOUG schematic confirms that the MCP2221 is supplied at 3.3 V.

These are maintainer-supplied hardware reports. No exact firmware revision,
raw UART excerpts or capture of USB traffic between the MCP2221 and PAC was
supplied with this feedback. The board schematic was reported by the maintainer
and was not independently inspected for this record.

On the maintainer's T.One AIR, ESP32-S3 native USB CDC supports ACKs and setting
writes after removal of the identity that mimicked the Aldes box. This weakens
the USB identity hypothesis for that AIR installation. The transport and PAC
model both differ from djtef's installation, so this comparison does not isolate
the failure on AquaAIR.

During the earlier [native CDC experiments](../usb-enumeration/README.md#native-cdc-slaveirq-k1-failure),
Slave/IRQ supported eight-byte navigation ACKs but failed on an 88-byte command,
with 24 bytes dropped and a DWC2 watchdog. DMA resolved the observed long-command
failure. This illustrates transport-dependent TX failures. It does not establish
the same failure mechanism in the MCP2221, particularly since short ACKs already
fail to produce reliable navigation on the reported TOUG path.

## MCP2221 configuration limits

The [Microchip MCP2221A data sheet](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2221A-Data-Sheet-DS20005565D.pdf)
(DS20005565D, sections 1.2.2 and 1.3, tables 3-11 through 3-16) documents USB-host
configuration of VID/PID, manufacturer/product/serial strings and power attributes.
Configuration commands cannot be issued through UART.

The documented interface exposes no controls for arbitrary endpoint descriptors,
packet sizes, UART-to-USB packetization or flush latency, buffer sizing, or custom
CDC request handling. There is no exposed equivalent of the ESP32-S3 Slave/IRQ
versus DMA selection. Changing ESP32 UART emission timing cannot directly control
the bridge's USB packet scheduling. No documented means has been identified to
make this bridge reproduce the working S3 USB behavior.

A [community descriptor dump](https://github.com/nonNoise/PyMCP2221A/issues/2)
shows 16-byte CDC bulk endpoints and communication-interface protocol `1` on one
MCP2221A. These values have not been checked on the affected TOUG boards and do
not establish a cause of failure.

## Interpretation and remaining limits

**USB behavioral incompatibility is suspected, but has not been demonstrated.**
Packetization, data availability timing and CDC handling are candidate explanations.
The current evidence does not locate the failure in the ESP32 UART output, bridge,
PAC USB host or application protocol, and establishes no required PAC timing.

The MCP2221 appears poorly suited to experiments requiring control of those USB
behaviors because its documented configuration offers limited scope for adapting
them. This assessment does not establish universal incompatibility with AquaAIR.
A programmable USB bridge would permit such experiments, but its compatibility
with djtef's AquaAIR remains unvalidated.

Comparing actual USB descriptors and observing the UART input and USB transfers
would help distinguish these explanations. Repetition on two boards reduces the
likelihood of an isolated board defect while leaving shared hardware, firmware
and PAC behavior unresolved.

## Experimental composition

The external `aldes_usb` component can consume an existing ESPHome hardware
`UARTComponent` with ESP-IDF, without TinyUSB or the reference-board packages.
The following is an experimental configuration example, not a validated
installation procedure:

```yaml
uart:
  id: aldes_serial
  tx_pin: GPIO1
  rx_pin: GPIO3
  baud_rate: 115200
  data_bits: 8
  parity: NONE
  stop_bits: 1
  rx_buffer_size: 1024

aldes_usb:
  id: gateway
  uart_id: aldes_serial
  profile: TONE
  model: TONE_AIR
```

Pin assignments are examples and must match the board. Disable any other reader,
including a UART debug `dummy_receiver`. The component does not configure or
emulate an external USB bridge. Keep an existing integration’s peripherals and
UART settings; use `uart_id` to select its stream.

A hardware UART omits `packages/usb.yaml` and `tinyusb_id` and provides no USB
mount indication. Protocol freshness determines communication availability and
command admission; local UART submission does not prove PAC acceptance.
