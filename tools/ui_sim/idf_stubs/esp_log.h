#pragma once

static inline void sim_esp_log_noop(const char *tag, const char *fmt, ...) {
  (void)tag;
  (void)fmt;
}

#define ESP_LOGE(tag, fmt, ...) do { if (0) sim_esp_log_noop(tag, fmt, ##__VA_ARGS__); } while (0)
#define ESP_LOGW(tag, fmt, ...) do { if (0) sim_esp_log_noop(tag, fmt, ##__VA_ARGS__); } while (0)
#define ESP_LOGI(tag, fmt, ...) do { if (0) sim_esp_log_noop(tag, fmt, ##__VA_ARGS__); } while (0)
#define ESP_LOGD(tag, fmt, ...) do { if (0) sim_esp_log_noop(tag, fmt, ##__VA_ARGS__); } while (0)
#define ESP_LOGV(tag, fmt, ...) do { if (0) sim_esp_log_noop(tag, fmt, ##__VA_ARGS__); } while (0)
