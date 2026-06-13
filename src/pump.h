#pragma once

#include <Arduino.h>

void pump_init();
void pump_on(int duration_ms);
void pump_off();
bool pump_is_active();
void pump_loop();
void pump_auto_check(float humidity);
