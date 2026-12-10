// SPDX-License-Identifier: Apache-2.0
// Adapted protocol semantics: Aldes Pilot Community, Copyright 2026 kikisarem.
#include "protocol.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace esphome::aldes_usb::protocol {
uint16_t le16(const uint8_t *p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
uint32_t le32(const uint8_t *p) { return uint32_t(le16(p)) | (uint32_t(le16(p + 2)) << 16); }
bool valid_frame(const uint8_t *p, size_t n) {
  if (n < 7 || n > MAX_FRAME || (p[0] != 0xFA && p[0] != 0xFF) || p[1] != 0xFD ||
      p[2] != n || p[3] != 0xFF || p[n - 2] != 0xFE) return false;
  uint8_t sum = 0;
  for (size_t i = 0; i < n; i++) sum += p[i];
  return sum == 0;
}
void seal(uint8_t *p, size_t n) {
  uint8_t sum = 0;
  for (size_t i = 0; i + 1 < n; i++) sum += p[i];
  p[n - 1] = uint8_t(0U - sum);
}
void Framer::reset() { buffer_.size = 0; candidate_.size = 0; }
void Framer::drop_(size_t n) {
  if (n >= buffer_.size) { reset(); return; }
  std::memmove(buffer_.bytes.data(), buffer_.bytes.data() + n, buffer_.size - n);
  buffer_.size -= n;
}
void Framer::reject_(const char *reason, size_t size) {
  if (rejected_ != nullptr) rejected_(context_, buffer_.bytes.data(), size, reason);
}
void Framer::consume_() {
  while (buffer_.size) {
    const auto *p = buffer_.bytes.data();
    if (p[0] != 0xFA && p[0] != 0xFF) { drop_(1); continue; }
    if (buffer_.size < 2) return;
    if (p[1] != 0xFD) { drop_(1); continue; }
    if (buffer_.size < 3) return;
    const size_t size = p[2];
    if (size < 7) { reject_("invalid declared length", buffer_.size); invalid++; drop_(1); continue; }
    if (buffer_.size >= 4 && p[3] != 0xFF) { reject_("invalid frame header", buffer_.size); invalid++; drop_(1); continue; }
    if (buffer_.size < size) return;
    if (valid_frame(p, size)) {
      Frame frame = buffer_;
      frame.size = size;
      valid++;
      if (callback_ != nullptr) callback_(context_, frame);
      drop_(size);
    } else {
      // Packet-boundary candidates are handled in feed_packet before this path.
      // Never scan a checksum-invalid payload for arbitrary nested headers.
      reject_(p[size - 2] != 0xFE ? "invalid terminator" : "checksum mismatch", size);
      if (p[size - 2] == 0xFE) checksum_errors++;
      invalid++; drop_(size);
    }
  }
}
void Framer::expire(uint32_t now) {
  if (buffer_.size && now - last_byte_ > 1500) { reject_("incomplete frame timeout", buffer_.size); truncated++; reset(); }
}
void Framer::feed_packet(const uint8_t *p, size_t n, uint32_t now) {
  expire(now);
  // A candidate starts only at a USB packet boundary. Hold it until both the
  // original frame and candidate can be validated; prefer a valid original.
  if (!replaying_ && buffer_.size && (candidate_.size ||
      (n >= 4 && (p[0] == 0xFA || p[0] == 0xFF) && p[1] == 0xFD && p[2] >= 7 && p[3] == 0xFF))) {
    if (candidate_.size + n <= MAX_FRAME) {
      std::memcpy(candidate_.bytes.data() + candidate_.size, p, n);
      candidate_.size += n; last_byte_ = now;
      const size_t original_length = buffer_.bytes[2];
      const size_t need = original_length - buffer_.size;
      bool original_valid = false;
      if (candidate_.size >= need) {
        Frame original = buffer_;
        std::memcpy(original.bytes.data() + original.size, candidate_.bytes.data(), need);
        original_valid = valid_frame(original.bytes.data(), original_length);
      }
      const size_t candidate_length = candidate_.bytes[2];
      if (!original_valid && n == 64 &&
          (candidate_.size < candidate_length || candidate_.size < need)) return;
      const bool candidate_valid = candidate_.size >= candidate_length &&
          valid_frame(candidate_.bytes.data(), candidate_length);
      Frame saved = candidate_; candidate_.size = 0;
      if (!original_valid && candidate_valid) {
        reject_("interrupted report before valid frame at packet boundary", buffer_.size);
        truncated++; resynchronized_frames++; buffer_.size = 0;
      }
      replaying_ = true;
      for (size_t offset = 0; offset < saved.size; offset += 64)
        feed_packet(saved.bytes.data() + offset, std::min(size_t(64), size_t(saved.size) - offset), now);
      replaying_ = false;
      return;
    }
  }
  if (n > 64) { if (rejected_ != nullptr) rejected_(context_, p, std::min(n, MAX_FRAME), "oversized USB packet"); invalid++; reset(); return; }
  for (size_t i = 0; i < n; i++) {
    if (buffer_.size == MAX_FRAME) { reject_("frame buffer full", buffer_.size); invalid++; reset(); }
    buffer_.bytes[buffer_.size++] = p[i];
    last_byte_ = now;
    consume_();
  }
  if (n < 64 && buffer_.size) { reject_("incomplete frame at USB transfer boundary", buffer_.size); truncated++; reset(); }
}
bool decode21(const Frame &f, Report21 &out) {
  const auto *p = f.bytes.data();
  if (f.size != 90 || f.opcode() != 0x21 || p[0] != 0xFF || !valid_frame(p, f.size)) return false;
  for (size_t i = 0; i < 6; i++) {
    out.setpoints[i] = le16(p + 13 + i * 2);
    const uint16_t raw = le16(p + 53 + i * 2);
    out.candidates[i] = static_cast<int16_t>(raw);
    // Zero is also excluded: missing/startup sensors have been observed as zero.
    out.candidate_valid[i] = raw != 0xFFFF && raw != 0;
  }
  out.departure = le32(p + 5); out.return_date = le32(p + 9); out.clock = le32(p + 77);
  for (size_t i = 0; i < 4; i++) {
    out.unknown_words[i] = le16(p + 25 + i * 2);
    out.unknown_words[i + 4] = le16(p + 65 + i * 2);
  }
  out.heating_setback = le16(p + 75);
  out.unknown_83 = p[83];
  out.unknown_86 = p[86];
  out.air = p[81]; out.ecs = p[82]; out.ecs_level = p[73];
  return true;
}
bool decode_fat_datetime(uint32_t raw, FatDateTime &out) {
  if (raw == 0) return false;
  out = {uint16_t(1980 + (raw >> 25)), uint8_t((raw >> 21) & 15), uint8_t((raw >> 16) & 31),
         uint8_t((raw >> 11) & 31), uint8_t((raw >> 5) & 63), uint8_t((raw & 31) * 2)};
  if (out.month < 1 || out.month > 12 || out.day < 1 || out.hour > 23 || out.minute > 59 || out.second > 59) return false;
  constexpr uint8_t days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  const bool leap = out.year % 4 == 0 && (out.year % 100 != 0 || out.year % 400 == 0);
  return out.day <= days[out.month - 1] + (out.month == 2 && leap ? 1 : 0);
}
static Command blank(CommandKind kind) {
  Command c{}; c.kind = kind; c.frame.size = 88;
  c.frame.bytes.fill(0xFF);
  auto *p = c.frame.bytes.data();
  p[0] = 0xFD; p[1] = 0xFA; p[2] = 88; p[3] = 0xFF; p[4] = 0x10;
  std::fill(p + 53, p + 73, 0);  // Preserve the captured write template, never copy report21.
  p[86] = 0xFE;
  return c;
}
bool setpoint_command(uint8_t zone, float t, Command &out, float minimum, float maximum) {
  if (zone >= 6 || !std::isfinite(t) || !std::isfinite(minimum) || !std::isfinite(maximum) || minimum < 5 || maximum > 35 || minimum > maximum || t < minimum || t > maximum) return false;
  // AIR/AquaAIR targets use whole degrees; reject fractional requests without rounding.
  const float whole = std::round(t);
  if (std::fabs(t - whole) > 0.001f) return false;
  out = blank(CommandKind::SETPOINT); out.zone = zone; out.value = uint16_t(whole * 100);
  auto *p = out.frame.bytes.data() + 13 + 2 * zone;
  p[0] = out.value & 0xFF; p[1] = out.value >> 8;
  seal(out.frame.bytes.data(), out.frame.size); return true;
}
bool zone_off_command(uint8_t zone, Command &out) {
  if (zone >= 6) return false;
  out = blank(CommandKind::SETPOINT); out.zone = zone; out.value = 0;
  out.frame.bytes[13 + 2 * zone] = out.frame.bytes[14 + 2 * zone] = 0;
  seal(out.frame.bytes.data(), out.frame.size); return true;
}
bool air_command(uint8_t mode, Command &out) {
  if (mode > 8) return false;
  out = blank(CommandKind::AIR); out.value = mode; out.frame.bytes[81] = mode;
  seal(out.frame.bytes.data(), out.frame.size); return true;
}
bool ecs_command(uint8_t mode, Command &out) {
  if (mode > 2) return false;
  out = blank(CommandKind::ECS); out.value = mode; out.frame.bytes[82] = mode;
  seal(out.frame.bytes.data(), out.frame.size); return true;
}
Command vacation_clear_command() {
  Command out = blank(CommandKind::VACATION_CLEAR);
  std::fill(out.frame.bytes.begin() + 5, out.frame.bytes.begin() + 13, 0);
  seal(out.frame.bytes.data(), out.frame.size); return out;
}
bool encode_fat_datetime(const FatDateTime &d, uint32_t &out) {
  if(d.year<1980 || d.year>2107 || d.second%2) return false;
  out=(uint32_t(d.year-1980)<<25)|(uint32_t(d.month)<<21)|(uint32_t(d.day)<<16)|
      (uint32_t(d.hour)<<11)|(uint32_t(d.minute)<<5)|(d.second/2);
  FatDateTime checked{};
  return decode_fat_datetime(out,checked) && checked.year==d.year && checked.month==d.month &&
      checked.day==d.day && checked.hour==d.hour && checked.minute==d.minute && checked.second==d.second;
}
bool vacation_command(uint32_t departure,uint32_t return_date,Command &out) {
  FatDateTime d{},r{};
  if(!decode_fat_datetime(departure,d) || !decode_fat_datetime(return_date,r) || departure>=return_date) return false;
  out=blank(CommandKind::VACATION_SET);out.departure=departure;out.return_date=return_date;
  for(unsigned i=0;i<4;i++){out.frame.bytes[5+i]=departure>>(8*i);out.frame.bytes[9+i]=return_date>>(8*i);}
  seal(out.frame.bytes.data(),out.frame.size);return true;
}
bool recovery_command(uint8_t page, Command &out) {
  switch (page) { case 0x20: case 0x25: case 0x26: case 0x27: case 0x28: break; default: return false; }
  out = {}; out.kind = CommandKind::RECOVERY; out.value = page; out.frame.size = 8;
  const uint8_t p[] = {0xFD, 0xFA, 8, 0xFF, uint8_t(page + 0x20), page, 0xFE, 0};
  std::copy(p, p + 8, out.frame.bytes.begin()); seal(out.frame.bytes.data(), 8); return true;
}
bool matches(const Command &c, const Report21 &r) {
  switch (c.kind) {
    case CommandKind::SETPOINT: return c.zone < 6 && r.setpoints[c.zone] == c.value;
    case CommandKind::AIR: return r.air == c.value;
    case CommandKind::ECS: return r.ecs == c.value;
    case CommandKind::VACATION_CLEAR: return r.departure == 0 && r.return_date == 0;
    case CommandKind::VACATION_SET: return r.departure==c.departure && r.return_date==c.return_date;
    default: return false;
  }
}
const char *command_status_name(CommandStatus s) {
  switch (s) {
    case CommandStatus::IDLE: return "idle";
    case CommandStatus::USB_PENDING: return "usb_pending";
    case CommandStatus::AWAITING_READBACK: return "awaiting_readback";
    case CommandStatus::CONFIRMED: return "confirmed_by_readback";
    case CommandStatus::UNCONFIRMED: return "unconfirmed_no_retry";
    case CommandStatus::DELIVERY_UNKNOWN: return "delivery_unknown_no_retry";
    case CommandStatus::REJECTED: return "rejected";
  }
  return "unknown";
}
void Session::set_mounted(bool mounted) {
  if (mounted_ != mounted) {
    if (mounted_ && !mounted) startup_clean_ = false;
    fast_write_ready_ = restore_write_ready_ = transport_stable_ = false;
    have_report_ = false; report24_valid_ = false; good_reports_ = 0; active_page = 0;
    if (pending()) status = CommandStatus::DELIVERY_UNKNOWN;
  }
  mounted_ = mounted;
}
void Session::initial_bus_reset() {
  if (!startup_clean_ || report_sequence || pending()) { transport_fault(); return; }
  have_report_ = report24_valid_ = false; good_reports_ = 0; active_page = 0;
  fast_write_ready_ = restore_write_ready_ = transport_stable_ = false;
}
void Session::transport_fault() {
  startup_clean_ = false;
  fast_write_ready_ = restore_write_ready_ = transport_stable_ = false;
  have_report_ = false; report24_valid_ = false; good_reports_ = 0; active_page = 0;
  if (pending()) status = CommandStatus::DELIVERY_UNKNOWN;
}
void Session::application_rx_fault(bool single_checksum) {
  startup_clean_ = false;
  fast_write_ready_ = transport_stable_ = false;
  if (!single_checksum || ++write_checksum_faults_ > 1) restore_write_ready_ = false;
  // A rejected application frame cannot undo an already confirmed USB delivery.
  // Preserve the original readback deadline and keep the transaction serialized.
  if (status != CommandStatus::AWAITING_READBACK) { transport_fault(); return; }
  have_report_ = false; report24_valid_ = false; good_reports_ = 0; active_page = 0;
}
bool Session::available(uint32_t now) const {
  return mounted_ && have_report_ && active_page == 0x21 && now - report_at <= FRESH_MS;
}
void Session::observe(const Frame &f, uint32_t now) {
  if (!mounted_ || !valid_frame(f.bytes.data(), f.size)) return;
  tick(now);
  active_page = f.opcode(); page_at_ = now; page_sequence_++;
  report24_valid_ = f.opcode() == 0x24 && f.size == 87 && f.bytes[0] == 0xFA;
  if (report24_valid_) {
    report24_k1_ = le16(f.bytes.data() + 5);
    last_k1_ = report24_k1_; last_k1_source_ = 0x24; last_k1_at_ = now;
  }
  if (f.opcode() != 0x21) {
    fast_write_ready_ = restore_write_ready_ = false;
    if (pending()) transport_stable_ = false;
  }
  Report21 decoded;
  if (decode21(f, decoded)) {
    if (!available(now)) good_reports_ = 0;
    report = decoded; report_at = now; have_report_ = true; report_sequence++;
    last_k1_ = decoded.setpoints[0]; last_k1_source_ = 0x21; last_k1_at_ = now;
    if (good_reports_ < 3) good_reports_++;
    if (startup_clean_ || good_reports_ >= 3) { transport_stable_ = true; startup_clean_ = false; }
    // A report received while the IN transfer is pending cannot confirm delivery.
    if (status == CommandStatus::AWAITING_READBACK && report_sequence > submitted_sequence_ && matches(command_, report)) {
      status = CommandStatus::CONFIRMED;
      if (restore_write_ready_ && write_checksum_faults_ <= 1) fast_write_ready_ = transport_stable_ = true;
      restore_write_ready_ = false;
    }
  } else {
    have_report_ = false; good_reports_ = 0; fast_write_ready_ = restore_write_ready_ = false;
    if (f.opcode() == 0x21) { transport_stable_ = false; startup_clean_ = false; }
  }
}
void Session::tick(uint32_t now) {
  if (!available(now)) {
    fast_write_ready_ = false;
    if (active_page == 0x21) { transport_stable_ = false; startup_clean_ = false; }
  }
  if (now - write_origin_report_at_ > FRESH_MS) restore_write_ready_ = false;
  if (!available(now)) good_reports_ = 0;
  if (status == CommandStatus::AWAITING_READBACK && now - delivered_at_ >= READBACK_TIMEOUT_MS) {
    status = CommandStatus::UNCONFIRMED;
    fast_write_ready_ = restore_write_ready_ = transport_stable_ = false;
  }
  // Queued RX can predate an accepted submission. Such an event must not
  // look like a wrapped one-hour expiry and replenish the allowance.
  const uint32_t recovery_elapsed = now - recovery_window_;
  if (recovery_attempts && recovery_elapsed >= 3600000 && recovery_elapsed < 0x80000000U)
    recovery_attempts = 0;
}
bool Session::begin(const Command &c, uint32_t now) {
  tick(now);
  if (!writes_enabled_ || !write_ready(now) || pending() || c.kind == CommandKind::RECOVERY) return false;
  // Snapshot admission before suspending the aptitude, including successor writes.
  restore_write_ready_ = write_ready(now);
  fast_write_ready_ = false;
  write_checksum_faults_ = 0;
  write_origin_report_at_ = report_at;
  command_ = c; started_ = now; submitted_sequence_ = report_sequence; status = CommandStatus::USB_PENDING;
  return true;
}
bool Session::report24_k1(uint32_t now, uint16_t &value) const {
  if (!mounted_ || !report24_valid_ || active_page != 0x24 || now - page_at_ > FRESH_MS) return false;
  value = report24_k1_; return true;
}
bool Session::observed_k1(uint16_t &value, uint8_t &source, uint32_t &observed_at) const {
  if (last_k1_source_ == 0) return false;
  value = last_k1_; source = last_k1_source_; observed_at = last_k1_at_; return true;
}
bool Session::begin_k1_variation(const Command &c, uint32_t now, float minimum, float maximum) {
  tick(now); uint16_t current; uint8_t source; uint32_t observed_at; Command expected;
  if (!mounted_ || pending() || c.kind != CommandKind::SETPOINT || c.zone != 0 ||
      !observed_k1(current, source, observed_at) ||
      !(int(c.value) - int(current) == 100 || int(c.value) - int(current) == -100) ||
      !setpoint_command(0, c.value / 100.0f, expected, minimum, maximum) || c.frame.size != expected.frame.size ||
      !std::equal(c.frame.bytes.begin(), c.frame.bytes.begin() + c.frame.size, expected.frame.bytes.begin())) return false;
  fast_write_ready_ = restore_write_ready_ = false; startup_clean_ = false; write_checksum_faults_ = 0;
  command_ = c; started_ = now; submitted_sequence_ = report_sequence; status = CommandStatus::USB_PENDING;
  return true;
}
const char *Session::recovery_status(uint32_t now) const {
  if (!recovery_enabled_) return "recovery_disabled";
  if (!mounted_) return "usb_not_mounted";
  if (pending()) return "recovery_transaction_pending";
  switch (active_page) {
    case 0x20: case 0x25: case 0x26: case 0x27: case 0x28: break;
    case 0x21: return "waiting_report21";
    case 0: return "recovery_waiting_report";
    default: return "recovery_unsupported_report";
  }
  if (now - page_at_ > 1500) return "recovery_stale_report";
  if (recovery_attempts >= 10 && now - recovery_window_ < 3600000) return "recovery_rate_limited";
  if (recovery_sent_ && now - recovery_last_ < 5000) return "recovery_cooldown";
  const unsigned index = active_page - 0x20;
  if ((recovery_pages_ & (1U << index)) && now - recovery_page_at_[index] < 30000)
    return "recovery_page_cooldown";
  if (recovery_sent_ && page_sequence_ == recovery_sequence_) return "recovery_waiting_report";
  return "recovery_ready";
}
bool Session::next_recovery(Command &out, uint32_t now) {
  tick(now);
  return std::strcmp(recovery_status(now), "recovery_ready") == 0 && recovery_command(active_page, out);
}
void Session::recovery_submitted(const Command &command, uint32_t now) {
  // Called synchronously after usb::submit accepted a freshly prepared ACK.
  tick(now);
  if (recovery_attempts == 0) recovery_window_ = now;
  recovery_attempts++;
  recovery_sent_ = true; recovery_last_ = now; recovery_sequence_ = page_sequence_;
  const unsigned index = command.value - 0x20;
  recovery_pages_ |= uint16_t(1U << index); recovery_page_at_[index] = now;
  command_ = command; started_ = now; status = CommandStatus::USB_PENDING;
}
void Session::delivered(bool success, uint32_t now) {
  if (status != CommandStatus::USB_PENDING) return;
  if (!success) { fast_write_ready_ = restore_write_ready_ = false; status = CommandStatus::DELIVERY_UNKNOWN; return; }
  if (command_.kind == CommandKind::RECOVERY) { status = CommandStatus::IDLE; return; }
  status = CommandStatus::AWAITING_READBACK; delivered_at_ = now; submitted_sequence_ = report_sequence;
}
bool decode23(const Frame &f, Schedule23 &out) {
  if (f.opcode() != 0x23 || f.size != 119 || !valid_frame(f.bytes.data(), f.size)) return false;
  for (size_t p = 0; p < 4; p++) for (size_t d = 0; d < 7; d++) out.days[p][d] = le32(f.bytes.data() + 5 + 4 * (7 * p + d));
  return true;
}
bool decode24(const Frame &f, Sensors24 &out) {
  if (f.opcode() != 0x24 || f.size != 87 || !valid_frame(f.bytes.data(), f.size)) return false;
  constexpr size_t offsets[] = {45, 47, 49, 57, 61, 75};
  for (size_t i = 0; i < 6; i++) out.temperatures[i] = static_cast<int16_t>(le16(f.bytes.data() + offsets[i]));
  out.pressure_candidate = le16(f.bytes.data() + 63); out.valve_angle_raw = le16(f.bytes.data() + 29);
  return true;
}
bool decode_energy(const Frame &f, EnergyPage &out) {
  const uint8_t page = f.opcode();
  const size_t length = page == 0x25 || page == 0x26 ? 175 : page == 0x27 ? 151 : page == 0x28 ? 127 : 0;
  if (length == 0 || f.size != length || !valid_frame(f.bytes.data(), f.size)) return false;
  out.opcode = page; out.count = uint8_t((length - 7) / 24);
  for (size_t b = 0; b < out.count; b++) for (size_t i = 0; i < 6; i++)
    out.blocks[b].values[i] = le32(f.bytes.data() + 5 + b * 24 + i * 4);
  return true;
}
}  // namespace esphome::aldes_usb::protocol
