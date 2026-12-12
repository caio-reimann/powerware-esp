#pragma once

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/number/number.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"

#include <cstddef>
#include <cstdint>

namespace esphome {
namespace bcmxcp {

// Actions the 9120 serial link can be asked to perform. XCP Rev C1 §6.1.4,
// §6.1.1 and §6.2.1. Each one is sent only after the standard auth block.
enum UpsAction : uint8_t {
  NONE = 0,
  OUTPUT_ON = 1,
  OUTPUT_OFF = 2,
  OUTPUT_OFF_RETURN = 3,
  BATTERY_TEST = 4,
};

// Eaton/Powerware XCP (the BCM/XCP dialect spoken by the NUT bcmxcp driver).
class BcmXcp : public PollingComponent, public uart::UARTDevice {
 public:
  void setup() override;
  void loop() override;
  void update() override;
  void dump_config() override;

  void set_input_voltage_sensor(sensor::Sensor *s) { this->input_voltage_ = s; }
  void set_output_voltage_sensor(sensor::Sensor *s) { this->output_voltage_ = s; }
  void set_load_percent_sensor(sensor::Sensor *s) { this->load_percent_ = s; }
  void set_battery_charge_sensor(sensor::Sensor *s) { this->battery_charge_ = s; }
  void set_runtime_sensor(sensor::Sensor *s) { this->runtime_ = s; }
  void set_nominal_va_sensor(sensor::Sensor *s) { this->nominal_va_ = s; }

  void set_model_text(text_sensor::TextSensor *s) { this->model_text_ = s; }
  void set_firmware_text(text_sensor::TextSensor *s) { this->firmware_text_ = s; }
  void set_status_text(text_sensor::TextSensor *s) { this->status_text_ = s; }
  void set_alarms_text(text_sensor::TextSensor *s) { this->alarms_text_ = s; }
  void set_link_text(text_sensor::TextSensor *s) { this->link_text_ = s; }

  void set_online_binary(binary_sensor::BinarySensor *s) { this->online_ = s; }
  void set_on_battery_binary(binary_sensor::BinarySensor *s) { this->on_battery_ = s; }
  void set_low_battery_binary(binary_sensor::BinarySensor *s) { this->low_battery_ = s; }

  void request_action(UpsAction action);
  void set_shutdown_delay(uint16_t seconds);

 protected:
  enum class Phase : uint8_t {
    IDLE = 0,
    WAIT,
    SET_BAUD,
    SEND_BACKOUT,
    SEND_AUTH,
    SEND_CMD,
    SEND_ACTION,
    WAIT_FRAME,
  };

  static constexpr uint8_t kMeterMapMax = 136;
  static constexpr uint8_t kAlarmMapMax = 48;
  static constexpr size_t kPayloadMax = 560;
  static constexpr size_t kFrameMax = 130;
  static constexpr uint8_t kMaxAttempts = 2;

  bool uart_is_8n1_() const;
  void begin_hunt_();
  void do_set_baud_();
  void do_backout_();
  void do_auth_();
  void send_current_();
  void begin_action_();
  void send_action_frame_();
  void finish_action_();
  void store_command_list_();
  void log_command_list_() const;
  bool action_allowed_(uint8_t command) const;
  static uint8_t action_code_(UpsAction action);
  static const char *action_name_(uint8_t command);
  static const char *ack_phrase_(uint8_t ack);
  void arm_wait_(uint32_t ms, Phase next);
  void on_wait_done_();
  void read_frame_(uint32_t now);
  bool push_byte_(uint8_t byte);
  void on_frame_();
  void fail_attempt_(const char *why);
  void next_baud_();
  void on_poll_failed_();
  void reset_parser_();
  void discard_rx_();

  bool parse_id_(const uint8_t *data, size_t len);
  bool meter_value_(uint8_t index, float *out) const;
  bool decode_meter_(const uint8_t *bytes, uint8_t format, float *out) const;
  void publish_identity_();
  void publish_readings_();
  void publish_down_();
  void publish_sensor_(sensor::Sensor *sensor, bool present, float value);
  void collect_alarms_(char *out, size_t out_len, bool *on_battery, bool *low_battery) const;

  static uint8_t checksum_(const uint8_t *data, size_t len);
  static const char *status_phrase_(uint8_t overall);
  static const char *alarm_name_(unsigned index);

  Phase phase_{Phase::IDLE};
  Phase after_wait_{Phase::IDLE};
  bool hunt_{false};
  bool identified_{false};
  bool command_list_known_{false};
  bool action_in_flight_{false};
  bool frame_done_{false};
  bool saw_block_{false};
  bool has_nominal_{false};

  uint8_t baud_index_{0};
  uint8_t attempt_{0};
  uint8_t fail_count_{0};
  uint8_t command_{0};
  uint8_t expect_block_{0};
  uint8_t expected_seq_{1};
  uint8_t frame_block_{0};
  uint8_t phases_{0};
  uint8_t meter_map_len_{0};
  uint8_t alarm_map_len_{0};
  uint8_t meter_format_[kMeterMapMax]{};
  uint8_t alarm_map_[kAlarmMapMax]{};
  uint8_t command_bits_[32]{};

  uint32_t active_baud_{0};
  uint32_t nominal_va_value_{0};
  uint16_t shutdown_delay_{120};
  UpsAction pending_action_{UpsAction::NONE};
  uint32_t deadline_{0};
  uint32_t last_byte_ms_{0};

  uint8_t frame_[kFrameMax]{};
  size_t frame_pos_{0};
  uint8_t payload_[kPayloadMax]{};
  size_t payload_len_{0};
  uint8_t meter_raw_[kPayloadMax]{};
  size_t meter_len_{0};
  uint8_t alarm_raw_[kPayloadMax]{};
  size_t alarm_len_{0};

  char model_[64]{};
  char firmware_[80]{};

  sensor::Sensor *input_voltage_{nullptr};
  sensor::Sensor *output_voltage_{nullptr};
  sensor::Sensor *load_percent_{nullptr};
  sensor::Sensor *battery_charge_{nullptr};
  sensor::Sensor *runtime_{nullptr};
  sensor::Sensor *nominal_va_{nullptr};

  text_sensor::TextSensor *model_text_{nullptr};
  text_sensor::TextSensor *firmware_text_{nullptr};
  text_sensor::TextSensor *status_text_{nullptr};
  text_sensor::TextSensor *alarms_text_{nullptr};
  text_sensor::TextSensor *link_text_{nullptr};

  binary_sensor::BinarySensor *online_{nullptr};
  binary_sensor::BinarySensor *on_battery_{nullptr};
  binary_sensor::BinarySensor *low_battery_{nullptr};
};

class BcmXcpSwitch : public switch_::Switch, public Component {
 public:
  void set_parent(BcmXcp *parent) { this->parent_ = parent; }
  void set_action(UpsAction action) { this->action_ = action; }

  void setup() override;

 protected:
  void write_state(bool state) override;

  BcmXcp *parent_{nullptr};
  UpsAction action_{UpsAction::NONE};
};

class BcmXcpDelayNumber : public number::Number, public Component {
 public:
  void set_parent(BcmXcp *parent) { this->parent_ = parent; }

  void setup() override;

 protected:
  void control(float value) override;

  BcmXcp *parent_{nullptr};
};

}  // namespace bcmxcp
}  // namespace esphome
