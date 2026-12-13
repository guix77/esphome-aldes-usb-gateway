# Developing and testing

This guide covers working on the component in a local checkout, exercising its
developer tools and checking changes before publication. Read the
[architecture](architecture.md) for ownership, transactions and safety invariants,
and [contributing](../CONTRIBUTING.md) for submitting a change or observation.
User installations start from the [installation guide](installation.md).

## Local ESPHome CLI with Docker

The reference environment is ESPHome **2026.11.0**. The repository's
`compose.yaml` uses the corresponding ESPHome image and mounts the checkout at
`/config`. Install Docker with Compose and start its daemon before running the
commands below. Native tests use a C++17 compiler with AddressSanitizer and
UndefinedBehaviorSanitizer support; the CI native job uses Clang.

The tracked root device configurations, `tone-air.yaml`,
`tone-aquaair.yaml`, `discovery.yaml` and experimental
`tflow.yaml`, use the **local checkout's**
component and packages. They are for project development and tests. The AIR and
AquaAIR configurations declare six zones by default. User-facing package and
firmware references are in [firmware/](../firmware/).

For a real local device, copy [secrets.yaml.example](../secrets.yaml.example) to
`secrets.yaml` in the checkout, fill in Wi-Fi credentials and a unique API key,
and keep it private. Put personal configuration changes in an ignored
`*.local.yaml`, for example `tone-air.local.yaml`:

```yaml
packages:
  device: !include tone-air.yaml
  # Optional: enable developer entities and detailed logging.
  # developer: !include packages/tone-developer.yaml
substitutions:
  zone_count: "3"
```

Run from the repository root:

```sh
docker compose run --rm esphome config tone-air.local.yaml
docker compose run --rm esphome compile tone-air.local.yaml
```

These commands validate or compile; they do not upload. To install on a device
you intend to operate, use `docker compose run --rm esphome upload
tone-air.local.yaml --device DEVICE_IP`. Network logs are available with
`docker compose run --rm esphome logs tone-air.local.yaml --device DEVICE_IP`.
Use the actual IP if name discovery is unavailable. Initial serial flashing uses
the board's USB/UART connector with the PAC disconnected; follow the
[installation and power procedure](installation.md). Depending on the Docker host,
serial access may require a separate flash from a computer with the factory image.

The local build is under `build/`, ESPHome working data under `.esphome/`, and
the Compose cache in the `esphome-cache` volume. These are not source files. For
research logs, use an ignored private location such as `captures/`; inspect and
redact all logs before sharing them.

## Profile packages

`base.yaml` is shared on the reference board. T.One AIR/AquaAIR use their model
package, `tone-common.yaml` and `tone-zones.yaml`; optional `tone-developer.yaml`
adds T.One tools. `distribution.yaml` assembles T.One Web firmware and
`tflow-distribution.yaml` assembles Hygro+ with VMC; both use
`distribution-common.yaml` for provisioning, adoption and updates.

Experimental T.Flow uses `tflow.yaml` with optional `tflow-developer.yaml`, and
Discovery uses `discovery.yaml`. These profiles do not inherit the T.One packages.
T.Flow also supports remote packages; Hygro+ with integrated VMC has a Web variant. Follow its
[setup guide](tflow.md). The [catalogue](entities.md#experimental-tflow-readings)
defines user/developer and VMC exposure; `model` and `integrated_vmc` are explicit
hardware settings, independent of validation labels.

Experimental InspirAIR Top uses `firmware/inspirair.yaml` for versioned remote
installation and the root `inspirair.yaml` for local development. Both use
`packages/inspirair.yaml`, independently of the other profiles. See its
[limitations and first hardware test procedure](inspirair.md). Run
`sh scripts/test-inspirair.sh` for focused native protocol, adapter and TX safety
tests, and `python3 -B tests/test_inspirair_config.py` in the ESPHome environment
for schema/code generation and profile isolation. Both are included in the
existing native/schema CI entry points; neither builds Web firmware.

## Local release-tag protection

Enable the versioned Git hooks once per clone, from the repository root:

```sh
git config core.hooksPath .githooks
```

The [pre-push hook](../.githooks/pre-push) checks each destination release tag
matching `v*`, the same scope as GitHub Actions. Its name must be exactly `v`
followed by `VERSION` from the commit targeted by that tag, for lightweight and
annotated tags alike. It does not use the current checkout's version. Missing or
empty `VERSION`, a non-commit target or a mismatch blocks the push with an explicit
message. Branch-only pushes, non-release tags and tag deletions are unaffected.
A mixed push is rejected if any release tag fails the check.

The hook uses only Git and a POSIX shell. It checks this tag/version invariant
without rerunning the release suite. The existing GitHub Actions tag/version
check remains the second level of protection; local activation does not replace it.
To test only the hook, without network access or compilation:

```sh
python3 -B tests/test_pre_push.py
```

## Checks without device access

Run the relevant checks for a change. These commands are the local counterparts
of the repository's CI checks. The host examples below require Python 3, ESPHome
**2026.11.0** where applicable, and a suitable C++ compiler. The Docker Compose
commands that follow run the same checks without installing ESPHome on the host.

```sh
./scripts/test.sh
./scripts/check-config.sh
python3 -B tests/compile_configs.py
python3 -B tests/check_release.py
```

| Check | Scope |
|---|---|
| `scripts/test.sh` | Native protocol, command vectors, actual USB transport with tracing on/off, T.One adapter including captured command-queue timeline replay, Discovery passivity/export, and T.Flow protocol/adapter/command checks detailed below. Checks capture/fixture provenance; uses sanitizers and test doubles. |
| `scripts/check-config.sh` | Component schema and resolved packages, including both T.One models, developer mode, zones, Discovery restrictions and T.Flow model/VMC combinations, native entity registrations and rejected cross-profile controls. |
| `tests/compile_configs.py` | Compiles eight checkout-backed ESP32-S3/ESP-IDF configurations: AIR and AquaAIR user/developer, Discovery, T.Flow Hygro+ with VMC user/developer, and T.Flow Nano without VMC developer. Checks generated registration and build defines. All four T.Flow hardware combinations are checked in user/developer mode by the schema/codegen suite without firmware compilation. |
| `tests/check_release.py` | Checks versions, selected captures and redaction, internal Markdown links and anchors, entity-key coverage, README structure and private-file exclusion. It does not check remote links. |

T.Flow native tests cover both provenance-checked fixtures, structural corruption
with repaired checksums, all two-part cuts, chunks 1–64, consecutive reports,
noise, partial timeout/rollover, sentinels, flags, LE counters and sums beyond
32 bits. Adapter tests use the actual USB transport with HAL doubles: final loss
without a successor, counter-only rearm loss without a queued event, loss during
USB installation/logging, old backlog rejection, continuity gaps, reset/generation,
raw capture, unknown fields, freshness, trace-loss separation, CDC responses and
unchanged NVS. TX must fail closed without dedicated T.Flow authorization, even
with a conflicting T.One TX define. Command tests cover supplied vectors, model
bounds, day drafts, optimism, post-delivery confirmation, unknown modes, timeouts,
losses and no replay.

The schema and build checks stage packages under ignored `build/package-validation`
and replace the component source with the current checkout. They use fictional
credentials; they do not depend on a public release tag or upload to a device.
The compilation script records source hashes and build logs there. A successful
build or host test does not qualify USB timing, electrical behavior or a PAC model.
See [hardware evidence](../research/validation/validation.md).

For distribution, entity registration, adoption and time conversion checks, run
the following in the pinned ESPHome environment. The first command prepares the
checkout-backed Web variants consumed by the next two:

```sh
python3 -B scripts/build-web.py --validate-only
python3 -B tests/test_entity_modes.py
python3 -B tests/test_adoption.py
python3 -B tests/test_native_time.py
```

The Web policy check resolves all thirteen variants (twelve T.One model/zone
combinations and Hygro+ with VMC). `node --test tests/test_site.mjs` checks model
switching, manifest selection and translated Hygro+ status. Entity tests check
generated registrations; adoption tests resolve generated Device Builder YAML;
the time test exercises ESPHome's calendar conversion implementation. These are
software checks, not a browser flash, real adoption or hardware OTA test.

### Run the checks with Docker Compose

Run these commands from the repository root. They use the ESPHome version pinned
in `compose.yaml`, the mounted checkout and the Compose cache; no ESPHome install
on the host, device or private credentials are needed. Network access is needed
for images, system packages and build dependencies.

The Compose service fixes `ESPHOME_ESP_IDF_PREFIX` to `/cache/idf`, so direct
ESPHome commands and shell-based checks share the persistent ESP-IDF cache.

The reference ESPHome image includes GCC but not Clang. The native suite treats
warnings as errors and CI uses Clang, so install it inside this **temporary**
container and run the suite there:

```sh
docker compose run --rm --entrypoint /bin/sh esphome -c '
  apt-get update &&
  DEBIAN_FRONTEND=noninteractive apt-get install -y clang &&
  CXX=clang++ ./scripts/test.sh
'
```

The installation is discarded when the container exits. For schema, release,
Web policy, entity, adoption and timezone checks, run:

```sh
docker compose run --rm --entrypoint /bin/sh esphome -c '
  ./scripts/check-config.sh &&
  python3 -B tests/check_release.py &&
  python3 -B scripts/build-web.py --validate-only &&
  python3 -B tests/test_entity_modes.py &&
  python3 -B tests/test_adoption.py &&
  python3 -B tests/test_native_time.py
'
```

Compile the eight checkout-backed reference configurations separately:

```sh
docker compose run --rm --entrypoint /bin/sh esphome -c \
  'python3 -B tests/compile_configs.py'
```

For the complete Web release artifact check, build all thirteen variants and then
check the assembled site. This is substantially longer than schema validation:

```sh
docker compose run --rm --entrypoint /bin/sh esphome -c '
  python3 -B scripts/build-web.py &&
  python3 -B tests/check_web_artifacts.py build/web-site
'
```

To check a published tag rather than checkout-backed references, use the same
container with `python3 -B tests/check_remote_packages.py`; see
[release checks](#release-checks) for its prerequisites. These commands write
build artifacts under ignored `build/` and do not upload firmware.

## Developer tools

The [developer package](configuration.md#developer-package) enables
`developer_mode`, DEBUG/raw logging and the associated entities. It adds manual
system information, tariff/limit, schedule and technical monitoring actions. Their
navigation and temporary K1 return conditions are described in
[acquisition behavior](architecture.md#acquisition-and-return-to-normal-operation).

The package also exposes selected [raw report candidates](entities.md#raw-report-candidates)
for community comparisons, including the remaining unqualified P24 words.
They have neutral names containing the report and offsets, no physical units and
no statistical interpretation. Compare their raw values with complete timestamped
frames, model/versions and independent IHM readings. For a proposed signed or
scaled interpretation, retain the original raw value; do not infer state from a
single zero or coincidental equality. Raw sensors follow the
[measurement retention policy](architecture.md#availability-and-persistence);
held values do not renew source freshness. Configuring them does not request reports.

The package also provides individual diagnostic primitives:

| YAML key | Reference name | Action |
|---|---|---|
| `ack_20` … `ack_28` | `Debug ACK 0x20` … `Debug ACK 0x28` | Submit one guarded ACK; it does not guarantee a particular next report. |
| `pong_13` | `Debug pong 0x13` | Respond once to the exact valid Ping `0x4A`. |

ACK and Pong actions are subject to freshness, serialization and timing guards.
They can change the active report and temporarily make normal controls unavailable.
They retain manual control without an automatic timeout: automatic recovery and
periodic acquisition do not advance the report during an experiment. Three fresh
normal `0x21` reports release this hold; a gateway restart also clears it.
Do not use a raw ACK as though it selected a guaranteed destination or as a
substitute for the acquisition controller. Check [Last message and transaction
status](usage.md#check-the-result-of-a-command), and use the
[research guide](../research/reports/README.md) when designing an experiment.

## Logging and USB observation

For T.One, detailed raw RX/TX, SETUP and IRQ/EP0 traces require both
`developer_mode: true` and `raw_logging: true`, with DEBUG logging. Raw logging
without developer mode is rejected. Developer mode without raw logging retains
developer entities and concise traces. Detailed instrumentation is configured
before USB starts; it cannot be swapped into a live transport.

Tracing is bounded and register snapshots are read-only. Diagnostic trace loss and
USB receive loss are separate; inspect their respective counters when reviewing
logs. USB request counters are observations, not command buttons. Detailed traces
are not an electrical bus capture. The [USB investigation](../research/topics/usb-enumeration/README.md)
describes the instrumentation and its evidence limits.

For equipment without a qualified T.One mapping, use the separate
[Discovery profile](discovery.md): it records raw transport events and prohibits
application transmission. Do not combine it with T.One or developer packages.
Raw logs and payloads can contain private information even after network log lines
are removed. Follow the [capture and contribution guidance](../research/reports/README.md#reproduce-and-contribute-evidence).

### USB enumeration experiments

The [USB enumeration research](../research/topics/usb-enumeration/README.md)
contains the standalone native CDC experiments, reproduction instructions and
results for USB identity changes by OTA, acquisition and K1 writing with DMA on
one T.One AIR, including failed trials and evidence limits. These experiments
are separate from the distributed firmware and packages; they do not qualify
other models or replace the custom USB transport.

## Release checks

On the reviewed final checkout, run the applicable checks above, including the
eight reference builds and the Web validation checks for a distribution change.
Review source hashes, release notes, public capture redaction, attribution and
license material, and avoid staging personal configurations or private logs.
GitHub Actions must be checked on the actual commit; a local pass does not prove a
workflow ran remotely.

For a published release tag, run:

```sh
python3 -B tests/check_remote_packages.py
```

This check resolves the actual public AIR, AquaAIR, Discovery, T.Flow and InspirAIR references
(including all four T.Flow model/VMC combinations in user/developer mode) from a
fresh configuration directory and compares downloaded component files with the
checkout. It needs network access and a published tag matching `VERSION`; use the
checkout corresponding to that tag. Package references, component source and
release metadata must agree.

Before a new tag exists, a focused T.Flow resolution check can use an existing
remote revision containing the same package/component definitions:

```sh
python3 -B tests/check_remote_packages.py --tflow-only --ref COMMIT_SHA
```

This resolves the working tree's T.Flow reference against that remote revision,
including the developer package, without compiling firmware. It does not validate
an unpublished tag; after publication, the normal check above resolves the full
remote firmware entry point and its release pins.

`python3 -B scripts/build-web.py` compiles the thirteen variants and assembles a
local site under ignored `build/web-site`; it does not upload to hardware. The Web
release workflow builds the variants, verifies the assembled artifacts and deploys
Pages on a version-tag push. Manual workflow dispatch creates artifacts without
deploying Pages. `tests/check_web_artifacts.py` checks a complete assembled site,
including manifests, image checksums, source hashes and notices. Tagging, publishing
and device upload are separate maintainer actions.
