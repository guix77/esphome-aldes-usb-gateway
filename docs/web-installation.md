# Browser installation and managed updates

The Web installer distributes standard user firmware for **T.One AIR** and
**AquaAIR**, with 0–6 configured zones selected before installation. AquaAIR is
experimental; publication of a binary does not extend hardware qualification.
Discovery and advanced tools remain available through [advanced configurations](installation.md).

## Before installation

Use the documented ESP32-S3 DevKitC-1 WROOM-1 N16R8 and a data cable. Read the
[power and USB instructions](installation.md) before connecting the PAC. Flash and
provision through **USB/UART**, never the native USB/OTG connector used by Aldes.
Disconnect the PAC for the first installation. A desktop browser with Web Serial
support is required; unsupported browsers cannot perform installation.

Use Home Assistant **2026.11 or newer**. Its configured timezone must match the
PAC's local clock. No ESPHome Device Builder, CLI, MQTT broker or custom server is
needed for this distribution. Initial installation and recovery require a computer;
normal use and managed updates use the network.

## Install and connect

1. Open the [Web installer](https://guix77.github.io/esphome-aldes-usb-gateway/).
2. Select the exact model and configured thermostat count. Zero zones is available
   for global controls/energy only; it does not discover zones automatically.
3. Connect USB/UART, install, then enter your Wi-Fi credentials through Improv.
4. Add the discovered ESPHome device in Home Assistant. The device name includes
   its MAC suffix, so several gateways can coexist.
5. Let the native integration provision the individual API encryption key, then
   disconnect the ESP32-S3 from the computer.
6. For **T.One AIR and AquaAIR**, **switch off the PAC’s electrical supply and
   wait 5 minutes**.
7. With the PAC still powered off, connect the ESP32-S3 native **USB/OTG** port to
   the PAC’s USB port using the documented power arrangement, then **restore
   power to the PAC**.
8. Check availability and fresh observations before issuing commands. Rename
   entities in Home Assistant if desired.

This is currently the only known procedure that ensures a correct initial state
of the PAC’s USB host. Subsequent firmware updates from Home Assistant use OTA:
**leave the PAC powered on and the ESP32-S3 connected**; the five-minute shutdown
and connection procedure does not need to be repeated.

The ten-minute initial provisioning window can be reopened by resetting the
unprovisioned board. The first key exchange uses native Noise provisioning; it
protects against passive sniffing but not an active attacker on the local network
during pairing. Pair on a trusted local network. There is no shared operational
key embedded in the public firmware.

## Standard behaviour

User writes are enabled; controller admission, freshness, limits, readback and
no-replay protections still apply. Developer mode is off; bounded automatic recovery is enabled.
There are no 0x20/0x22/0x23/0x24 acquisition buttons or automatic technical polling,
and no automatic temporary K1 change. The ordinary 0x21 session and the bounded
0x26 energy acquisition remain. Unexpected reports may still be decoded; this
does not cause the gateway to acquire them.

Costs are decoded directly from 0x26 bytes 161–172, divided by 1000, with a total
computed from the three PAC-provided costs. No tariff is invented, and no 0x22
acquisition is needed. These are PAC estimates, not historical bills. Temperature
limits use the existing observation/cache/fallback policy without forcing 0x22.
See [data policy](data-policy.md) and [hardware limits](compatibility.md).

## Timezone, clock and vacation dates

Web firmware uses `time: platform: homeassistant` with **no explicit timezone**.
Home Assistant sends its parsed timezone and DST rules through the native API;
ESPHome applies them to local/UTC conversion. Device clock and vacation dates remain
unavailable before the time source is valid, so the build machine's detected
fallback timezone is not used to publish initial timestamps. This does not write
the PAC clock. Clock setting is not supported; see the
[research results](../research/topics/clock-write/README.md).

Each PAC local calendar value is converted using the rules for that date, not the
current UTC offset. A round-trip rejects nonexistent spring-forward times.
For a repeated autumn hour the native ESPHome conversion prefers standard time;
the PAC's FAT timestamp contains no DST flag to distinguish its two occurrences.
DST changes use the transmitted rules without recompilation. After changing the
HA timezone itself, reload the ESPHome integration so the API client is recreated
with the new timezone and transmits fresh rules. This does not reconfigure the PAC
clock.

Custom YAML can still specify an explicit `timezone`, as the existing packages do
through `pac_timezone`. That prevents replacement by the HA-provided timezone.

## Managed updates and recovery

Use the **Firmware update** entity in Home Assistant. Updates are offered and
installed on request; they are not installed automatically. Each model/zone variant
has a fixed HTTPS manifest and versioned binaries. TLS certificates are verified;
the native OTA backend checks the manifest checksum before completing installation.
HTTPS trusts the publishing account and hosting infrastructure; the checksum is
an integrity check, not an independent publisher signature.

The **Firmware update** entity uses ESPHome's HTTP updater directly. It does not
check whether an Aldes command, acquisition or K1 restoration is in progress.
A restart can leave a command result uncertain; the restoration journal is used
after reboot, without blindly replaying an unconfirmed restoration.

OTA preserves Wi-Fi and API preferences with the same storage layout and keeps the
chosen variant. To change zone count or model, install the appropriate variant
through the browser. An erase/factory reset clears device credentials and may clear
Aldes journals: never erase during an unresolved operation. A pending restoration remains subject to the journal reconciliation rules
after reboot.

HA stores its keys independently, indexed by MAC. Back up HA. After device erasure,
HA can reuse its saved key when provisioning again; after loss of HA storage while
the device retains its key, recovery requires the known key or a safe serial
reinstallation. Do not assume deleting/recreating an integration recovers a lost key.

## Adoption and local builds

Each public firmware variant advertises its matching YAML for adoption in ESPHome
Device Builder. The firmware supports both managed HTTP updates and native
ESPHome OTA. Native OTA requires the per-device API key provisioned during setup;
the ESPHome 2026.11.0 build explicitly requires encrypted OTA because its default
otherwise accepts plaintext. The API key must also be available to the adopting
ESPHome installation. The running factory firmware retains its HTTP update entity
until the first adopted build is installed. The adopted build omits that entity,
so Home Assistant no longer offers stock firmware that could replace the user's
custom configuration. Native ESPHome OTA remains available. Adoption and native
OTA must be verified on hardware before release.


Advanced users can keep [AIR](../firmware/aldes-tone-air-3.yaml),
[AquaAIR](../firmware/aldes-tone-aquaair-3.yaml) or [Discovery](../firmware/aldes-discovery.yaml) packages.
Keep the same API key when migrating to personal YAML; changing it requires updating
HA accordingly. Personal configuration replaces the Web firmware's managed update
policy. Use the local USB route for the initial migration if needed.

Build public artifacts with `python3 scripts/build-web.py` in ESPHome 2026.11.0.
The script uses checkout-local components, fictional-free unprovisioned network
configuration, and writes only under ignored `build/`. It builds fourteen variants,
records source hashes, and never uploads to hardware. `--validate-only` checks the
resolved distribution policy without compiling. The tag workflow builds the variants
and deploys Pages only on a release tag; manual dispatch produces review artifacts
without deployment. Enable GitHub Pages with GitHub Actions in repository settings.

## Validation limits

Automated schema, native and compile checks establish software behaviour. They do
not establish successful browser flashing, first pairing or OTA on the actual board.
Before claiming the Web path qualified, test two boards with distinct keys, Wi-Fi
and API reconnection, timezone/DST conversion, OTA persistence, an interrupted OTA,
busy refusal, and absence of secondary acquisitions or automatic K1 variation.
Existing AIR validation and AquaAIR limitations remain unchanged.

## Native implementation references

The runtime timezone switch is emitted only when YAML omits `timezone` in
[Home Assistant time code generation](https://github.com/esphome/esphome/blob/2026.11.0/esphome/components/homeassistant/time/__init__.py).
[API time responses](https://github.com/esphome/esphome/blob/2026.11.0/esphome/components/api/api_connection.cpp)
apply the parsed rules; [ESPTime](https://github.com/esphome/esphome/blob/2026.11.0/esphome/core/time.cpp)
uses the offset applicable to each calendar date.
[Home Assistant's connection manager](https://github.com/home-assistant/core/blob/2026.11.0/homeassistant/components/esphome/manager.py)
passes its timezone and provisions unique encryption keys. The local tests exercise
the actual installed ESPHome time implementation rather than relying only on libc
timezone test doubles.
