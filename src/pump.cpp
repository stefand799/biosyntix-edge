#include "pump.h"
#include "config.h"

static bool is_active = false;
static unsigned long pump_start_time = 0;
static unsigned long pump_duration = 0;
static unsigned long last_auto_pump_time = 0;

void pump_init() {
    pinMode(PIN_RELAY_PUMP, OUTPUT);
    digitalWrite(PIN_RELAY_PUMP, LOW);
    is_active = false;
    last_auto_pump_time = 0;
}

void pump_on(int duration_ms) {
    if (duration_ms <= 0) duration_ms = MOISTURE_PUMP_DURATION_MS;
    if (duration_ms > 60000) duration_ms = 60000;

    digitalWrite(PIN_RELAY_PUMP, HIGH);
    digitalWrite(PIN_LED, HIGH);
    pump_start_time = millis();
    pump_duration = (unsigned long)duration_ms;
    is_active = true;
}

void pump_off() {
    digitalWrite(PIN_RELAY_PUMP, LOW);
    digitalWrite(PIN_LED, LOW);
    is_active = false;
    last_auto_pump_time = millis();
}

bool pump_is_active() {
    return is_active;
}

void pump_loop() {
    if (is_active && (millis() - pump_start_time) >= pump_duration) {
        pump_off();
        Serial.println("Pump auto-stopped after duration");
    }
}

void pump_auto_check(float humidity) {
    if (is_active) return;
    if (last_auto_pump_time != 0 &&
        (millis() - last_auto_pump_time) < MOISTURE_PUMP_COOLDOWN_MS) {
        return;
    }
    if (humidity < MOISTURE_AUTO_PUMP_THRESHOLD) {
        pump_on(MOISTURE_PUMP_DURATION_MS);
        Serial.println("Auto pump triggered, humidity: " + String(humidity));
    }
}
