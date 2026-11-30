# Developer tools and entity migration

The standard interface uses reports 0x21 and 0x26. The developer package adds
[manual acquisition](automatic-acquisition.md), technical measurements and
individual protocol tools, using the existing acquisition controller.

## Local ESPHome CLI with Docker

Run commands from the repository root. Install Docker Compose, start Docker, and
copy `secrets.yaml.example` to `secrets.yaml`; fill in the Wi-Fi credentials and
API encryption key. Keep this file private. The root YAML files build the local
packages and component directly. The tracked models declare K1–K6. Keep personal zone counts, names and
developer-package selection in ignored `*.local.yaml` overrides, for example:

```yaml
packages:
  device: !include aldes-tone-air.yaml
  # Uncomment for technical reports and developer tools:
  # developer: !include packages/developer.yaml
substitutions:
  zone_count: "3"
```

Save this as `aldes-tone-air.local.yaml`; the tracked model stays reusable.

```sh
docker compose run --rm esphome config aldes-tone-air.local.yaml
docker compose run --rm esphome compile aldes-tone-air.local.yaml
docker compose run --rm esphome upload aldes-tone-air.local.yaml --device DEVICE_IP
docker compose run --rm esphome logs aldes-tone-air.local.yaml --device DEVICE_IP
```

Builds are stored in `build/`, the ESPHome working data in `.esphome/`, and
compiler downloads and caches in the persistent `esphome-cache` Compose volume.
Use an explicit IP address when name discovery is unavailable. To capture logs
for analysis, create `captures/` and append `| tee captures/aldes.log` to the
logs command. For USB flashing on macOS, use ESPHome Web with the factory image
under the build directory if serial access through Colima is unavailable.

## Tools

All component developer buttons require `developer_mode: true`, supplied by `packages/developer.yaml`, are diagnostic
entities and are enabled by default when first registered in Home Assistant.
Existing YAML keys are retained for tools that still exist.

| YAML key | Reference name | Operation |
|---|---|---|
| `ack_20` … `ack_28` | `Debug ACK 0x20` … `Debug ACK 0x28` | One eight-byte control frame, opcode `report + 0x20`, report byte, checksum. This is not a guaranteed destination selector. |
| `pong_13` | `Debug pong 0x13` | One seven-byte Pong, admitted only after the exact valid Ping 0x4A. |
| `experimental_k1_plus` | `Debug K1 +0.5 °C` | One masked K1 write, increasing the latest fresh observed setting by 0.5 °C. |
| `experimental_k1_minus` | `Debug K1 -0.5 °C` | One masked K1 write, decreasing that setting by 0.5 °C. |
| `reconnect_usb` | `Debug reconnect USB` | Soft detach/reattach, at least one second apart; no application frame. |
| `reset_usb` | `Debug reset USB stack` | Full TinyUSB uninstall/install, at least one second off, five-second manual cooldown. |

The K1 primitives require configured K1, healthy persistent
storage, an idle current USB generation and no acquisition/other transaction.
The setting must be nonzero, representable in half-degree steps, and observed
in 0x21 or 0x24 within 60 seconds. An active heating/cooling mode must previously
have been observed in 0x21 on the same USB generation; a 0x24-only startup
or evidence retained across a reset does not establish the mode. A framing
fault must be followed by valid communication before a manual write.
The applicable heating/cooling limits follow the existing resolution order:
valid PAC 0x22, identity-bound persistent limits, YAML fallback, built-in limits.
Both the current and requested values must be in that range. Evidence is
rechecked after logging, immediately before session admission.

These manual writes do not start an acquisition, create a temporary-return
journal, or automatically undo the operator's change. Observe the result and
restore the setting manually when appropriate. USB completion only starts the
readback wait; a newer matching 0x21 confirms the setting, not the cause of a
report transition. Failed or uncertain writes are not replayed.

ACK/Pong have their existing busy/freshness guards, five-second spacing,
90-second USB delivery deadline and 180-second observation deadline. The first
valid frame observed after delivery completes the ACK observation; it does not
prove the requested report was reached. ACKs do not require settings-write
permission, but can change the PAC's active report and make user controls
unavailable. There is no zone-specific ACK or Ping transmission button.

## Retired tools

Remove these YAML blocks; they are no longer accepted:

- `navigation_test`, `advance_page22`, `advance_page23`.
- `rewrite_current_setpoint`.
- `experimental_k6_16`, `experimental_k6_zero`.

Advance 0x22/0x23 sent the same bytes as the corresponding ACK with different
freshness/repetition guards. Advance 0x21 added an old multi-step 0x21/0x20
navigation experiment. Its separate state machine has been removed; individual
ACKs remain for research and functional sequences belong to the acquisition
controller. No artificial Advance coverage for 0x20–0x28 is added.

K6's zero action sent zero rather than restoring an observed original value.
The unchanged-K1 rewrite could not establish causation from an already-equal
readback. Historical observations and capture fixtures remain in the protocol
and validation documents; those notes do not describe currently supported tools.

## Logging and USB observation

| `developer_mode` | `raw_logging` | Detailed IRQ/EP0, SETUP and raw RX/TX captures |
|---|---|---|
| false | false | Off |
| false | true | Rejected: detailed tracing requires developer mode |
| true | false | Off; developer entities and concise protocol traces remain available |
| true | true | On; use logger level DEBUG to see the detailed traces |

The transport is configured before installation. With detailed tracing off,
`esp_intr_alloc` receives the original callback, source, flags, argument and
return-handle pointer directly, and its return code is passed through. No IRQ
observer is installed and no delayed EP0 register snapshots are taken. Changing
tracing on an installed transport is refused; there is no live handler swap.

With tracing on, the original callback is invoked exactly once with its original
argument. Register snapshots remain read-only and bounded. SETUP events continue
to pass unchanged to the original DCD dispatcher in both modes. Descriptor
request and bus-reset counters remain available without recording every SETUP.
Lifecycle/error summaries remain useful without raw logging. CDC entries such as
`USB CDC get line coding requests` are counters of host requests, not buttons.

The RX queue, separate trace queue allocation, USB descriptors, CDC replies,
endpoints, rearming, deferred submissions, ZLP handling, generations, deadlines,
recovery budgets and acquisition/return protocol behavior are preserved. The
trace queue allocation is deliberately unchanged; this cleanup removes detailed
capture work from nominal operation without changing transport startup failure
conditions. [Archived USB investigation](../research/usb/usb-diagnostics.md) explains the hardware
registers and the earlier DMA/IRQ experiments.

The standard operational diagnostics are status, active report, USB mounted,
data available, writes available, last command and last message. Detailed
counters and ages belong to the developer package. Uncertain report-21 fields
are exposed there as raw numeric `unknown_sensor_75_76` and `unknown_sensor_83`;
interpretations are recorded in the [byte mapping](../research/protocol/report21-protocol-analysis.md).

## Home Assistant migration

Names use sentence case, including after `Debug`, while preserving acronyms and
technical references such as USB, CDC, PAC, ACK, DHW, K1 and 0x4A. Unknown mappings
retain `(unconfirmed)`. No `Debug` prefix is added to the five user actions.
Entity YAML keys, explicit ESPHome IDs, diagnostic indices and the device name
are preserved. These are distinct from the name-derived native API identity.

The installed ESPHome 2026.11 implementation computes the entity object-ID hash
from `sanitize(snake_case(name))`; `snake_case` replaces spaces and lowercases.
A casing-only rename therefore preserves that hash. Adding `Debug`, inserting
`0x` or adding descriptive words changes it. An explicit YAML `id` does not
freeze the name-derived hash. The standard entity schema has no `object_id`
override; this component does not patch ESPHome's private identity machinery.

| Previous reference name | New reference name | Name-derived identity |
|---|---|---|
| `Indoor Fan Speed` | `Indoor fan speed` | Preserved |
| `Dhw Energy` | `DHW energy` | Preserved |
| `ACK 0x20` … `ACK 0x28` | `Debug ACK 0x20` … `Debug ACK 0x28` | Changes; the old 0x24 suffix `experimental` is also removed |
| `Pong 0x13` | `Debug pong 0x13` | Changes |
| `Experimental K1 +0.5 C` / `-0.5 C` | `Debug K1 +0.5 °C` / `-0.5 °C` | Changes |
| `Reconnect USB`, `Reset USB stack`, `Restart ESPHome` | Corresponding `Debug reconnect/reset/restart …` names | Changes |
| `Program A` … `Program D` | `Debug program A raw schedule` … `D` | Changes |
| `Report 21 age`, `Report 21 fresh` | `Report 0x21 age`, `Report 0x21 fresh` | Changes |
| `GET LINE CODING` and other CDC counters | `USB CDC get line coding requests`, etc. | Changes |
| The five user action names | Unchanged | Preserved |

Before a future firmware update, record enabled developer entities and their HA
entity IDs. For renamed identities, inspect newly discovered entities and update
cards, automations and explicit Recorder rules that reference old IDs. Preserve
old registry/history entries until their references have been reviewed; no
registry deletion, history purge or HA write is performed by this cleanup.
Disabled-by-default changes do not disable entities already enabled in HA.
The K1–K6 climate names are unchanged, preserving their name-based preference
identity and remembered nonzero settings.

Air-mode option strings also change to sentence case, e.g. `Heating Comfort` →
`Heating comfort`, `Heating Program A` → `Heating program A`. Their numeric
protocol indices are unchanged. Update automations comparing or selecting these
literal strings. Valve-routing labels likewise use `Domestic hot water` and
`Safety standby`; stable protocol/status tokens are not renamed.

## Checks without device access

Use Python 3, a C++17 compiler, and ESPHome **2026.11.0** available as `esphome`.
The ESPHome Python environment includes PyYAML. No research checkout, private
secrets, particular container name or device is required.

```sh
./scripts/test.sh
./scripts/check-config.sh
python3 -B tests/compile_configs.py
python3 -B tests/check_release.py
```

- Native tests compile the actual protocol, class driver (tracing on/off) and
  ESPHome adapter with ASan/UBSan and test doubles. They cover 192 upstream golden
  commands, 50,000 deterministic noisy packets, framing, write/readback, NVS,
  acquisition/return, four logging combinations, faults and no replay.
- Schema validation covers mode boundaries, scalar limits, model-specific probes,
  native USB ownership and removed options, using resolved model packages.
- Package validation covers both models, standard/developer modes, zone counts,
  overrides, sparse zones, external sensors and passive Discovery restrictions.
- Five firmware builds cover both models in standard/developer mode plus Discovery.
  Generated entity registrations are checked for actual presence/absence.
- Release checks cover capture lengths/checksums/redactions, selected photo
  metadata, Markdown links/anchors, entity-key coverage, versions and ignored
  private notes. They complement a human privacy/provenance review.

`tests/package_configs.py` copies packages under ignored `build/package-validation`
and changes only the staged component source to the **current checkout**. CI
therefore never compiles an older release or depends on a future tag. Fictional
credentials are injected into these isolated configurations. Source hashes are
recorded before validation and checked unchanged during firmware builds; final
records are in `build/package-validation/compiled-source-sha256.json`. Per-case
logs are in that directory. Build-only firmware is not an installable release
configured for a real user. No upload command is part of any test script.

For a real local checkout build, follow the [local Docker workflow](#local-esphome-cli-with-docker).
`scripts/compile.sh PATH` is a compile-only CLI helper.

Developer-only buttons, raw schedules and developer-only diagnostics default to
`disabled_by_default: false`; explicit overrides work. Existing Home Assistant
registry choices may need one-time activation. Operational diagnostics use these
mode-dependent defaults (explicit `disabled_by_default` choices take precedence):

| Entity | Normal | Developer |
| --- | --- | --- |
| Last message, USB mounted, Data available, Active report, Protocol status, Device clock | Enabled | Enabled |
| Writes available, Last command result | Disabled | Enabled |
| Recovery attempts, USB errors, Queue overflows, Frame errors, USB bus resets, Report 26 age | Not created | Enabled |

These defaults apply to configured entities; the developer package supplies the
additional diagnostic entities. No standalone restart button is added by the packages because
ESPHome's standard restart entity is not gated by this component's developer mode.

## Release checks

Before publication, run all four commands above on the reviewed final checkout.
Keep the Git history, confirm no private/untracked file is selected for staging,
and compare the component source hashes with the build record. Review CHANGELOG,
five READMEs, license scope and hardware limits. GitHub Actions must pass on the
published commit; a local successful run is not a completed GitHub workflow.

After the actual `v0.1.0` tag is available, run:

```sh
python3 -B tests/check_remote_packages.py
```

This separate check resolves the **real remote** AIR/AquaAIR/Discovery examples in a fresh
configuration directory, without rewriting refs, and compares downloaded component
bytes with the checkout. The tag-validation workflow runs it on tag pushes or
manual dispatch. Until then, this remains an explicit publication gate, not a
claimed result. Tags should remain immutable; package, component, VERSION and
project metadata must agree. A tag alone does not publish generic binary artifacts.

Repository settings are a small manual setup: keep Issues enabled, enable
Discussions for research if desired, disable Wiki (Markdown is authoritative),
and require the native/schema/compile checks on the main branch when the GitHub
plan permits branch protection. Do not add issue forms, a CLA or extra governance
without a concrete need. Release creation, tag/push and hardware upload remain
explicit maintainer operations.

The release metadata correction uses `total` for costs instead of
`total_increasing`. Unidentified report21/report24 fields remain documentation-only.
Discovery adds an independent passive adapter and a transport-level application TX
prohibition; the T.One acquisition, write and restoration algorithms are retained.
The previous hardware campaign remains evidence for T.One, while Discovery needs
its own targeted hardware check. Inspect cost entity metadata/statistics after a
normal user update; docs, packages and CI alone do not require repeating the full
T.One hardware campaign.

## Discovery development

See the [Discovery guide](discovery.md) for the independent adapter, strict schema,
transport TX fuse, raw event format, export and hardware limits. Native tests also
compile Discovery without linking T.One protocol sources. Reference compilation
now includes a fifth Discovery configuration. Removed `experimental_report21`
and `secondary.unknown_sensor_55_56` definitions must be removed from old test YAML;
the developer package exposes the two uncertain report-21 fields as raw numeric sensors; hypotheses remain in the byte mapping.

## Web distribution validation

Run `python3 scripts/build-web.py --validate-only`, followed by
`python3 tests/test_entity_modes.py` to compare actual generated entity registrations
for both models across standard, developer and distribution configurations. The
Web validation covers the fourteen resolved
AIR/AquaAIR variants, and `python3 tests/test_native_time.py` inside the pinned
ESPHome environment for actual ESPHome DST/calendar conversion tests.
`python3 scripts/build-web.py` compiles and assembles the local site and binaries
under `build/web-site`; it never uploads. See the [Web guide](web-installation.md)
for the distribution boundary, provisioning and remaining hardware checks.
The native component suite tests journal recovery after interrupted operations.
