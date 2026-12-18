#include "sim_mocks.h"

#include "battery.h"
#include "bsec_integration.h"
#include "display.h"
#include "network_sync.h"
#include "stock_monitor.h"
#include "time_manager.h"
#include "weather.h"
#include "wifi_connect.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int64_t s_sim_time_us = 1000000LL;
static int64_t s_bsec_ts = 1000000LL;
static int64_t s_stock_ts = 1000000LL;
static int64_t s_weather_ts = 1000000LL;

static char s_sym1[16] = "QCOM";
static char s_sym2[16] = "VOO";
static stock_values_t s_stocks;
static bool s_stock_sync_pending = false;
static int64_t s_stock_sync_done_us = 0;

static char s_city[64] = "Tel Aviv";
static char s_pending_city[64] = "";
static char s_lat[16] = "32.0853";
static char s_lon[16] = "34.7818";
static weather_data_t s_weather;
static bool s_weather_sync_pending = false;
static int64_t s_weather_sync_done_us = 0;
static int s_city_lookup_result = 0;

static bool s_wifi_connected = true;
static wifi_scan_state_t s_scan_state = WIFI_SCAN_IDLE;
static int64_t s_scan_done_us = 0;
static wifi_connection_state_t s_conn_state = WIFI_CONNECTION_IDLE;
static int64_t s_conn_done_us = 0;

static uint8_t s_brightness = DISPLAY_BACKLIGHT_DEFAULT;
static uint64_t s_runtime_base_s = 4ULL * 3600ULL + 18ULL * 60ULL + 32ULL;
static uint64_t s_prev_runtime_s = 90ULL * 3600ULL + 50ULL * 60ULL + 12ULL;

static void fill_quote_for_symbol(const char *sym, stock_data_t *out) {
  char upper[16] = {0};
  for (size_t i = 0; i < sizeof(upper) - 1 && sym[i]; ++i) {
    upper[i] = (char)toupper((unsigned char)sym[i]);
  }
  memset(out, 0, sizeof(*out));
  if (strcmp(upper, "QCOM") == 0) {
    out->current_price = 168.42f;
    out->percent_change = 1.85f;
    out->previous_close = 165.36f;
    out->high_price = 169.90f;
    out->low_price = 165.10f;
  } else if (strcmp(upper, "VOO") == 0) {
    out->current_price = 542.80f;
    out->percent_change = 0.74f;
    out->previous_close = 538.81f;
    out->high_price = 543.50f;
    out->low_price = 539.20f;
  } else if (strcmp(upper, "NVDA") == 0) {
    out->current_price = 142.65f;
    out->percent_change = 2.34f;
    out->previous_close = 139.39f;
    out->high_price = 143.80f;
    out->low_price = 138.95f;
  } else if (strcmp(upper, "MSFT") == 0) {
    out->current_price = 438.20f;
    out->percent_change = 1.12f;
    out->previous_close = 433.35f;
    out->high_price = 440.10f;
    out->low_price = 432.80f;
  } else {
    out->current_price = 214.50f;
    out->percent_change = 1.46f;
    out->previous_close = 211.41f;
    out->high_price = 216.10f;
    out->low_price = 210.90f;
  }
  out->timestamp = s_sim_time_us;
}

static void fill_tel_aviv_weather(weather_data_t *w) {
  memset(w, 0, sizeof(*w));
  w->current_temp = 23.0f;
  w->current_humidity = 56;
  w->current_weather_code = 0;
  w->current_wind_speed = 14.0f;
  w->current_wind_direction = 290;
  w->current_precipitation = 0.0f;

  const char *dates[5] = {
      "2026-12-18", "2026-12-19", "2026-12-20", "2026-12-21", "2026-12-22"};
  const float highs[5] = {23.0f, 22.0f, 24.0f, 21.0f, 23.0f};
  const float lows[5] = {14.0f, 14.0f, 15.0f, 13.0f, 14.0f};
  const int codes[5] = {0, 2, 1, 3, 0};
  const float precips[5] = {0.0f, 0.0f, 0.0f, 0.4f, 0.0f};
  const float uvs[5] = {5.0f, 4.0f, 5.0f, 3.0f, 5.0f};
  const float winds[5] = {14.0f, 16.0f, 12.0f, 18.0f, 11.0f};
  const int dirs[5] = {270, 315, 225, 270, 315};
  const int hums[5] = {56, 60, 54, 64, 55};
  const float means[5] = {21.0f, 20.0f, 22.0f, 19.0f, 21.0f};
  const char *rises[5] = {"2026-12-18T06:34", "2026-12-19T06:35",
                          "2026-12-20T06:35", "2026-12-21T06:36",
                          "2026-12-22T06:36"};
  const char *sets[5] = {"2026-12-18T16:40", "2026-12-19T16:40",
                         "2026-12-20T16:41", "2026-12-21T16:41",
                         "2026-12-22T16:42"};

  for (int i = 0; i < 5; ++i) {
    snprintf(w->daily[i].date, sizeof(w->daily[i].date), "%s", dates[i]);
    w->daily[i].temp_max = highs[i];
    w->daily[i].temp_min = lows[i];
    w->daily[i].weather_code = codes[i];
    w->daily[i].precipitation_sum = precips[i];
    w->daily[i].uv_index_max = uvs[i];
    w->daily[i].wind_speed_max = winds[i];
    w->daily[i].wind_direction_dominant = dirs[i];
    w->daily[i].humidity_mean = hums[i];
    w->daily[i].apparent_temperature_mean = means[i];
    snprintf(w->daily[i].sunrise, sizeof(w->daily[i].sunrise), "%s", rises[i]);
    snprintf(w->daily[i].sunset, sizeof(w->daily[i].sunset), "%s", sets[i]);
  }
}

static void fill_london_weather(weather_data_t *w) {
  memset(w, 0, sizeof(*w));
  w->current_temp = 9.0f;
  w->current_humidity = 81;
  w->current_weather_code = 61;
  w->current_wind_speed = 22.0f;
  w->current_wind_direction = 240;
  w->current_precipitation = 2.4f;

  const char *dates[5] = {
      "2026-12-18", "2026-12-19", "2026-12-20", "2026-12-21", "2026-12-22"};
  const float highs[5] = {10.0f, 9.0f, 11.0f, 8.0f, 10.0f};
  const float lows[5] = {5.0f, 4.0f, 6.0f, 3.0f, 5.0f};
  const int codes[5] = {61, 3, 61, 2, 3};
  const float precips[5] = {3.2f, 0.8f, 4.5f, 0.2f, 1.0f};
  const float uvs[5] = {1.0f, 1.0f, 1.0f, 2.0f, 1.0f};
  const float winds[5] = {22.0f, 19.0f, 26.0f, 15.0f, 18.0f};
  const int dirs[5] = {225, 270, 225, 315, 270};
  const int hums[5] = {82, 78, 86, 74, 80};
  const float means[5] = {7.0f, 6.0f, 8.0f, 5.0f, 7.0f};
  const char *rises[5] = {"2026-12-18T08:02", "2026-12-19T08:03",
                          "2026-12-20T08:03", "2026-12-21T08:04",
                          "2026-12-22T08:04"};
  const char *sets[5] = {"2026-12-18T15:52", "2026-12-19T15:53",
                         "2026-12-20T15:53", "2026-12-21T15:54",
                         "2026-12-22T15:54"};

  for (int i = 0; i < 5; ++i) {
    snprintf(w->daily[i].date, sizeof(w->daily[i].date), "%s", dates[i]);
    w->daily[i].temp_max = highs[i];
    w->daily[i].temp_min = lows[i];
    w->daily[i].weather_code = codes[i];
    w->daily[i].precipitation_sum = precips[i];
    w->daily[i].uv_index_max = uvs[i];
    w->daily[i].wind_speed_max = winds[i];
    w->daily[i].wind_direction_dominant = dirs[i];
    w->daily[i].humidity_mean = hums[i];
    w->daily[i].apparent_temperature_mean = means[i];
    snprintf(w->daily[i].sunrise, sizeof(w->daily[i].sunrise), "%s", rises[i]);
    snprintf(w->daily[i].sunset, sizeof(w->daily[i].sunset), "%s", sets[i]);
  }
}

void sim_mocks_reset(void) {
  s_sim_time_us = 1000000LL;
  s_bsec_ts = 1000000LL;
  s_stock_ts = 1000000LL;
  s_weather_ts = 1000000LL;

  snprintf(s_sym1, sizeof(s_sym1), "QCOM");
  snprintf(s_sym2, sizeof(s_sym2), "VOO");
  fill_quote_for_symbol(s_sym1, &s_stocks.stock_1);
  fill_quote_for_symbol(s_sym2, &s_stocks.stock_2);
  s_stocks.last_update_time_us = s_stock_ts;
  s_stock_sync_pending = false;
  s_stock_sync_done_us = 0;

  snprintf(s_city, sizeof(s_city), "Tel Aviv");
  s_pending_city[0] = '\0';
  snprintf(s_lat, sizeof(s_lat), "32.0853");
  snprintf(s_lon, sizeof(s_lon), "34.7818");
  fill_tel_aviv_weather(&s_weather);
  s_weather_sync_pending = false;
  s_weather_sync_done_us = 0;
  s_city_lookup_result = 0;

  s_wifi_connected = true;
  s_scan_state = WIFI_SCAN_IDLE;
  s_scan_done_us = 0;
  s_conn_state = WIFI_CONNECTION_IDLE;
  s_conn_done_us = 0;
  s_brightness = DISPLAY_BACKLIGHT_DEFAULT;
}

void sim_mocks_set_time_us(int64_t time_us) { s_sim_time_us = time_us; }

int64_t sim_mocks_get_time_us(void) { return s_sim_time_us; }

void sim_mocks_set_wifi_connected(bool connected) {
  s_wifi_connected = connected;
}

uint8_t sim_mocks_get_brightness(void) { return s_brightness; }

void sim_mocks_tick(void) {
  if (s_scan_state == WIFI_SCANNING && s_sim_time_us >= s_scan_done_us) {
    s_scan_state = WIFI_SCAN_COMPLETED;
  }
  if (s_conn_state == WIFI_CONNECTION_CONNECTING &&
      s_sim_time_us >= s_conn_done_us) {
    s_conn_state = WIFI_CONNECTION_CONNECTED;
    s_wifi_connected = true;
  }
  if (s_stock_sync_pending && s_sim_time_us >= s_stock_sync_done_us) {
    s_stock_sync_pending = false;
    fill_quote_for_symbol(s_sym1, &s_stocks.stock_1);
    fill_quote_for_symbol(s_sym2, &s_stocks.stock_2);
    s_stock_ts = s_sim_time_us;
    s_stocks.last_update_time_us = s_stock_ts;
  }
  if (s_weather_sync_pending && s_sim_time_us >= s_weather_sync_done_us) {
    s_weather_sync_pending = false;
    snprintf(s_city, sizeof(s_city), "%s", s_pending_city);
    if (strcasecmp(s_city, "Tel Aviv") == 0) {
      snprintf(s_lat, sizeof(s_lat), "32.0853");
      snprintf(s_lon, sizeof(s_lon), "34.7818");
      fill_tel_aviv_weather(&s_weather);
    } else {
      snprintf(s_lat, sizeof(s_lat), "51.5074");
      snprintf(s_lon, sizeof(s_lon), "-0.1278");
      fill_london_weather(&s_weather);
    }
    s_city_lookup_result = 1;
    s_weather_ts = s_sim_time_us;
  }
}

int64_t esp_timer_get_time(void) { return s_sim_time_us; }

/* --- BSEC --- */
int64_t bsec_get_last_updated_time(void) { return s_bsec_ts; }

esp_err_t bsec_get_latest_values(bsec_values_t *out_values, bool *is_updated) {
  if (!out_values) return ESP_ERR_INVALID_ARG;
  memset(out_values, 0, sizeof(*out_values));
  out_values->timestamp = s_bsec_ts;
  out_values->iaq = 28.0f;
  out_values->iaq_accuracy = 3;
  out_values->static_iaq = 28.0f;
  out_values->co2_equivalent = 550.0f;
  out_values->breath_voc_equivalent = 0.5f;
  out_values->raw_temperature = 26.0f;
  out_values->raw_pressure = 101200.0f;
  out_values->raw_humidity = 45.0f;
  out_values->comp_temperature = 24.5f;
  out_values->comp_humidity = 47.0f;
  out_values->gas_percentage = 6.2f;
  out_values->stabilization_status = true;
  out_values->run_in_status = true;
  if (is_updated) *is_updated = true;
  return ESP_OK;
}

/* --- Battery & Display --- */
esp_err_t battery_read(int *voltage_mv, int *percent) {
  if (voltage_mv) *voltage_mv = 3970;
  if (percent) *percent = 82;
  return ESP_OK;
}

esp_err_t battery_runtime_update(uint64_t *current_seconds,
                                 uint64_t *previous_seconds,
                                 bool *charger_connected) {
  uint64_t elapsed_s =
      s_sim_time_us > 1000000LL ? (uint64_t)(s_sim_time_us - 1000000LL) / 1000000ULL : 0ULL;
  if (current_seconds) *current_seconds = s_runtime_base_s + elapsed_s;
  if (previous_seconds) *previous_seconds = s_prev_runtime_s;
  if (charger_connected) *charger_connected = false;
  return ESP_OK;
}

void display_set_brightness(uint8_t percent) {
  s_brightness = percent > 100 ? 100 : percent;
}

/* --- Time Manager --- */
bool time_manager_has_valid_time(void) { return true; }

void time_manager_get_time(char *buf, size_t buf_len, bool is_24h) {
  (void)is_24h;
  snprintf(buf, buf_len, "17:34");
}

void time_manager_get_date(char *buf, size_t buf_len) {
  snprintf(buf, buf_len, "18/12/26");
}

/* --- Stock Monitor --- */
bool stock_monitor_is_market_open(time_t utc_epoch) {
  (void)utc_epoch;
  return true;
}

int64_t stock_get_last_updated_time(void) { return s_stock_ts; }

esp_err_t stock_get_latest_values(stock_values_t *out_values, bool *is_updated) {
  if (!out_values) return ESP_ERR_INVALID_ARG;
  *out_values = s_stocks;
  if (is_updated) *is_updated = true;
  return ESP_OK;
}

esp_err_t stock_get_symbol(int slot, char *out_symbol, size_t len) {
  if (!out_symbol || len == 0) return ESP_ERR_INVALID_ARG;
  const char *src = (slot == 1) ? s_sym1 : s_sym2;
  snprintf(out_symbol, len, "%s", src);
  return ESP_OK;
}

esp_err_t stock_set_symbol(int slot, const char *symbol) {
  if (!symbol || !symbol[0]) return ESP_ERR_INVALID_ARG;
  char *dst = (slot == 1) ? s_sym1 : s_sym2;
  size_t i = 0;
  for (; i < 15 && symbol[i]; ++i) {
    dst[i] = (char)toupper((unsigned char)symbol[i]);
  }
  dst[i] = '\0';
  return ESP_OK;
}

/* --- Weather --- */
int64_t weather_get_last_updated_time(void) { return s_weather_ts; }

esp_err_t weather_get_latest_values(weather_data_t *out_data, bool *is_updated) {
  if (!out_data) return ESP_ERR_INVALID_ARG;
  *out_data = s_weather;
  if (is_updated) *is_updated = true;
  return ESP_OK;
}

esp_err_t weather_get_city(char *city_out, size_t len) {
  if (!city_out || len == 0) return ESP_ERR_INVALID_ARG;
  snprintf(city_out, len, "%s", s_city);
  return ESP_OK;
}

esp_err_t weather_get_location(char *lat_out, size_t lat_len, char *lon_out,
                               size_t lon_len) {
  if (lat_out && lat_len > 0) snprintf(lat_out, lat_len, "%s", s_lat);
  if (lon_out && lon_len > 0) snprintf(lon_out, lon_len, "%s", s_lon);
  return ESP_OK;
}

esp_err_t weather_set_city(const char *city) {
  if (!city || !city[0]) return ESP_ERR_INVALID_ARG;
  snprintf(s_pending_city, sizeof(s_pending_city), "%s", city);
  return ESP_OK;
}

int weather_get_city_lookup_result(void) {
  int res = s_city_lookup_result;
  s_city_lookup_result = 0;
  return res;
}

/* --- Network Sync --- */
void network_sync_request(uint32_t work) {
  if (work & NETWORK_SYNC_STOCKS) {
    s_stock_sync_pending = true;
    s_stock_sync_done_us = s_sim_time_us + 700000LL;
  }
  if (work & NETWORK_SYNC_WEATHER) {
    s_weather_sync_pending = true;
    s_weather_sync_done_us = s_sim_time_us + 750000LL;
  }
}

/* --- Wi-Fi Connect --- */
bool wifi_is_connected(void) { return s_wifi_connected; }

esp_err_t wifi_power_acquire(wifi_power_owner_t owner) {
  (void)owner;
  return ESP_OK;
}

void wifi_power_release(wifi_power_owner_t owner) { (void)owner; }

bool wifi_has_saved_credentials(const char *ssid) {
  return ssid && strcmp(ssid, "HomeWiFi_5G") == 0;
}

esp_err_t wifi_load_credentials(const char *ssid, char *out_password,
                                size_t len) {
  if (wifi_has_saved_credentials(ssid)) {
    snprintf(out_password, len, "savedpass");
    return ESP_OK;
  }
  return ESP_ERR_NVS_NOT_FOUND;
}

esp_err_t wifi_start_scan(void) {
  s_scan_state = WIFI_SCANNING;
  s_scan_done_us = s_sim_time_us + 1100000LL;
  return ESP_OK;
}

wifi_scan_state_t wifi_get_scan_state(void) { return s_scan_state; }

esp_err_t wifi_get_scan_results(char **out_networks) {
  if (!out_networks || s_scan_state != WIFI_SCAN_COMPLETED) return ESP_FAIL;
  *out_networks = strdup("HomeWiFi_5G\nGuestNet\nOffice_IoT");
  s_scan_state = WIFI_SCAN_IDLE;
  return *out_networks ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t wifi_connect_to_ap(const char *ssid, const char *password) {
  (void)ssid;
  (void)password;
  s_conn_state = WIFI_CONNECTION_CONNECTING;
  s_conn_done_us = s_sim_time_us + 900000LL;
  return ESP_OK;
}

wifi_connection_state_t wifi_get_connection_state(void) {
  return s_conn_state;
}
