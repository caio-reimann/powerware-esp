#pragma once

#include "esphome/components/zigbee/zigbee_esp32.h"
#include "esphome/core/component.h"

namespace esphome {
namespace zigbee_search {

// Keeps network steering going for a fixed window. ESPHome itself retries
// about ten times, one second apart, and then waits 10 minutes.
class ZigbeeSearch : public Component {
 public:
  void loop() override;

  void set_parent(zigbee::ZigbeeComponent *parent) { this->parent_ = parent; }
  void set_duration(uint32_t duration_ms) { this->duration_ms_ = duration_ms; }

 protected:
  zigbee::ZigbeeComponent *parent_{nullptr};
  uint32_t duration_ms_{30000};
  uint32_t window_start_{0};
  uint32_t next_try_{0};
  bool searching_{false};
  bool ended_{false};
};

}  // namespace zigbee_search
}  // namespace esphome
