# Sources, pinned revisions and attribution

Reviewed 24 November 2026. All research repositories are ordinary clones under
ignored `.references/`, not Git submodules. They were left unmodified. Neither
firmware compilation nor the standalone tests import files from them.

## Research repositories

| Repository | Commit used | Role |
|---|---|---|
| [kikisarem/aldes-pilot-community](https://github.com/kikisarem/aldes-pilot-community/tree/17f6ae941552a4dd8db7d1866445fdb7361c05a8) | `17f6ae941552a4dd8db7d1866445fdb7361c05a8` | Working Pico USB behavior, report layouts, command masks, recovery and guards; Apache-2.0 |
| [guix77/esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone/tree/26d9831b84075c555bbf35ef14734e37141b211e) | `26d9831b84075c555bbf35ef14734e37141b211e` | Functional reference for zone setpoints, global mode and HA climates; no Modbus implementation or code imported |

Pico files reviewed: `firmware/src/usb_descriptors.c`, `cb_cdc_driver.c`,
`main.c`, `cb_tx.h`, `control_protocol.[ch]`, `netcontrol.c`,
`firmware/include/tusb_config.h`, `pico.py`, `report21.py`, `report_clock.py`,
`reader.py`, `raw_audit.py`, `readback.py`, `recovery.py`, `usbguard.py`,
README, REPRODUCTION, VALIDATION, COMMUNITY_PROTOCOL, NOTICE, THIRD_PARTY and
the Python/C firmware tests. Networking/provisioning components were inspected
to distinguish transport guards from protocol requirements; no Pico Wi-Fi,
provisioning, MQTT, TCP workbench or SDK code is linked into the ESP32 firmware.

Relevant issues/PRs were read, including their public bodies and the empty
issue-comment lists returned at review time:

- [Issue1: additional zones](https://github.com/kikisarem/aldes-pilot-community/issues/1)
  and [PR2: K5/K6](https://github.com/kikisarem/aldes-pilot-community/pull/2).
  The pinned merged code includes the corrected all-zone masking from c567974.
  Attribution: arreus / Yanis.
- [Issue3: a second AquaAIR installation](https://github.com/kikisarem/aldes-pilot-community/issues/3):
  reported boot-only enumeration, clock loss, independent readback and gauge.
  These are the reporter's observations, not hardware validation of this port.
- [PR4: ECS gauge and reproduction notes](https://github.com/kikisarem/aldes-pilot-community/pull/4):
  reviewed as additional evidence; no changes made to either upstream project.

## Community evidence

The experimental T.Flow profile uses YannDoublet/Open-connect-box at
`be34eefb36d84473388cc78c8bd5c6ef037bf709` and Neuvidor/Open-connect-box at
`6205012a3b093ccdb9417776ef3fbc7bea4e4a3e`, under Yann Doublet's MIT license.
Pinned source links, exact ELF identity, static-inspection limits and fixture
provenance are recorded in the [T.Flow topic](topics/tflow/README.md).
No STM32 executable is included or linked.

- [HACF topic](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974).
- [#505, tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505):
  device/configuration/string descriptors, zero line coding, full 112-byte 22
  and partial21. The complete22 bytes are retained in
  `tests/fixtures/hacf505_report22.json`; duplicate NAK retransmissions are
  excluded. The partial21 is not presented as a full captured report.
- [#581–589](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/581):
  framing/checksum discoveries, distinction between USB receipt and response,
  premature3 s cancellation, measured 13.587 s receipt, and41/21 returning Hello.
- [#594–595](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/594):
  individual 88-byte settings writes, template preservation and subsequent
  IHM-confirmed mode offsets. Earlier speculative mode assignments are not
  adopted.
- [#610–620](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/610):
  K5/K6 feedback, cable sensitivity, explicit temperature-candidate caution,
  and discussion of a K1 zero command without effect.
- [#619, RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619):
  passive23–28 mappings, startup-only data and navigation lockups on 4A.

The forum was read through its public topic JSON endpoint when browser fetching
failed. No proprietary PAC firmware is included. Later owner-supplied captures are
published only in the anonymized evidence corpus; original raw logs remain private. Community
attributions also follow upstream NOTICE: djtef / TOUG, YannDoublet /
Open-connect-box and saniho / aldes-bridge. Credit does not imply endorsement.

## Installed development stack

Existing container: `esphome`, image `ghcr.io/esphome/esphome:stable`, reported
version 2026.11.0. No image, mount or existing configuration was changed.
Image digest at review:

```text
ghcr.io/esphome/esphome@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055
```

The public [ESPHome 2026.11.0 tag](https://github.com/esphome/esphome/tree/1feda1bcaa861a5f2e933f2c65d599e44f4b132b)
points to `1feda1bcaa861a5f2e933f2c65d599e44f4b132b`. The actual files inside
the container were inspected directly; these hashes identify those examined
files rather than assuming an image version string proves byte identity:

| Under `/esphome/esphome/components/` | SHA256 |
|---|---|
| `tinyusb/__init__.py` | `25f780cb45ef99eb4151f5517e211e35980ab31fceca8b4614e8d598f20c011d` |
| `tinyusb/tinyusb_component.cpp` | `42054de798847377b859b387260aaf834fb99259c87cc642fea02071976921c5` |
| `tinyusb/tinyusb_component.h` | `c7b5effc84eb7ce75a0b4153f97a7925d60a2320ce0352da89b8ff861fdf0207` |
| `usb_cdc_acm/__init__.py` | `ad26f9f79a4d9b236cbcc32a755fe6b995d16e4d4ca624355296c753a9b3a6d8` |
| `usb_cdc_acm/usb_cdc_acm.cpp` | `43174400f9835daaab35d4a9a6aad36537e07a6470239719947ad63d324439df` |

The corresponding headers and USB backend implementation were inspected too.
Documentation reviewed: [TinyUSB](https://esphome.io/components/tinyusb/),
[USB CDC-ACM](https://esphome.io/components/usb_cdc_acm/).

Actual build dependencies:

| Dependency | Version / package SHA256 |
|---|---|
| ESP-IDF | 5.5.6, selected by the installed ESPHome |
| Espressif esp_tinyusb | 2.2.1 / `9a73a76a6bc17907f6e523342ff6b1e440023e8aac2c11f4691212106ec24e66` |
| Espressif TinyUSB | 0.21.0~6 / `95e10bf67a64897daadb95681c032cfbbdc77240931fc23f47709a254a3db290` |
| Xtensa compiler | esp-14.2.0_20260121, GCC 14.2.0 |

Both USB package versions are pinned in component code generation. These are
registry component hashes, not invented Git commit SHAs. The build artifact
`dependencies.lock` records the complete resolved dependency graph. Pico
upstream's different TinyUSB reference is
`86ad6e56c1700e85f1c5678607a762cfe3aa2f47`; it is not the ESP32 linked stack.

Inside the resolved TinyUSB packages, the reviewed files include `device/usbd.c`,
`device/usbd_pvt.h`, `class/cdc/cdc_device.c`,
`portable/synopsys/dwc2/dcd_dwc2.c`, `tinyusb.c`, `tinyusb_task.c`,
`descriptors_control.c`, `include/tusb_config.h` and default task configuration.
The ELF/map and sdkconfig verify that USB buffers stay in internal BSS, octal
PSRAM and 16 MB flash are configured, and built-in CDC/native USB consoles are
disabled. Actual DMA/timing behavior remains a hardware test.

The target-only climate design was checked against the public
[Home Assistant ESPHome climate integration](https://github.com/home-assistant/core/blob/dev/homeassistant/components/esphome/climate.py):
it derives supported HVAC modes from the advertised list and advertises target
temperature control separately. This inspection is not a live HA acceptance
test and does not pin a production Home Assistant version.

## Licenses and modifications

This repository's original independent work uses MIT; upstream-derived work
retains Apache-2.0, with file notices, the license copy and NOTICE preserved. Modified/adapted
areas are identified in source headers: descriptors, class-driver behavior,
framing/report semantics and command masks. `tests/fixtures/upstream_vectors.json`
was generated from the pinned Python command builders. Test HALs are local
simulations, not copied SDK implementations.

The compiled firmware links ESPHome runtime code under **GPLv3**, with the
Python/tooling side under MIT, as stated by the installed ESPHome's combined
[license](../licenses/ESPHome-LICENSE.txt). Apache-2.0 component source does
not turn the combined firmware into an Apache-only distribution. Preserve the
runtime license and provide corresponding source/build material when
redistributing the combined GPL firmware. Other linked dependency notices also
remain applicable.

TinyUSB is MIT, copyright2012–2026 hathach; the exact linked package's notice is
in [TinyUSB-MIT.txt](../licenses/TinyUSB-MIT.txt). ESP-IDF/esp_tinyusb are
Apache-2.0 with their own component notices; obtain and retain the resolved
packages' licenses when redistributing binaries. The normal ESPHome build also
resolves Wi-Fi/crypto/network components with their respective notices. No
Pico SDK, CYW43, original Python service or Modbus project source is bundled in
the firmware. `.references/` is excluded from the distributable source tree.

## v0.1.0 license scope

Original independent work is MIT, Copyright (c) 2026 Guillaume Duveau.
The pre-existing Apache-2.0 SPDX headers in adapted protocol, descriptor, driver
and related files remain in place; their upstream provenance and generated golden
vectors are not relicensed as exclusively MIT. The complete Apache license is
retained in [licenses/Apache-2.0.txt](../licenses/Apache-2.0.txt), with attribution
and modification context in [NOTICE](../NOTICE). File notices take precedence
over a simplistic repository-wide license badge.

This scope preserves the upstream permission conditions, including attribution,
license and modification notices. ESPHome, ESP-IDF, TinyUSB and other linked
libraries retain their own licenses. The source release is not a promise that a
redistributed binary has only MIT obligations. Web distribution artifacts carry
LICENSE, NOTICE and collected license/notice files from the actual ESPHome,
ESP-IDF and build-component dependencies under `licenses/`.

Official configuration references: [ESPHome packages](https://esphome.io/components/packages/),
[external components](https://esphome.io/components/external_components/) and
[encrypted OTA](https://esphome.io/components/ota/esphome/). Reference builds use
2026.11.0 even if the live documentation describes a newer release.
