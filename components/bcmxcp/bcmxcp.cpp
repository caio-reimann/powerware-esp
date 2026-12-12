#include "bcmxcp.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <cmath>
#include <cstring>
#include <cstdio>

namespace esphome {
namespace bcmxcp {

static const char *const TAG = "bcmxcp";

// NUT bcmxcp_ser.c pw_baud_rates[], highest first. XCP Rev C1 §4.1.2.
static constexpr uint32_t kBauds[] = {19200, 9600, 4800, 2400, 1200};
static constexpr uint8_t kBaudCount = sizeof(kBauds) / sizeof(kBauds[0]);

// XCP Rev C1 §4.6 names 0x1B as the menu-backout character. The NUT serial
// driver that actually talks to the 9120 sends 0x1D (bcmxcp_ser.c, comment
// "ESC"). This firmware follows that driver.
static constexpr uint8_t kMenuBackout = 0x1D;

static constexpr uint8_t kCmdId = 0x31;
static constexpr uint8_t kCmdStatus = 0x33;
static constexpr uint8_t kCmdMeter = 0x34;
static constexpr uint8_t kCmdAlarm = 0x35;
static constexpr uint8_t kCmdRequestedOnly = 0xA0;

// Meter indexes are 0-based, matching bcmxcp.h (spec meter number minus 1).
static constexpr uint8_t kMeterOutputVoltsAb = 0;
static constexpr uint8_t kMeterInputVoltsAb = 3;
static constexpr uint8_t kMeterOutputVa = 23;
static constexpr uint8_t kMeterBatteryCharge = 34;
static constexpr uint8_t kMeterRuntime = 35;
static constexpr uint8_t kMeterLoadPhaseA = 47;
static constexpr uint8_t kMeterInputVoltsA = 56;
static constexpr uint8_t kMeterOutputVaRated = 71;
static constexpr uint8_t kMeterOutputVoltsA = 78;

static constexpr unsigned kAlarmBatteryLow = 56;
static constexpr unsigned kAlarmOnBattery = 168;

uint8_t BcmXcp::checksum_(const uint8_t *data, size_t len) {
  uint8_t sum = 0;
  for (size_t i = 0; i < len; i++) {
    sum = (uint8_t) (sum + data[i]);
  }
  return (uint8_t) (0 - sum);
}

bool BcmXcp::uart_is_8n1_() const {
  return this->parent_->get_data_bits() == 8 && this->parent_->get_stop_bits() == 1 &&
         this->parent_->get_parity() == uart::UART_CONFIG_PARITY_NONE;
}

void BcmXcp::setup() {
  if (!this->uart_is_8n1_()) {
    ESP_LOGE(TAG, "A UART do UPS tem de ser 8N1, sem paridade e com 1 stop bit.");
    this->mark_failed();
    return;
  }
  this->begin_hunt_();
}

void BcmXcp::dump_config() {
  ESP_LOGCONFIG(TAG, "BCM/XCP Powerware 9120");
  ESP_LOGCONFIG(TAG, "  UART inicial: %u 8N1", (unsigned) this->parent_->get_baud_rate());
  ESP_LOGCONFIG(TAG, "  Varredura: 19200, 9600, 4800, 2400, 1200");
  LOG_UPDATE_INTERVAL(this);
}

void BcmXcp::loop() {
  PollingComponent::loop();
  if (this->is_failed()) {
    return;
  }
  if (this->phase_ == Phase::IDLE && this->pending_action_ != UpsAction::NONE && this->identified_ &&
      !this->action_in_flight_) {
    this->begin_action_();
  }
  const uint32_t now = millis();
  switch (this->phase_) {
    case Phase::WAIT:
      this->discard_rx_();
      if ((int32_t) (now - this->deadline_) >= 0) {
        this->on_wait_done_();
      }
      break;
    case Phase::WAIT_FRAME:
      this->read_frame_(now);
      break;
    default:
      break;
  }
}

void BcmXcp::update() {
  if (this->phase_ != Phase::IDLE || !this->identified_ || this->pending_action_ != UpsAction::NONE) {
    return;
  }
  this->hunt_ = false;
  this->command_ = kCmdMeter;
  this->attempt_ = 0;
  this->send_current_();
}

void BcmXcp::begin_hunt_() {
  this->hunt_ = true;
  this->identified_ = false;
  this->command_list_known_ = false;
  this->action_in_flight_ = false;
  this->pending_action_ = UpsAction::NONE;
  memset(this->command_bits_, 0, sizeof(this->command_bits_));
  this->baud_index_ = 0;
  this->do_set_baud_();
}

void BcmXcp::do_set_baud_() {
  const uint32_t baud = kBauds[this->baud_index_];
  this->parent_->set_baud_rate(baud);
  this->parent_->load_settings(false);
  ESP_LOGI(TAG, "Tentando %u 8N1", (unsigned) baud);
  this->arm_wait_(20, Phase::SEND_BACKOUT);
}

void BcmXcp::do_backout_() {
  this->discard_rx_();
  this->write_byte(kMenuBackout);
  this->flush();
  this->arm_wait_(100, Phase::SEND_AUTH);
}

void BcmXcp::do_auth_() {
  // XCP Rev C1 §4.3.1. No response is expected. The next command clears it.
  this->discard_rx_();
  uint8_t frame[7] = {0xAB, 0x04, 0xCF, 0x69, 0xE8, 0xD5, 0};
  frame[6] = checksum_(frame, 6);
  this->write_array(frame, sizeof(frame));
  this->flush();
  this->command_ = kCmdRequestedOnly;
  this->attempt_ = 0;
  this->arm_wait_(500, Phase::SEND_CMD);
}

void BcmXcp::send_current_() {
  this->discard_rx_();
  uint8_t frame[4] = {0xAB, 0x01, this->command_, 0};
  frame[3] = checksum_(frame, 3);
  this->write_array(frame, sizeof(frame));
  this->flush();
  this->reset_parser_();
  this->expect_block_ = (this->command_ == kCmdRequestedOnly) ? 0x01 : (uint8_t) (this->command_ - 0x30);
  this->phase_ = Phase::WAIT_FRAME;
  this->deadline_ = millis() + 2500;
  this->last_byte_ms_ = millis();
  ESP_LOGD(TAG, "TX comando 0x%02X", (unsigned) this->command_);
}

void BcmXcp::arm_wait_(uint32_t ms, Phase next) {
  this->phase_ = Phase::WAIT;
  this->after_wait_ = next;
  this->deadline_ = millis() + ms;
}

void BcmXcp::on_wait_done_() {
  switch (this->after_wait_) {
    case Phase::SET_BAUD:
      this->do_set_baud_();
      break;
    case Phase::SEND_BACKOUT:
      this->do_backout_();
      break;
    case Phase::SEND_AUTH:
      this->do_auth_();
      break;
    case Phase::SEND_CMD:
      this->send_current_();
      break;
    case Phase::SEND_ACTION:
      this->send_action_frame_();
      break;
    default:
      this->phase_ = Phase::IDLE;
      break;
  }
}

void BcmXcp::discard_rx_() {
  uint8_t byte;
  while (this->available() > 0 && this->read_byte(&byte)) {
  }
}

void BcmXcp::reset_parser_() {
  this->frame_pos_ = 0;
  this->payload_len_ = 0;
  this->expected_seq_ = 1;
  this->frame_done_ = false;
  this->saw_block_ = false;
  this->frame_block_ = 0;
}

void BcmXcp::read_frame_(uint32_t now) {
  uint8_t byte;
  while (this->available() > 0 && this->read_byte(&byte)) {
    this->last_byte_ms_ = now;
    if (!this->push_byte_(byte)) {
      this->fail_attempt_("quadro recusado");
      return;
    }
    if (this->frame_done_) {
      this->on_frame_();
      return;
    }
  }
  if (this->frame_pos_ > 0 && (int32_t) (now - this->last_byte_ms_) >= 300) {
    this->fail_attempt_("intervalo entre bytes");
    return;
  }
  if ((int32_t) (now - this->deadline_) >= 0) {
    this->fail_attempt_("tempo esgotado");
  }
}

bool BcmXcp::push_byte_(uint8_t byte) {
  if (this->frame_pos_ == 0) {
    if (byte != 0xAB) {
      return true;
    }
    this->frame_[0] = byte;
    this->frame_pos_ = 1;
    return true;
  }
  if (this->frame_pos_ >= kFrameMax) {
    return false;
  }
  this->frame_[this->frame_pos_++] = byte;
  if (this->frame_pos_ < 3) {
    return true;
  }
  const uint8_t length = this->frame_[2];
  if (length < 1 || length > 121) {
    return false;
  }
  const size_t total = (size_t) length + 5;
  if (this->frame_pos_ < total) {
    return true;
  }

  uint8_t sum = 0;
  for (size_t i = 0; i < total; i++) {
    sum = (uint8_t) (sum + this->frame_[i]);
  }
  if (sum != 0) {
    return false;
  }

  const uint8_t block = this->frame_[1];
  const uint8_t seq = this->frame_[3];
  if (!this->saw_block_) {
    if (block != this->expect_block_) {
      return false;
    }
    this->saw_block_ = true;
    this->frame_block_ = block;
  } else if (block != this->frame_block_) {
    return false;
  }
  if ((seq & 0x7F) != this->expected_seq_) {
    return false;
  }
  this->expected_seq_++;
  if (this->payload_len_ + length > kPayloadMax) {
    return false;
  }
  memcpy(this->payload_ + this->payload_len_, this->frame_ + 4, length);
  this->payload_len_ += length;
  if ((seq & 0x80) != 0) {
    this->frame_done_ = true;
  } else {
    this->frame_pos_ = 0;
    this->deadline_ = millis() + 700;
  }
  return true;
}

void BcmXcp::on_frame_() {
  if (this->command_ == kCmdRequestedOnly || this->command_ == kCmdId) {
    if (!this->parse_id_(this->payload_, this->payload_len_)) {
      this->fail_attempt_("bloco de identificação inválido");
      return;
    }
    this->hunt_ = false;
    this->identified_ = true;
    this->fail_count_ = 0;
    this->active_baud_ = kBauds[this->baud_index_];
    this->publish_identity_();
    ESP_LOGI(TAG, "UPS identificado a %u 8N1: %s", (unsigned) this->active_baud_, this->model_);
    this->command_ = 0x40;
    this->attempt_ = 0;
    this->send_current_();
    return;
  }
  if (this->action_in_flight_) {
    this->finish_action_();
    return;
  }
  if (this->command_ == 0x40) {
    this->store_command_list_();
    this->command_ = kCmdMeter;
    this->attempt_ = 0;
    this->send_current_();
    return;
  }
  if (this->command_ == kCmdMeter) {
    this->meter_len_ = this->payload_len_;
    memcpy(this->meter_raw_, this->payload_, this->payload_len_);
    this->command_ = kCmdAlarm;
    this->attempt_ = 0;
    this->send_current_();
    return;
  }
  if (this->command_ == kCmdAlarm) {
    this->alarm_len_ = this->payload_len_;
    if (this->alarm_len_ > sizeof(this->alarm_raw_)) {
      this->alarm_len_ = sizeof(this->alarm_raw_);
    }
    memcpy(this->alarm_raw_, this->payload_, this->alarm_len_);
    this->command_ = kCmdStatus;
    this->attempt_ = 0;
    this->send_current_();
    return;
  }
  if (this->command_ == kCmdStatus) {
    this->publish_readings_();
    this->fail_count_ = 0;
    this->status_clear_warning();
    this->phase_ = Phase::IDLE;
  }
}

void BcmXcp::fail_attempt_(const char *why) {
  if (this->action_in_flight_) {
    ESP_LOGW(TAG, "Ação %s: %s", action_name_(action_code_(this->pending_action_)), why);
    this->action_in_flight_ = false;
    this->pending_action_ = UpsAction::NONE;
    this->phase_ = Phase::IDLE;
    return;
  }
  ESP_LOGW(TAG, "Comando 0x%02X: %s (tentativa %u)", (unsigned) this->command_, why,
           (unsigned) this->attempt_ + 1u);
  this->attempt_++;
  if (this->attempt_ < kMaxAttempts) {
    this->send_current_();
    return;
  }
  this->attempt_ = 0;
  if (this->hunt_ && this->command_ == kCmdRequestedOnly) {
    this->command_ = kCmdId;
    this->send_current_();
    return;
  }
  if (this->identified_ && this->command_ == 0x40) {
    this->command_list_known_ = false;
    ESP_LOGW(TAG, "Sem lista de comandos. Ações oferecidas: ligar, desligar, desligar e religar, teste de bateria.");
    this->command_ = kCmdMeter;
    this->send_current_();
    return;
  }
  if (this->hunt_) {
    this->next_baud_();
    return;
  }
  this->on_poll_failed_();
}

void BcmXcp::next_baud_() {
  this->baud_index_++;
  if (this->baud_index_ >= kBaudCount) {
    this->baud_index_ = 0;
    ESP_LOGW(TAG, "Nenhuma baud rate respondeu. Nova varredura em 5 s.");
    this->arm_wait_(5000, Phase::SET_BAUD);
    return;
  }
  this->do_set_baud_();
}

void BcmXcp::on_poll_failed_() {
  this->fail_count_++;
  this->status_set_warning();
  this->publish_down_();
  if (this->fail_count_ >= 3) {
    ESP_LOGW(TAG, "Ligação XCP perdida. Nova varredura de baud.");
    this->begin_hunt_();
    return;
  }
  this->phase_ = Phase::IDLE;
}

bool BcmXcp::parse_id_(const uint8_t *data, size_t len) {
  // XCP Rev C1 §5.2.1, same walk as NUT upsdrv_initinfo().
  if (len < 2) {
    return false;
  }
  size_t i = 0;
  const uint8_t ncpu = data[i++];
  if (ncpu > 8 || i + (size_t) ncpu * 2 > len) {
    return false;
  }

  char firmware[sizeof(this->firmware_)];
  size_t used = 0;
  firmware[0] = '\0';
  static const char *const kCpu[] = {"painel", "inversor", "retificador", "rede", "display"};
  for (uint8_t cpu = 0; cpu < ncpu; cpu++) {
    const uint8_t minor = data[i++];
    const uint8_t major = data[i++];
    if (minor == 0 && major == 0) {
      continue;
    }
    const char *label = (cpu < 5) ? kCpu[cpu] : "cpu";
    char piece[24];
    const int wrote = snprintf(piece, sizeof(piece), "%s %02X.%02X", label, (unsigned) major, (unsigned) minor);
    if (wrote <= 0) {
      continue;
    }
    if (used + (size_t) wrote + 2 >= sizeof(firmware)) {
      break;
    }
    if (used > 0) {
      firmware[used++] = ' ';
    }
    memcpy(firmware + used, piece, (size_t) wrote);
    used += (size_t) wrote;
    firmware[used] = '\0';
  }
  if (used == 0) {
    snprintf(firmware, sizeof(firmware), "desconhecido");
  }
  snprintf(this->firmware_, sizeof(this->firmware_), "%s", firmware);

  if (i >= len) {
    return false;
  }
  const uint8_t kva = data[i++];
  this->has_nominal_ = false;
  this->nominal_va_value_ = 0;
  if (kva > 0) {
    this->nominal_va_value_ = (uint32_t) kva * 1000u;
    this->has_nominal_ = true;
  } else {
    if (i + 2 > len) {
      return false;
    }
    const uint16_t extended = (uint16_t) data[i] | ((uint16_t) data[i + 1] << 8);
    i += 2;
    if (extended > 0) {
      this->nominal_va_value_ = (uint32_t) extended * 50u;
      this->has_nominal_ = true;
    }
  }

  if (i + 2 > len) {
    return false;
  }
  this->phases_ = data[i++];
  i++;  // output phase angle; NUT skips it

  if (i >= len) {
    return false;
  }
  const uint8_t message_len = data[i++];
  if (i + message_len > len) {
    return false;
  }
  size_t model_len = 0;
  const size_t copy = message_len < (sizeof(this->model_) - 1) ? message_len : (sizeof(this->model_) - 1);
  for (size_t k = 0; k < copy; k++) {
    const uint8_t ch = data[i + k];
    if (ch < 0x20 || ch > 0x7E) {
      break;
    }
    this->model_[model_len++] = (char) ch;
  }
  i += message_len;
  while (model_len > 0 && this->model_[model_len - 1] == ' ') {
    model_len--;
  }
  this->model_[model_len] = '\0';
  if (model_len == 0) {
    snprintf(this->model_, sizeof(this->model_), "desconhecido");
  }

  this->meter_map_len_ = 0;
  this->alarm_map_len_ = 0;
  memset(this->meter_format_, 0, sizeof(this->meter_format_));
  memset(this->alarm_map_, 0, sizeof(this->alarm_map_));

  if (i >= len) {
    return true;
  }
  const uint8_t meter_bytes = data[i++];
  if (i + meter_bytes > len) {
    return true;
  }
  const uint8_t meter_store = meter_bytes < kMeterMapMax ? meter_bytes : kMeterMapMax;
  memcpy(this->meter_format_, data + i, meter_store);
  this->meter_map_len_ = meter_store;
  i += meter_bytes;

  if (i >= len) {
    return true;
  }
  const uint8_t alarm_bytes = data[i++];
  if (i + alarm_bytes > len) {
    return true;
  }
  const uint8_t alarm_store = alarm_bytes < kAlarmMapMax ? alarm_bytes : kAlarmMapMax;
  memcpy(this->alarm_map_, data + i, alarm_store);
  this->alarm_map_len_ = alarm_store;

  ESP_LOGD(TAG, "ID fases=%u mapa_medidores=%u mapa_alarmes=%u VA=%u", (unsigned) this->phases_,
           (unsigned) meter_bytes, (unsigned) alarm_bytes, (unsigned) this->nominal_va_value_);
  return true;
}

bool BcmXcp::decode_meter_(const uint8_t *bytes, uint8_t format, float *out) const {
  // XCP Rev C1 §3.5. Integers and IEEE-754 floats are LSB first.
  const uint32_t bits = (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8) | ((uint32_t) bytes[2] << 16) |
                        ((uint32_t) bytes[3] << 24);
  const int32_t raw = (int32_t) bits;
  float value;
  if (format == 0xF0 || format == 0xE2) {
    value = (float) raw;
  } else if ((format & 0xF0) == 0xF0) {
    const uint8_t fraction_bits = format & 0x0F;
    value = (float) raw / (float) (1u << fraction_bits);
  } else if (format <= 0x97) {
    memcpy(&value, &bits, sizeof(value));
  } else {
    return false;
  }
  if (!std::isfinite(value)) {
    return false;
  }
  *out = value;
  return true;
}

bool BcmXcp::meter_value_(uint8_t index, float *out) const {
  if (index >= this->meter_map_len_ || this->meter_format_[index] == 0) {
    return false;
  }
  size_t offset = 0;
  for (uint8_t i = 0; i < index; i++) {
    if (this->meter_format_[i] != 0) {
      offset += 4;
    }
  }
  if (offset + 4 > this->meter_len_) {
    return false;
  }
  return this->decode_meter_(this->meter_raw_ + offset, this->meter_format_[index], out);
}

void BcmXcp::publish_sensor_(sensor::Sensor *sensor, bool present, float value) {
  if (sensor == nullptr) {
    return;
  }
  if (!present) {
    sensor->publish_state(NAN);
    return;
  }
  sensor->publish_state(value);
}

void BcmXcp::publish_identity_() {
  if (this->model_text_ != nullptr) {
    this->model_text_->publish_state(this->model_);
  }
  if (this->firmware_text_ != nullptr) {
    this->firmware_text_->publish_state(this->firmware_);
  }
  if (this->link_text_ != nullptr) {
    char link[24];
    snprintf(link, sizeof(link), "%u 8N1", (unsigned) this->active_baud_);
    this->link_text_->publish_state(link);
  }
  this->publish_sensor_(this->nominal_va_, this->has_nominal_, (float) this->nominal_va_value_);
}

void BcmXcp::publish_down_() {
  if (this->status_text_ != nullptr) {
    this->status_text_->publish_state("sem comunicação");
  }
  if (this->alarms_text_ != nullptr) {
    this->alarms_text_->publish_state("sem comunicação");
  }
  this->publish_sensor_(this->input_voltage_, false, 0);
  this->publish_sensor_(this->output_voltage_, false, 0);
  this->publish_sensor_(this->load_percent_, false, 0);
  this->publish_sensor_(this->battery_charge_, false, 0);
  this->publish_sensor_(this->runtime_, false, 0);
}

const char *BcmXcp::status_phrase_(uint8_t overall) {
  // XCP Rev C1 §5.5.1 byte 1. Unknown codes use the high nibble, as the spec asks.
  switch (overall) {
    case 0xF0:
      return "na bateria";
    case 0xE0:
      return "sobrecarga na saída";
    case 0xD0:
      return "sobrecarga do retificador";
    case 0x90:
      return "inversor subindo";
    case 0x80:
      return "sincronizando com o bypass";
    case 0x70:
      return "retificador subindo";
    case 0x64:
      return "bypass de manutenção";
    case 0x63:
      return "em redução (buck)";
    case 0x62:
      return "em elevação (boost)";
    case 0x61:
      return "em elevação dupla";
    case 0x60:
      return "em bypass";
    case 0x51:
      return "modo de alta eficiência";
    case 0x50:
      return "normal";
    case 0x40:
      return "alimentando a carga";
    case 0x30:
      return "ligado";
    case 0x21:
      return "tomada aberta";
    case 0x20:
      return "disjuntor de saída aberto";
    case 0x11:
      return "falha de módulo";
    case 0x10:
      return "desligado";
    default:
      break;
  }
  switch (overall & 0xF0) {
    case 0xF0:
      return "na bateria";
    case 0xE0:
      return "sobrecarga na saída";
    case 0xD0:
      return "sobrecarga do retificador";
    case 0x90:
      return "inversor subindo";
    case 0x80:
      return "sincronizando com o bypass";
    case 0x70:
      return "retificador subindo";
    case 0x60:
      return "em bypass ou buck/boost";
    case 0x50:
      return "normal";
    case 0x40:
      return "alimentando a carga";
    case 0x30:
      return "ligado";
    case 0x20:
      return "saída aberta";
    case 0x10:
      return "desligado";
    default:
      return "estado desconhecido";
  }
}

const char *BcmXcp::alarm_name_(unsigned index) {
  // Names follow the public alarm numbers in bcmxcp.h / XCP Rev C1 §5.2.1.2.
  switch (index) {
    case 0:
      return "inversor CA alta";
    case 1:
      return "inversor CA baixa";
    case 2:
      return "inversor fora de frequência";
    case 6:
      return "entrada CA alta";
    case 7:
      return "entrada CA baixa";
    case 8:
      return "entrada fora de frequência";
    case 9:
      return "saída CA alta";
    case 10:
      return "saída CA baixa";
    case 11:
      return "saída fora de frequência";
    case 12:
      return "desligamento de emergência remoto";
    case 25:
      return "sobrecarga na saída";
    case 55:
      return "desligamento iminente";
    case 56:
      return "bateria baixa";
    case 57:
      return "falha da rede";
    case 58:
      return "curto na saída";
    case 59:
      return "rede ausente";
    case 149:
      return "bateria precisa de serviço";
    case 168:
      return "na bateria";
    case 169:
      return "em bypass";
    case 174:
      return "desligamento por bateria baixa";
    case 191:
      return "teste de bateria falhou";
    case 199:
      return "baterias desconectadas";
    case 206:
      return "desligamento automático pendente";
    case 239:
      return "UPS desligado";
    default:
      return nullptr;
  }
}

void BcmXcp::collect_alarms_(char *out, size_t out_len, bool *on_battery, bool *low_battery) const {
  if (out_len == 0) {
    return;
  }
  out[0] = '\0';
  if (this->alarm_map_len_ == 0) {
    snprintf(out, out_len, "mapa de alarmes ausente");
    return;
  }
  size_t used = 0;
  unsigned data_index = 0;
  bool any = false;
  for (uint8_t map_byte = 0; map_byte < this->alarm_map_len_; map_byte++) {
    for (uint8_t bit = 0; bit < 8; bit++) {
      if ((this->alarm_map_[map_byte] & (uint8_t) (1u << bit)) == 0) {
        continue;
      }
      if (data_index >= this->alarm_len_) {
        if (!any) {
          snprintf(out, out_len, "bloco de alarmes curto");
        }
        return;
      }
      const uint8_t level = this->alarm_raw_[data_index++];
      const unsigned alarm = (unsigned) map_byte * 8u + bit;
      if (level == 0) {
        continue;
      }
      if (alarm == kAlarmOnBattery) {
        *on_battery = true;
      }
      if (alarm == kAlarmBatteryLow) {
        *low_battery = true;
      }
      char piece[64];
      const char *name = alarm_name_(alarm);
      if (name != nullptr) {
        snprintf(piece, sizeof(piece), "%s [%u]", name, alarm);
      } else {
        snprintf(piece, sizeof(piece), "alarme %u", alarm);
      }
      const size_t piece_len = strlen(piece);
      if (used + piece_len + 2 >= out_len) {
        if (used + 4 < out_len) {
          memcpy(out + used, "...", 3);
          out[used + 3] = '\0';
        }
        return;
      }
      if (any) {
        out[used++] = ',';
        out[used++] = ' ';
      }
      memcpy(out + used, piece, piece_len);
      used += piece_len;
      out[used] = '\0';
      any = true;
    }
  }
  if (!any) {
    snprintf(out, out_len, "nenhum");
  }
}

void BcmXcp::publish_readings_() {
  if (this->payload_len_ < 1) {
    this->publish_down_();
    return;
  }
  const uint8_t overall = this->payload_[0];
  const bool topology_valid = this->payload_len_ >= 2;
  const uint8_t topology = topology_valid ? this->payload_[1] : 0;

  bool on_battery = (overall & 0xF0) == 0xF0;
  bool low_battery = topology_valid && (topology & 0x20) != 0;
  if (topology_valid && (topology & 0x08) != 0) {
    on_battery = true;
  }

  char alarms[220];
  this->collect_alarms_(alarms, sizeof(alarms), &on_battery, &low_battery);

  const bool output_open = (overall & 0xF0) == 0x10 || (overall & 0xF0) == 0x20;
  const bool online = !on_battery && !output_open;

  char status[80];
  snprintf(status, sizeof(status), "%s (0x%02X)", status_phrase_(overall), (unsigned) overall);
  if (this->status_text_ != nullptr) {
    this->status_text_->publish_state(status);
  }
  if (this->alarms_text_ != nullptr) {
    this->alarms_text_->publish_state(alarms);
  }
  if (this->online_ != nullptr) {
    this->online_->publish_state(online);
  }
  if (this->on_battery_ != nullptr) {
    this->on_battery_->publish_state(on_battery);
  }
  if (this->low_battery_ != nullptr) {
    this->low_battery_->publish_state(low_battery);
  }

  float value = 0;
  bool present = this->meter_value_(kMeterInputVoltsA, &value);
  if (!present && this->phases_ <= 1) {
    present = this->meter_value_(kMeterInputVoltsAb, &value);
  }
  this->publish_sensor_(this->input_voltage_, present, value);

  present = this->meter_value_(kMeterOutputVoltsA, &value);
  if (!present && this->phases_ <= 1) {
    present = this->meter_value_(kMeterOutputVoltsAb, &value);
  }
  this->publish_sensor_(this->output_voltage_, present, value);

  present = this->meter_value_(kMeterLoadPhaseA, &value);
  if (!present) {
    float va = 0;
    float rated = 0;
    if (this->meter_value_(kMeterOutputVa, &va) && this->meter_value_(kMeterOutputVaRated, &rated) && rated > 0.0f) {
      value = 100.0f * va / rated;
      present = true;
    }
  }
  if (present && (value < 0.0f || value >= 1000.0f)) {
    present = false;
  }
  this->publish_sensor_(this->load_percent_, present, value);

  present = this->meter_value_(kMeterBatteryCharge, &value);
  if (present && (value < 0.0f || value > 200.0f)) {
    present = false;
  }
  this->publish_sensor_(this->battery_charge_, present, value);

  present = this->meter_value_(kMeterRuntime, &value);
  if (present && value < 0.0f) {
    present = false;
  }
  this->publish_sensor_(this->runtime_, present, value);
}

uint8_t BcmXcp::action_code_(UpsAction action) {
  switch (action) {
    case UpsAction::OUTPUT_ON:
      return 0x89;
    case UpsAction::OUTPUT_OFF:
      return 0x8B;
    case UpsAction::OUTPUT_OFF_RETURN:
      return 0x8A;
    case UpsAction::BATTERY_TEST:
      return 0xB1;
    default:
      return 0;
  }
}

const char *BcmXcp::action_name_(uint8_t command) {
  switch (command) {
    case 0x89:
      return "ligar saída";
    case 0x8A:
      return "desligar e religar";
    case 0x8B:
      return "desligar saída";
    case 0xB1:
      return "teste de bateria";
    default:
      return "comando";
  }
}

const char *BcmXcp::ack_phrase_(uint8_t ack) {
  // XCP Rev C1 §4.4.1.
  switch (ack) {
    case 0x31:
      return "aceito";
    case 0x32:
      return "não implementado";
    case 0x33:
      return "ocupado";
    case 0x34:
      return "não reconhecido";
    case 0x35:
      return "parâmetro fora da faixa";
    case 0x36:
      return "parâmetro inválido";
    case 0x37:
      return "aceito com ajuste";
    default:
      return "resposta desconhecida";
  }
}

bool BcmXcp::action_allowed_(uint8_t command) const {
  if (this->command_list_known_) {
    return (this->command_bits_[command >> 3] & (uint8_t) (1u << (command & 7))) != 0;
  }
  return command == 0x89 || command == 0x8A || command == 0x8B || command == 0xB1;
}

void BcmXcp::set_shutdown_delay(uint16_t seconds) {
  if (seconds > 65534) {
    seconds = 65534;
  }
  this->shutdown_delay_ = seconds;
}

void BcmXcp::request_action(UpsAction action) {
  const uint8_t command = action_code_(action);
  if (!this->identified_ || this->is_failed()) {
    ESP_LOGW(TAG, "Ação %s recusada: UPS sem enlace", action_name_(command));
    return;
  }
  if (!this->action_allowed_(command)) {
    ESP_LOGW(TAG, "Ação %s recusada: o UPS não anunciou o comando 0x%02X", action_name_(command),
             (unsigned) command);
    return;
  }
  if (this->pending_action_ != UpsAction::NONE) {
    ESP_LOGW(TAG, "Ação %s recusada: outra ação está em curso", action_name_(command));
    return;
  }
  this->pending_action_ = action;
  ESP_LOGI(TAG, "Ação %s na fila", action_name_(command));
}

void BcmXcp::begin_action_() {
  this->action_in_flight_ = true;
  this->discard_rx_();
  uint8_t frame[7] = {0xAB, 0x04, 0xCF, 0x69, 0xE8, 0xD5, 0};
  frame[6] = checksum_(frame, 6);
  this->write_array(frame, sizeof(frame));
  this->flush();
  ESP_LOGD(TAG, "TX autorização da ação");
  this->arm_wait_(500, Phase::SEND_ACTION);
}

void BcmXcp::send_action_frame_() {
  uint8_t frame[8];
  size_t n = 0;
  frame[n++] = 0xAB;
  const size_t length_at = n++;
  const uint8_t command = action_code_(this->pending_action_);
  frame[n++] = command;
  if (command == 0x8A) {
    frame[n++] = (uint8_t) (this->shutdown_delay_ & 0xFF);
    frame[n++] = (uint8_t) ((this->shutdown_delay_ >> 8) & 0xFF);
    ESP_LOGI(TAG, "TX desligar e religar em %u s", (unsigned) this->shutdown_delay_);
  } else if (command == 0xB1) {
    // XCP Rev C1 §6.2.1 example, the same pair NUT sends: 10 s then 30 s.
    frame[n++] = 10;
    frame[n++] = 30;
    ESP_LOGI(TAG, "TX teste de bateria, 10 s e depois 30 s");
  } else {
    ESP_LOGI(TAG, "TX %s", action_name_(command));
  }
  frame[length_at] = (uint8_t) (n - 2);
  frame[n] = checksum_(frame, n);
  n++;
  this->command_ = command;
  this->expect_block_ = 0x09;
  this->discard_rx_();
  this->write_array(frame, n);
  this->flush();
  this->reset_parser_();
  this->phase_ = Phase::WAIT_FRAME;
  this->deadline_ = millis() + 2500;
  this->last_byte_ms_ = millis();
}

void BcmXcp::finish_action_() {
  const uint8_t ack = this->payload_len_ > 0 ? this->payload_[0] : 0;
  const uint8_t command = action_code_(this->pending_action_);
  if (ack == 0x31 || ack == 0x37) {
    ESP_LOGI(TAG, "Ação %s: %s", action_name_(command), ack_phrase_(ack));
  } else {
    ESP_LOGW(TAG, "Ação %s: %s (0x%02X)", action_name_(command), ack_phrase_(ack), (unsigned) ack);
  }
  this->action_in_flight_ = false;
  this->pending_action_ = UpsAction::NONE;
  this->phase_ = Phase::IDLE;
}

void BcmXcp::store_command_list_() {
  memset(this->command_bits_, 0, sizeof(this->command_bits_));
  this->command_list_known_ = false;
  if (this->payload_len_ < 2) {
    ESP_LOGW(TAG, "Lista de comandos curta");
    return;
  }
  const uint8_t count = this->payload_[0];
  const uint8_t entry = this->payload_[1];
  if (entry != 1 || (size_t) count + 2 > this->payload_len_) {
    ESP_LOGW(TAG, "Lista de comandos inesperada (n=%u, passo=%u, bytes=%u)", (unsigned) count, (unsigned) entry,
             (unsigned) this->payload_len_);
    return;
  }
  for (uint8_t i = 0; i < count; i++) {
    const uint8_t command = this->payload_[2 + i];
    this->command_bits_[command >> 3] |= (uint8_t) (1u << (command & 7));
  }
  this->command_list_known_ = true;
  ESP_LOGI(TAG, "Lista de comandos: %u entradas", (unsigned) count);
  this->log_command_list_();
}

void BcmXcp::log_command_list_() const {
  for (unsigned command = 0x80; command < 256; command++) {
    if ((this->command_bits_[command >> 3] & (uint8_t) (1u << (command & 7))) == 0) {
      continue;
    }
    if (command == 0xA0 || command == 0xA1 || command == 0xCF) {
      continue;
    }
    const bool exposed = command == 0x89 || command == 0x8A || command == 0x8B || command == 0xB1;
    if (exposed) {
      ESP_LOGI(TAG, "Comando 0x%02X anunciado: %s", command, action_name_((uint8_t) command));
    } else {
      ESP_LOGI(TAG, "Comando 0x%02X anunciado, sem ação neste firmware", command);
    }
  }
}

void BcmXcpSwitch::setup() { this->restore(); }

void BcmXcpSwitch::write_state(bool state) {
  if (state && this->parent_ != nullptr && this->action_ != UpsAction::NONE) {
    this->parent_->request_action(this->action_);
    this->publish_state(true);
  }
  this->publish_state(false);
}

void BcmXcpDelayNumber::setup() { this->publish_state(120); }

void BcmXcpDelayNumber::control(float value) {
  uint16_t seconds = 0;
  if (value > 0.0f) {
    seconds = value > 65534.0f ? (uint16_t) 65534 : (uint16_t) value;
  }
  if (this->parent_ != nullptr) {
    this->parent_->set_shutdown_delay(seconds);
  }
  this->publish_state(seconds);
}

}  // namespace bcmxcp
}  // namespace esphome
