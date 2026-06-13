#pragma once

#include <Arduino.h>

struct SensorData {
    float temperature;
    float humidity;
    float mq4_ppm;
    float mq135_aqi;
    bool  ph_valid;
    float ph;
    bool  mq_valid;
    bool  pump_active;
};

void sensors_init();
SensorData sensors_read();
