#pragma once

#include <Arduino.h>
#include "sensors.h"

void mqtt_init(void (*cmd_callback)(String command, int duration_seconds));
void mqtt_publish(SensorData data);
void mqtt_loop();
String mqtt_get_timestamp();
