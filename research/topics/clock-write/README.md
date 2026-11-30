# Clock-write investigation

Status: **two failed hardware trials on one three-zone T.One AIR**. Clock
reading through `pac_clock` (**Device clock**) is established. Clock writing,
**Synchronize clock** and **Clock drift** are not provided by the normal component.

The [archived patch](clock-write.patch) recreates the manually invoked action and
its tests. All action/constructor/readback descriptions below refer to that patch,
not to supported installation instructions. Both standard and developer packages
receive the action only when the patch is applied.

## Reproducing the code

The patch is based on the source tree produced by this research separation,
following parent commit `482289c`. It retains the latest date-first, little-endian
word trial; the earlier time-first version is described below. A future source
change may require adapting patch context.

From the repository root, in a temporary research checkout:

```sh
git apply --check research/topics/clock-write/clock-write.patch
git apply research/topics/clock-write/clock-write.patch
./scripts/test.sh
```

This restores code and software tests; it does not compile, flash or issue a
hardware command. Firmware installation and each hardware action are separate
manual steps. Do not mix this patch into routine builds. Raw originals remain in
ignored `captures/`; the [sanitized extract](captures.json) preserves both trial
layouts and readbacks using synthetic calendar dates and relative log times.

## Sanitized evidence

`captures.json` contains the last captured pre-write report, the TX, the first
following complete report and a late report within 100 seconds for each trial.
All frame lengths and checksums are checked during extraction. Calendar values
are translated to a synthetic target date; all RX payload except clock is zeroed,
including temperatures, settings, modes and vacation dates. Checksums are recomputed.
These are transformed evidence extracts, not original RAW captures. Preservation
of settings is checked against the private originals before redaction; the public
zeroed payload cannot independently prove that check.

To regenerate from the private originals, from the repository root:

```sh
python3 research/topics/clock-write/extract.py \
  --time-first captures/clock-sync-developer.log \
  --date-first captures/clock-word-order.log \
  --output research/topics/clock-write/captures.json
```

## Evidence and remaining hypothesis

The existing 88-byte settings command 0x10 uses the same offsets as report 0x21
for setpoints (13–24), vacation dates (5–12), Air (81) and ECS (82). Existing
[masked writes](../../captures/writes-2026-11-27.md) support individual setpoint/mode
writes; vacation clearing has owner-reported validation. They do not prove that
all readable fields are writable. In particular, clearing dates does not establish
arbitrary date writing.

The pinned [community constructor](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/pico.py)
uses the captured 0x10 template and masks unrelated settings. Its
[clock decoder](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/report_clock.py)
corroborates FAT decoding on reception; it supplies no clock-writing validation.
The [report-21 byte audit](../../reports/0x21.md#comparison-with-settings-command0x10)
shows that bytes 73–80, including the clock, are FF in existing settings writes.
Thus **writing FAT LE32 to 77–80 is a plausible, unvalidated USB hypothesis**.
Clock-write captures now exist, but neither trial below produced a correction.
No successful USB clock write has yet been observed.

## Request construction

The request uses the existing masked constructor, never a copy of a received
report: `FD FA 58 FF 10`, FF masks, the template's twenty zero bytes at 53–72,
FE at 86 and additive checksum at 87. Only bytes 77–80 and the checksum differ
from the neutral masked template. The format is:

```
(year - 1980) << 25 | month << 21 | day << 16 |
hour << 11 | minute << 5 | (second / 2)
```

The canonical value used for readback remains FAT. In the current targeted
variant, the date word is emitted first (77–78), then the time word (79–80), each
little-endian. The earlier failed variant emitted the whole FAT value little-endian
(time word first). Odd seconds are rounded down.
Dates must be valid in 1980–2107. No consigne, mode or vacation value is copied
into the request. UTC is converted to local civil time by the configured
ESPHome time source before encoding; Web firmware uses the HA-provided timezone.

The action requires valid reference time, a fresh write-ready 0x21, healthy
persistence and idle USB/controller state. It refuses while an acquisition is
active, shares the existing serialized write transaction and never retries or
replays after failure/reboot. No settings display overlay is applied to the clock.

## Readback and collateral observations

A report received before USB completion cannot confirm the write. A subsequent
valid 0x21 must have exactly the same six setpoints, Air mode, ECS mode and raw
vacation departure/return values as the admission snapshot. A change to any of
these in a valid report while the transaction is pending is latched, even if a later
report restores the old value. After USB completion it marks the transaction
unconfirmed and reports the discrepancy;
an independent external change cannot be distinguished from a side effect.
No automatic restoration is attempted.

For time T encoded at submission, submission instant S, USB completion D and
readback R, the accepted device time is between:

```
T + elapsed(R,D) - 4 seconds
T + elapsed(R,S) + 4 seconds
```

The window allows application anywhere between submission and USB completion,
plus two FAT ticks for quantization/observation tolerance. Calendar arithmetic
handles midnight, month/year rollover and leap years. Monotonic elapsed times
are used; a DST transition during the transaction may prevent confirmation.
The existing 90-second USB and 60-second post-delivery deadlines remain.
A matching readback establishes consistency, not causation when the clock was
already correct. A shorter delivery window provides stronger evidence of accuracy.

## Hardware test procedure for the archived patch

1. Install the updated firmware through the usual update path. Enable developer
   logging for the capture; the button itself also works in standard mode.
   No PAC power cycle or deliberate setpoint change is needed for this test.
2. Confirm stable 0x21 reception and correct HA/reference timezone and current
   time. Record IHM date/time and two pre-test raw reports. Record all six raw
   setpoints, Air/ECS and both vacation values. Avoid a DST transition and
   scheduled/external settings changes during the short observation window.
3. Prefer the already incorrect post-outage clock, if present. Record the initial
   discrepancy; do not infer reference time from log timestamps alone. If it is
   already correct, the trial can check preservation but cannot establish that
   the PAC accepted a clock write.
4. Capture logs, then press **Synchronize clock once**. Preserve Settings TX,
   USB completion, all subsequent RAW 0x21 frames, transaction status and IHM time.
   Verify the 88-byte frame changes only 77–80/checksum against the neutral template.
5. Require a post-delivery matching clock and unchanged settings, then observe at
   least three further 0x21 frames (roughly one minute) and inspect the IHM.
   A changed setting, invalid date, mismatch or timeout is a failed/unconfirmed
   trial, not permission to send repeated requests. Check actual controls first.
6. Repeat only after reviewing the first capture; obtain a separate rollover trial
   if relevant before enabling automatic correction. AquaAIR requires its own
   hardware validation. Success on one AIR does not establish universal support.

Keep original timestamps, travel dates and network identifiers private. Redact
clock/vacation fields in public captures and recompute checksums, while retaining
relative times and documented clock-error measurements. Automatic drift detection/correction is a separate follow-up after the USB write
is established.

## AIR observations on 30 November 2026

Two wire layouts were tried on the same three-zone AIR, using only the clock
field of the existing masked 88-byte 0x10 template. In both cases the frame was
USB-delivered, but subsequent valid 0x21 frames kept the old, steadily advancing
clock. The transaction ended unconfirmed. This does not distinguish an ignored
field from a clock overwritten by another controller.

- Time-first LE16/date-second LE16: delivery about 17.1 seconds after submission;
  all complete post-delivery reports retained their settings and old clock.
- Date-first LE16/time-second LE16: one action issued at the start of a minute,
  specifically to make FAT and TOUG's alternative time encodings identical.
  The FAT seconds field was zero. Delivery took about 20 seconds, followed by
  unchanged settings and continued old-clock progression. This did not correct
  the clock.

The [TOUG implementation](https://github.com/djtef/toug/blob/main/esphome/devices/telecommande_air.yaml)
writes registers 16 and 17 as date then time, but uses an internal time encoding
`hour << 11 | floor((minute*60 + second)*8/15)`. This is not generally FAT's
`hour << 11 | minute << 5 | floor(second/2)`. Agreement at selected seconds allows
a word-order trial to isolate layout rather than encoding. It does not establish
that USB and Modbus use the same request schema. The shared opcode 0x10 is an
investigative lead, not proof of Modbus encapsulation.

Original logs remain private under ignored `captures/`; they include network,
calendar and household observations. No unredacted RAW was added to public docs.
Neither failed trial validates automatic synchronization or a universal clock
write format. A date-first big-endian layout has not been tested; no opcode or
unrelated parameter was changed for these trials.
