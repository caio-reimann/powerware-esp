#include "zigbee_search.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace esphome {
namespace zigbee_search {

static const char *const TAG = "zigbee_search";

void ZigbeeSearch::loop() {
  if (this->ended_ || this->parent_ == nullptr || !this->parent_->is_started() || this->parent_->is_joined())
    return;
  if (!esp_zigbee_lock_acquire(0))
    return;
  const bool factory_new = ezb_bdb_is_factory_new();
  const bool busy = ezb_bdb_get_commissioning_status() == EZB_BDB_STATUS_IN_PROGRESS;
  esp_zigbee_lock_release();
  if (!factory_new)
    return;

  const uint32_t now = millis();
  if (!this->searching_) {
    this->searching_ = true;
    this->ended_ = false;
    this->window_start_ = now;
    this->next_try_ = now;
    ESP_LOGI(TAG, "Searching for a Zigbee network for %u s", (unsigned) (this->duration_ms_ / 1000));
  }
  if (now - this->window_start_ >= this->duration_ms_) {
    this->ended_ = true;
    ESP_LOGI(TAG, "Zigbee search ended. The next attempt is in about 10 min. Press RESET to search now.");
    return;
  }
  if (busy || now < this->next_try_)
    return;

  this->next_try_ = now + 1000;
  if (!esp_zigbee_lock_acquire(10 / portTICK_PERIOD_MS))
    return;
  if (ezb_bdb_get_commissioning_status() != EZB_BDB_STATUS_IN_PROGRESS)
    ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_NETWORK_STEERING);
  esp_zigbee_lock_release();
}

}  // namespace zigbee_search
}  // namespace esphome
