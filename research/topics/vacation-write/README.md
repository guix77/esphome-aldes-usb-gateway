# Vacation-write experiment

On one three-zone T.One AIR, the owner set departure 26 December 2026 11:09
and return 29 December 2026 12:10 via IHM. Three valid report21 frames showed
bytes `20 59 9A 5D 40 61 9D 5D` at offsets5–12. The existing clear action was
reported delivered in 13,853 ms and confirmed by a valid21 136 ms later;
three following reports retained zero dates. Raw zone targets and Air mode were
unchanged; one intermediate checksum error preceded confirmation. Original logs
are not included here; these are owner-reported observations.

The fixed developer-only test has been replaced by general date programming.
The runtime provides two prepared datetime fields and Program vacation; one
masked 88-byte0x10 writes both FAT/DOS little-endian words. Confirmation uses a
new valid21 after USB completion. No optimistic PAC confirmation or replay.
The transport, acquisition and recovery mechanisms are unchanged.

## Owner-reported hardware validation

The owner reports that the experimental 0x10 write of `20 59 9A 5D 40 61 9D 5D`
was delivered in 16,019 ms and followed 140 ms later by a valid 0x21 with the
exact eight bytes. Raw zone targets and Air mode were unchanged; the transaction
reported `confirmed_by_readback` and returned to `ready`. This validates one
write on the owner's T.One AIR; it does not establish AquaAIR behavior. The full
original log was not found in the local captures during this documentation pass,
so these observations have not been independently reconstructed from raw bytes.

[validation.json](validation.json) is a structured transcription of the owner's
report, not a reconstructed USB capture. Original logs were unavailable; no
anonymized raw-frame extract is fabricated. The fixed bytes remain a test vector
in the research evidence only. Production constructors accept validated dates.

Software validation: native ASan/UBSan tests cover the original template mask,
calendar validation and FAT precision, exact pair readback and staged transaction
(no TX while editing, no pre-delivery confirmation, mismatching readback rejected,
zero raw targets preserved, DST gap/fold refused). Docker ESPHome configuration
checks and regenerated Web/standard entity parity checks passed.

The final standard UI preserves the original read-only `vacation_departure` and
`vacation_return` text sensors unchanged. Separate `vacation_departure_draft` and
`vacation_return_draft` datetime entities prepare the pair; **Program vacation**
sends it, and **Clear vacation** retains its existing action. Historical sensors
are published exclusively from valid PAC observations, never from drafts.
Native tests verify this separation as well as readback transactions. AIR/AquaAIR
standard, developer and regenerated Web entity/configuration checks passed;
the local developer firmware compiled successfully. The user-reported AIR
write remains the hardware evidence; AquaAIR and generalized date entry need
hardware qualification. No additional PAC settings action was issued here.
