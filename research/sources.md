# Sources, pinned revisions and attribution

Initial T.One source/stack review: 24 November 2026. The T.One reference
repositories are ordinary clones under ignored `.references/`, not Git submodules. They were left unmodified. Neither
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

## Community evidence and contributions

Attributions reviewed against the supplied public HACF posts (via topic JSON),
GitHub repositories, PRs and commits on **1 December 2026**. The pinned revisions
above and in the [T.Flow investigation](topics/tflow/README.md#sources-and-pinned-revisions)
identify the material used by this port; a live repository link is not a new pin.
A public report of a working predecessor is not validation of this ESP32-S3
firmware. Community interpretations, adapted code and local experiments are
separate evidence, and credit does not imply endorsement.

### T.One: adapted implementation and protocol evidence

- **Alexandre / kikisarem:** [Aldes Pilot Community](https://github.com/kikisarem/aldes-pilot-community)
  is the directly adapted T.One upstream: USB descriptors, class-driver behavior,
  report layouts, command construction/masking, recovery and guards. See the
  [pinned code](https://github.com/kikisarem/aldes-pilot-community/tree/17f6ae941552a4dd8db7d1866445fdb7361c05a8),
  [initial investigation #581](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/581),
  [settings #594](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/594),
  [IHM-confirmed modes #595](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/595)
  and [publication #597](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/597).
  The ESP32 transport/state machine, native ESPHome integration and continuing
  development/maintenance are this port's work; see [NOTICE](../NOTICE) for scope.
- **tiagfernandes:** the [1 January 2026 public capture #505](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)
  supplies USB descriptors, zero line coding, a complete 112-byte `0x22` and
  partial `0x21`, with initial thermostat setpoint/temperature identifications.
  The complete `0x22` is retained in `tests/fixtures/hacf505_report22.json`, without
  duplicate NAK retransmissions; the partial `0x21` is not a complete report.
  His captures underlie djtef's and Alexandre's later analyses.
  [#586](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/586) explicitly
  distinguishes privately shared captures from public excerpts: those private
  captures are not redistributed here. See also
  [#588](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/588) and his
  [Pico 2 W adaptation and working report #599](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/599).
- **djtef:** T.One Modbus/ESPHome development and
  [TOUG](https://github.com/djtef/toug), plus analysis of tiagfernandes' USB
  recordings: preliminary structures, commands and navigation hypotheses.
  [#185](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/185) records earlier
  Modbus work; [#437, 26 June 2025](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/437)
  proposes replacing the gateway directly with an ESP32 under ESPHome over USB,
  as a theoretical possibility, not a hardware validation. See
  [#582](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/582),
  [early interpretations #584](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/584),
  [capture provenance #596](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/596)
  and the [TOUG project presentation](https://forum.hacf.fr/t/defidiy25-toug-passerelle-esphome-pour-piloter-la-pac-aldes-t-one-sans-cloud-et-avec-routeur-solaire/68244).
  The consolidated [outlet-state reference](topics/outlet-states/README.md#remote-control-modbus-reference)
  uses TOUG revision `5f3c03ad6b050b8cca9054b212b1aaf902a9e716`: remote-control
  register 5029 and channel masks in `esphome/devices/telecommande_air.yaml`,
  AIR/AquaAIR package inheritance, separate GPIO drive signals and the USB logger.
  Credit djtef for this logical-channel implementation and the
  [actuator-drive explanation](https://www.hacf.fr/toug-aldes-t-one/). The topic records
  the implementation/table discrepancy and unverified channel limits.
  This is a separate-bus reference, not a USB mapping, mechanical-position
  measurement or hardware validation of this port; no TOUG code is imported here.
  Initial report labels, mode assignments and initialization/navigation claims
  remain historical hypotheses wherever later independent evidence differs.
- **RD13:** secondary T.One reports and IHM comparisons: weekly programs,
  technical measurements, energy/cost blocks, startup-only readings and refresh/
  page `4A` lockups. His [#616](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/616)
  also describes experimental `climate`/`water_heater` entities and individual zone
  OFF, including a zone without the expected effect. See
  [#619](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619) and upstream
  [COMMUNITY_PROTOCOL](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/COMMUNITY_PROTOCOL.md).
  These AquaAIR/community comparisons are distinct from our AIR validation;
  probe offsets and historical-period interpretations are not universal mappings.
- **saniho:** [aldes-bridge](https://github.com/saniho/aldes-bridge) investigates
  ConnectBox exchanges with Aldes infrastructure. Alexandre explicitly credits
  the mode tables in [#595](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/595)
  for helping interpret USB commands and compare their effects with the IHM.
- **Yanis / arreus:** K5/K6 software extension integrated into Aldes Pilot
  Community through [PR #2](https://github.com/kikisarem/aldes-pilot-community/pull/2)
  and [merge 331c206](https://github.com/kikisarem/aldes-pilot-community/commit/331c206238be),
  with subsequent upstream masking/REST corrections. His
  [#612](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/612) reports a working
  connection after changing the USB cable. The PR itself does not establish
  physical validation of every zone or of this port; retain that distinction
  when citing community feedback.
  His [six-zone AquaAIR contributions](validation/validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026)
  include supplied captures and IHM comparisons; their scope does not validate
  every function or the latest decoder.

The exchanges [#581–589](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/581)
include framing/checksum research, USB receipt versus device response, premature
three-second cancellation, a measured 13.587-second receipt and `41/21` returning
Hello. [#610–620](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/610)
include extra-zone feedback, cable sensitivity, temperature-candidate cautions
and an ineffective K1 zero command. These are leads with installation-specific
limits, not a deterministic navigation specification.

### T.Flow: pioneering work and directly used decoding


- **Yann Doublet / yanoooou:** pioneering ConnectBox USB emulation and T.Flow
  decoding/framing/checksum investigation from October 2024, later developed
  into the functional STM32 + Pico W control/MQTT gateway
  [Open-connect-box](https://github.com/YannDoublet/Open-connect-box).
  See [#220](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/220),
  [#227](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/227),
  [spontaneous reports #252](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/252)
  and [successful STM32 control #257, December 2024](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/257).
  This is also an important antecedent to the T.One USB research; early
  initialization/Modbus hypotheses are not established protocol requirements.
- **Neuvidor:** initiated the [T.Flow community investigation in September 2022](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/1),
  contributed to Open-connect-box in [May 2025, PR #1](https://github.com/YannDoublet/Open-connect-box/pull/1),
  then extended decoding in [his fork](https://github.com/Neuvidor/Open-connect-box):
  energy counters, DHW level/setpoint, modes, electrical power, PAC/resistance
  states, temporal counters, off-peak input and filter wear. These additions are
  directly used by our experimental T.Flow profile, with unqualified
  semantics retained as raw fields. Exact change references and mapping limits
  are in the [T.Flow topic](topics/tflow/README.md#community-decoding-provenance).

Pinned revisions and the retained MIT provenance are listed in the
[T.Flow source table](topics/tflow/README.md#sources-and-pinned-revisions).
The [T.Flow topic](topics/tflow/README.md) retains exact ELF identity, static
inspection limits and fixture provenance. No STM32 executable is included or
linked. The first ESP32-S3 T.Flow community hardware feedback, by
**benjaminsavoie33** with a local CDC fix, is recorded with its limits in the
[T.Flow hardware evidence](topics/tflow/README.md#first-community-hardware-feedback--10-december-2026).

### Additional technical and historical references

The public HST comparisons are supplied findings retained from a documentation
patch. Their HST/USB/CSV inputs were not reanalysed for this update. Sample counts,
correlations and the specimen digest below identify the reported source analysis;
they are not a new independent validation or confirmed USB mapping.

| Contributor | Contribution and evidence limits | Reference |
|---|---|---|
| Yakov / yakovpakhomov | Independent AquaAIR installation: boot-only USB enumeration, clock loss, DHW gauge and HA integration, on the upstream gateway rather than this port | [Issue #3](https://github.com/kikisarem/aldes-pilot-community/issues/3), [PR #4](https://github.com/kikisarem/aldes-pilot-community/pull/4) |
| [Aarklendoia](https://github.com/Aarklendoia) / Edtech (HACF) | Hardware validation on a five-zone AquaAIR using this ESP32-S3 port, protocol observations and contributed capture evidence; equipment-specific scope and unresolved interpretations remain in the field record | [Field record](validation/validation.md#aquaair-field-feedback--6-december-2026), [issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6), [discussion update](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1#discussioncomment-20181905), [selected corpus](captures/tone-field-evidence-2026-12.json), [8–9 December validation](validation/validation.md#aquaair-v041-validation-sample--89-december-2026), [6–12 December synchronized USB/HST handoff](captures/README.md#aquaair-synchronized-usbhst-selection-612-december-2026) |
| visvic | Obtained/shared Modbus documentation and created the separate historical T.One thread | [T.One #1](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/1), [djtef's acknowledgement #185](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/185) |
| Hugz | Early ESPHome Modbus gateway development and PCB work; requested six-zone support; first community hardware validation of this port (see [record](validation/validation.md#first-community-hardware-validation-hugz-six-zone-reading--4-december-2026)) | [esphome-aldes-tone](https://github.com/hugz/esphome-aldes-tone), [Issue #1](https://github.com/kikisarem/aldes-pilot-community/issues/1), [HACF #11](https://forum.hacf.fr/t/esphome-aldes-usb-gateway-piloter-les-appareils-aldes-en-local-avec-un-esp32-s3/86295/11) |
| tikismoke | Help with early electronics and Modbus investigations; the linked first reply recommends measuring electrical characteristics before assuming a bus | [T.Flow #2](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/2), [T.One introduction](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/1) |
| PaC | Dee Fly Cube USB/iBUS and electronics research; does not establish T.One/T.Flow compatibility | [#77](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/77) |
| AirV | Electronics and ConnectBox technical investigations, with stated analysis limitations | [#157](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/157) |
| Evariste86 | Public AquaAIR HST export from 24 June 2021; reported SHA-256 `64ff3db60c822151d517d624c290f15a354b7313700bad750e19168bc64c9b38`. Independent configuration and journal field names, not simultaneous USB measurements | [#576](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/576) |
| AndroidDRE | Binary T.One journal analysis and internal-state flags; journal sampling does not identify a live USB damper map | [#580](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/580), [#600](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/600), [#608](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/608) |
| ataradov | Author of usb-sniffer-lite, used for tiagfernandes' public captures | [usb-sniffer-lite](https://github.com/ataradov/usb-sniffer-lite), [capture #505](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505) |

Only public excerpts and anonymized owner-supplied evidence are published here.
Original raw logs and privately exchanged captures remain private. No proprietary
PAC firmware is included. This is a source/provenance index, not an exhaustive
history of the community.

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
