# Developer tools and entity migration

The normal interface uses the five functional actions described in
[automatic acquisition](automatic-acquisition.md). Developer buttons expose
individual protocol operations, not a second navigation controller.

## Tools

All component developer buttons require `developer_mode: true`, are diagnostic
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

The K1 primitives require `allow_writes: true`, configured K1, healthy persistent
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
| false | true | Off |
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
conditions. [Archived USB investigation](usb-diagnostics.md) explains the hardware
registers and the earlier DMA/IRQ experiments.

Operational diagnostics usable without developer mode include `status`,
`active_page`, `last_command`, `usb_mounted`, `data_available`, `writes_available`,
`frame_errors`, `usb_errors`, `queue_overflows`, `bus_resets`, `recovery_attempts`
and `report26_age`. They remain optional diagnostic entities disabled by default.
`last_message` remains the ordinary status feedback. Detailed packet/CDC counters,
raw schedules and unknown-field measurements keep their documented research role.
`invalid_frames` remains accepted for compatibility but is omitted from reference
configurations: it includes recognized interruptions, unlike `frame_errors`.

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

- `scripts/test.sh`: actual protocol, driver and component with ASan/UBSan;
  driver suite with detailed tracing on/off; component logging matrix, manual K1
  guards and acquisition/return sequences in all four logging combinations.
- `scripts/check-config.sh`: positive/negative ESPHome schema cases.
- `python tests/compile_configs.py [--personal PATH]` in the staged ESPHome
  container: compile the user example, four developer/raw combinations and an
  optional AIR configuration with fictional credentials. Generated code is also
  inspected for retired classes and expected entity exposure. No upload command
  is used. The isolated binaries are compilation artifacts, not deployable
  installations with configured credentials.

Developer-only buttons, raw schedules and developer-only diagnostics default to `disabled_by_default: false`; explicit YAML overrides remain available. Existing Home Assistant registry entries retain their disabled state and may need one-time activation. User diagnostics keep their previous defaults.

The standalone ESPHome restart button was removed from the reference and personal YAML: it is not controlled by `developer_mode`.
