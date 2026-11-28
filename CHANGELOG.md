# Changelog

## 0.1.0

- Standard AIR/AquaAIR Web firmware variants, browser Wi-Fi provisioning, individual native API keys and managed HTTPS OTA with controller admission. Dynamic Home Assistant timezone; timestamps unavailable before time synchronization.


First public release, prepared against ESPHome 2026.11.0.

- Local ESP32-S3/ESP-IDF USB gateway for T.One AIR; experimental AquaAIR decoding.
- Native zone climates and temperatures, global modes, guarded single setting
  transactions, observed readback, individual OFF/restore and vacation read/clear.
- Periodic energy acquisition, on-demand information/limits/schedules/technical
  monitoring, optional guarded temporary K1 return with persistent restoration journal.
- Version-pinned AIR and AquaAIR packages, local secrets, configurable zones and
  optional developer package; complete checkout examples retained.
- Native ASan/UBSan tests, schema/package validation and five reference firmware
  builds in GitHub Actions, plus fourteen standard Web firmware variants.
- Complete English technical reference and equivalent EN/FR/ES/PT/IT introductions.
- Strictly passive Discovery profile with an independent adapter, compile-time
  transport TX prohibition, pre-framing raw capture, native HA diagnostics and JSONL export.
- Hypothetical K7–K10 and unknown report24 55–56 fields remain documentation-only;
  no Home Assistant entities are created for these unidentified data.
- Cumulative costs use statistical state class `total`; energy remains `total_increasing`.
- Original work under MIT; Apache-2.0 notices and upstream-derived materials retained.

Hardware qualification is limited to one AIR installation with K1–K3 and the
[documented scenarios](docs/compatibility.md). Cooling, K4–K6 and AquaAIR do not
have equivalent validation. Publication requires the release checks and public
tag-resolution check; this preparation entry does not assert a tag already exists.
