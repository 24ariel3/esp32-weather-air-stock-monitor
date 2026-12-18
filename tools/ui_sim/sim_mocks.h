#pragma once

#include <stdbool.h>
#include <stdint.h>

void sim_mocks_reset(void);
void sim_mocks_set_time_us(int64_t time_us);
int64_t sim_mocks_get_time_us(void);
void sim_mocks_tick(void);
void sim_mocks_set_wifi_connected(bool connected);
uint8_t sim_mocks_get_brightness(void);
