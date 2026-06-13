#include "sensors.h"
#include "config.h"
#include "pump.h"

#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

static OneWire oneWire(PIN_ONEWIRE);
static DallasTemperature ds_sensors(&oneWire);
static unsigned long boot_time_ms = 0;

void sensors_init() {
    ds_sensors.begin();

    pinMode(PIN_MOISTURE_1, INPUT);
    pinMode(PIN_MOISTURE_2, INPUT);
    pinMode(PIN_MQ4, INPUT);
    pinMode(PIN_MQ135, INPUT);

    if (PH_SENSOR_ENABLED) {
        pinMode(PIN_PH, INPUT);
    }

    boot_time_ms = millis();

    Serial.print("sensors_init: found ");
    Serial.print(ds_sensors.getDeviceCount());
    Serial.println(" DS18B20 device(s)");
}

static float map_moisture(int adc) {
    float pct = (float)(MOISTURE_ADC_DRY - adc) * 100.0f /
                (float)(MOISTURE_ADC_DRY - MOISTURE_ADC_WET);
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;
    return pct;
}

SensorData sensors_read() {
    SensorData data;

    // DS18B20 temperatures
    ds_sensors.requestTemperatures();
    float t0 = ds_sensors.getTempCByIndex(0);
    float t1 = ds_sensors.getTempCByIndex(1);

    bool t0_ok = (t0 != DEVICE_DISCONNECTED_C) && !isnan(t0);
    bool t1_ok = (t1 != DEVICE_DISCONNECTED_C) && !isnan(t1);

    if (t0_ok && t1_ok) {
        data.temperature = (t0 + t1) / 2.0f;
    } else if (t0_ok) {
        data.temperature = t0;
    } else if (t1_ok) {
        data.temperature = t1;
    } else {
        data.temperature = NAN;
    }

    // Moisture
    int m1 = analogRead(PIN_MOISTURE_1);
    int m2 = analogRead(PIN_MOISTURE_2);
    float h1 = map_moisture(m1);
    float h2 = map_moisture(m2);
    data.humidity = (h1 + h2) / 2.0f;

    // MQ sensors
    data.mq_valid = (millis() - boot_time_ms) > MQ_WARMUP_MS;
    if (data.mq_valid) {
        int adc_mq4 = analogRead(PIN_MQ4);
        int adc_mq135 = analogRead(PIN_MQ135);
        data.mq4_ppm   = ((float)adc_mq4   / 4095.0f) * 1000.0f;
        data.mq135_aqi = ((float)adc_mq135 / 4095.0f) * 500.0f;
    } else {
        data.mq4_ppm = 0.0f;
        data.mq135_aqi = 0.0f;
    }

    // pH
    if (PH_SENSOR_ENABLED) {
        int adc_ph = analogRead(PIN_PH);
        data.ph = ((float)adc_ph / 4095.0f) * 14.0f;
        data.ph_valid = true;
    } else {
        data.ph = 0.0f;
        data.ph_valid = false;
    }

    data.pump_active = pump_is_active();

    return data;
}
