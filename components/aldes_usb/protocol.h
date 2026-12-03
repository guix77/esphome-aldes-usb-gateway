// SPDX-License-Identifier: Apache-2.0
// Protocol layouts and masks adapted from Aldes Pilot Community, Copyright 2026 kikisarem.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace esphome::aldes_usb::protocol {
constexpr size_t MAX_FRAME = 255;
constexpr uint32_t FRESH_MS = 60000;
constexpr uint32_t TX_TIMEOUT_MS = 90000;
constexpr uint32_t READBACK_TIMEOUT_MS = 60000;

struct Frame {
  std::array<uint8_t, MAX_FRAME> bytes{};
  uint16_t size{0};
  uint8_t opcode() const { return size >= 7 ? bytes[4] : 0; }
};

uint16_t le16(const uint8_t *p);
uint32_t le32(const uint8_t *p);
bool valid_frame(const uint8_t *p, size_t n);
void seal(uint8_t *p, size_t n);

// Accepts both public RX signatures (FA FD and local FF FD). A short USB
// packet ends a transfer; incomplete frames must never span that boundary.
class Framer {
 public:
  using Callback = void (*)(void *, const Frame &);
  void set_callback(Callback callback, void *context) { callback_ = callback; context_ = context; }
  using RejectedCallback = void (*)(void *, const uint8_t *, size_t, const char *);
  void set_rejected_callback(RejectedCallback callback) { rejected_ = callback; }
  void feed_packet(const uint8_t *p, size_t n, uint32_t now);
  uint32_t resynchronized_frames{0};
  void reset();
  void expire(uint32_t now);
  uint32_t valid{0}, invalid{0}, truncated{0}, checksum_errors{0};
 private:
  void reject_(const char *reason, size_t size);
  RejectedCallback rejected_{nullptr};
  void consume_();
  void drop_(size_t n);
  Frame buffer_{};
  Frame candidate_{};
  bool replaying_{false};
  uint32_t last_byte_{0};
  Callback callback_{nullptr};
  void *context_{nullptr};
};

struct Report21 {
  std::array<uint16_t, 6> setpoints{};  // centidegrees; zero means no setpoint, not proven OFF
  std::array<int16_t, 6> candidates{};
  std::array<bool, 6> candidate_valid{};
  uint32_t departure{0}, return_date{0}, clock{0};
  std::array<uint16_t, 8> unknown_words{};
  uint16_t heating_setback{0};  // UInt16 LE, hundredths of a degree Celsius
  uint8_t unknown_83{0}, unknown_86{0};
  uint8_t air{0xFF}, ecs{0xFF}, ecs_level{0xFF};
};
bool decode21(const Frame &frame, Report21 &out);
struct FatDateTime { uint16_t year; uint8_t month, day, hour, minute, second; };
bool decode_fat_datetime(uint32_t raw, FatDateTime &out);

enum class CommandKind : uint8_t { SETPOINT, AIR, ECS, VACATION_CLEAR, VACATION_SET, RECOVERY };
struct Command {
  CommandKind kind{CommandKind::SETPOINT};
  uint8_t zone{0};  // zero-based
  uint16_t value{0};
  Frame frame{};
  uint32_t departure{0}, return_date{0};
  Report21 baseline{};
};
bool setpoint_command(uint8_t zone, float temperature, Command &out, float minimum = 16, float maximum = 30);
bool zone_off_command(uint8_t zone, Command &out);
bool air_command(uint8_t mode, Command &out);
bool ecs_command(uint8_t mode, Command &out);
Command vacation_clear_command();
bool vacation_command(uint32_t departure, uint32_t return_date, Command &out);
bool encode_fat_datetime(const FatDateTime &date, uint32_t &out);
bool recovery_command(uint8_t page, Command &out);
bool matches(const Command &command, const Report21 &report);

enum class CommandStatus : uint8_t { IDLE, USB_PENDING, AWAITING_READBACK, CONFIRMED, UNCONFIRMED, DELIVERY_UNKNOWN, REJECTED };
const char *command_status_name(CommandStatus status);

// Pure state machine: no timers, logging, transport, or persistence side effects.
// Caller must durably reserve recovery before submitting its frame.
class Session {
 public:
  void set_options(bool writes, bool recovery) { writes_enabled_ = writes; recovery_enabled_ = recovery; }
  void set_mounted(bool mounted);
  void initial_bus_reset();
  void transport_fault();
  void application_rx_fault(bool single_checksum = false);
  void revoke_write_aptitude() { fast_write_ready_ = restore_write_ready_ = transport_stable_ = false; good_reports_ = 0; }
  void observe(const Frame &frame, uint32_t now);
  void tick(uint32_t now);
  bool available(uint32_t now) const;
  bool ready(uint32_t now) const { return available(now) && good_reports_ >= 3; }
  // Readback-based write aptitude is independent of recovery stabilization.
  bool write_ready(uint32_t now) const { return available(now) && !pending() && (transport_stable_ || fast_write_ready_); }
  // A single captured checksum race can still end in a safe readback without
  // entering recovery. It must not extend an adapter's waiting-intent deadline.
  bool readback_can_restore_writes(uint32_t now) const {
    return status == CommandStatus::AWAITING_READBACK && restore_write_ready_ &&
        write_checksum_faults_ <= 1 && now - write_origin_report_at_ <= FRESH_MS;
  }
  bool recovery_stabilizing() const { return !startup_clean_ && !transport_stable_; }
  uint8_t good_reports() const { return good_reports_; }
  bool begin(const Command &command, uint32_t now);
  bool report24_k1(uint32_t now, uint16_t &value) const;
  bool observed_k1(uint16_t &value, uint8_t &source, uint32_t &observed_at) const;
  void invalidate_report24() { report24_valid_ = false; }
  bool begin_k1_variation(const Command &command, uint32_t now, float minimum, float maximum);
  bool next_recovery(Command &out, uint32_t now);
  bool recovery_evidence_current(uint8_t page, uint32_t now) const {
    return mounted_ && active_page == page && now - page_at_ <= 1500;
  }
  void delivered(bool success, uint32_t now);
  void reject() { if (!pending()) status = CommandStatus::REJECTED; }
  bool pending() const { return status == CommandStatus::USB_PENDING || status == CommandStatus::AWAITING_READBACK; }
  bool usb_timed_out(uint32_t now) const { return status == CommandStatus::USB_PENDING && now - started_ >= TX_TIMEOUT_MS; }
  uint32_t age(uint32_t now) const { return now - report_at; }
  void block_recovery() { recovery_blocked = true; }
  void restore_recovery(uint16_t used, uint8_t attempts) {
    used_pages = used; recovery_attempts = attempts;
    // Without trusted wall time, an interrupted episode may already have
    // exceeded its ten-minute deadline. Never extend it by rebooting.
    recovery_blocked = used != 0;
  }

  Report21 report{};
  uint32_t report_at{0}, report_sequence{0};
  uint8_t active_page{0};
  uint16_t used_pages{0};
  uint8_t recovery_attempts{0};
  bool recovery_blocked{false};
  CommandStatus status{CommandStatus::IDLE};
  const Command &command() const { return command_; }
 private:
  bool mounted_{false}, have_report_{false}, writes_enabled_{false}, recovery_enabled_{false};
  uint8_t good_reports_{0};
  uint32_t started_{0}, delivered_at_{0}, submitted_sequence_{0};
  uint32_t page_at_{0}, recovery_started_{0}, recovery_window_{0};
  uint16_t report24_k1_{0};
  uint16_t last_k1_{0};
  uint8_t last_k1_source_{0};
  uint32_t last_k1_at_{0};
  bool report24_valid_{false};
  bool recovery_started_valid_{false};
  bool fast_write_ready_{false}, restore_write_ready_{false};
  bool transport_stable_{false};
  bool startup_clean_{true};
  uint8_t write_checksum_faults_{0};
  uint32_t write_origin_report_at_{0};
  Command command_{};
};

// Passive experimental layouts. Values retain their raw interpretation; no
// calendar/month or money scale is inferred beyond RD13's reported layout.
struct Schedule23 { std::array<std::array<uint32_t, 7>, 4> days{}; };
struct Sensors24 {
  std::array<int16_t, 6> temperatures{};  // offsets 45,47,49,57,61,75, centidegrees
  uint16_t pressure_candidate{0}, valve_angle_raw{0};
};
struct EnergyBlock { std::array<uint32_t, 6> values{}; };
struct EnergyPage { uint8_t opcode{0}, count{0}; std::array<EnergyBlock, 7> blocks{}; };
bool decode23(const Frame &frame, Schedule23 &out);
bool decode24(const Frame &frame, Sensors24 &out);
bool decode_energy(const Frame &frame, EnergyPage &out);
}  // namespace esphome::aldes_usb::protocol
