#include <Arduino.h>
#include "config.h"
#include "sensors.h"
#include "mqtt_client.h"
#include "pump.h"

unsigned long last_publish = 0;

void on_command(String command, int duration_seconds) {
    if (command == "pump_on") {
        int dur_ms = duration_seconds * 1000;
        if (dur_ms <= 0) dur_ms = MOISTURE_PUMP_DURATION_MS;
        pump_on(dur_ms);
        Serial.println("Pump ON for " + String(duration_seconds) + "s");
    } else if (command == "pump_off") {
        pump_off();
        Serial.println("Pump OFF");
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LOW);

    Serial.println();
    Serial.println("Biosyntix Edge starting...");

    pump_init();
    sensors_init();
    mqtt_init(on_command);

    Serial.println("Setup complete. Publishing every 30s.");
}

void loop() {
    mqtt_loop();
    pump_loop();

    if (millis() - last_publish >= PUBLISH_INTERVAL_MS) {
        last_publish = millis();

        SensorData data = sensors_read();

        if (isnan(data.temperature)) {
            Serial.println("ERROR: Temperature sensor failed, skipping publish");
            for (int i = 0; i < 3; i++) {
                digitalWrite(PIN_LED, HIGH); delay(100);
                digitalWrite(PIN_LED, LOW);  delay(100);
            }
            return;
        }

        pump_auto_check(data.humidity);
        data.pump_active = pump_is_active();

        mqtt_publish(data);
    }
}
