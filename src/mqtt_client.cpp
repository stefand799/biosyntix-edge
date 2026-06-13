#include "mqtt_client.h"
#include "config.h"
#include "pump.h"

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>

static WiFiClient wifi_client;
static PubSubClient client(wifi_client);
static void (*command_callback)(String, int) = nullptr;

static unsigned long last_mqtt_attempt = 0;
static const unsigned long MQTT_RETRY_MS = 5000;

static unsigned long last_led_toggle = 0;
static bool led_state = false;
static int led_pattern_step = 0;
static unsigned long led_pattern_last = 0;

static void _set_led_double_blink() {
    // Two short blinks every 3 seconds
    unsigned long now = millis();
    unsigned long phase = (now - led_pattern_last) % 3000;
    bool on = (phase < 100) || (phase >= 200 && phase < 300);
    digitalWrite(PIN_LED, on ? HIGH : LOW);
}

static void _set_led_slow_blink() {
    if (millis() - last_led_toggle >= 1000) {
        last_led_toggle = millis();
        led_state = !led_state;
        digitalWrite(PIN_LED, led_state ? HIGH : LOW);
    }
}

static void _set_led_fast_blink() {
    if (millis() - last_led_toggle >= 200) {
        last_led_toggle = millis();
        led_state = !led_state;
        digitalWrite(PIN_LED, led_state ? HIGH : LOW);
    }
}

static void _on_message(char* topic, byte* payload, unsigned int length) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, length);
    if (err) {
        Serial.print("MQTT cmd JSON parse error: ");
        Serial.println(err.c_str());
        return;
    }

    const char* command = doc["command"] | "";
    int duration_seconds = doc["params"]["duration_seconds"] | 5;
    if (duration_seconds < 0) duration_seconds = 0;
    if (duration_seconds > 60) duration_seconds = 60;

    Serial.print("Command received: ");
    Serial.println(command);

    if (!command_callback) return;

    if (strcmp(command, "pump_on") == 0) {
        command_callback("pump_on", duration_seconds);
    } else if (strcmp(command, "pump_off") == 0) {
        command_callback("pump_off", 0);
    }
}

static void _mqtt_connect() {
    if (WiFi.status() != WL_CONNECTED) return;

    Serial.print("Connecting to MQTT broker ");
    Serial.print(MQTT_BROKER);
    Serial.print(":");
    Serial.println(MQTT_PORT);

    if (client.connect(MQTT_CLIENT_ID)) {
        Serial.println("MQTT connected");
        client.subscribe(TOPIC_CMD);
        Serial.print("Subscribed to ");
        Serial.println(TOPIC_CMD);
    } else {
        Serial.print("MQTT connect failed, state=");
        Serial.println(client.state());
    }
}

void mqtt_init(void (*cmd_callback)(String, int)) {
    command_callback = cmd_callback;

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("WiFi connecting");

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < 20000) {
        _set_led_fast_blink();
        delay(50);
        if ((millis() - start) % 500 < 60) Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("WiFi connected, IP: ");
        Serial.println(WiFi.localIP());
        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    } else {
        Serial.println("WiFi connect timeout, continuing in background");
    }

    client.setServer(MQTT_BROKER, MQTT_PORT);
    client.setBufferSize(512);
    client.setCallback(_on_message);

    _mqtt_connect();
    last_mqtt_attempt = millis();
}

String mqtt_get_timestamp() {
    time_t now;
    time(&now);
    struct tm timeinfo;
    if (now > 1700000000 && gmtime_r(&now, &timeinfo)) {
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
        return String(buf);
    }
    // Fallback: pseudo-timestamp from millis
    unsigned long s = millis() / 1000;
    char buf[32];
    snprintf(buf, sizeof(buf), "1970-01-01T%02lu:%02lu:%02luZ",
             (s / 3600) % 24, (s / 60) % 60, s % 60);
    return String(buf);
}

void mqtt_publish(SensorData data) {
    if (isnan(data.temperature)) return;
    if (!client.connected()) {
        Serial.println("MQTT not connected, skipping publish");
        return;
    }

    JsonDocument doc;
    doc["reactor_id"]   = REACTOR_ID;
    doc["timestamp"]    = mqtt_get_timestamp();
    doc["temperature"]  = data.temperature;
    doc["humidity"]     = data.humidity;
    doc["pump_active"]  = data.pump_active;

    if (data.mq_valid) {
        doc["mq4_ppm"]   = data.mq4_ppm;
        doc["mq135_aqi"] = data.mq135_aqi;
    }
    if (data.ph_valid) {
        doc["ph"] = data.ph;
    }

    char buffer[512];
    size_t n = serializeJson(doc, buffer, sizeof(buffer));
    if (n == 0 || n >= sizeof(buffer)) {
        Serial.println("Payload serialization failed");
        return;
    }

    bool ok = client.publish(TOPIC_SENSORS, buffer);
    Serial.print(ok ? "Published: " : "Publish FAILED: ");
    Serial.println(buffer);
}

void mqtt_loop() {
    if (WiFi.status() != WL_CONNECTED) {
        _set_led_fast_blink();
        if (millis() - last_mqtt_attempt >= MQTT_RETRY_MS) {
            last_mqtt_attempt = millis();
            Serial.println("WiFi disconnected, reconnecting...");
            WiFi.reconnect();
        }
        return;
    }

    if (!client.connected()) {
        _set_led_slow_blink();
        if (millis() - last_mqtt_attempt >= MQTT_RETRY_MS) {
            last_mqtt_attempt = millis();
            _mqtt_connect();
        }
        return;
    }

    client.loop();
    if (!pump_is_active()) {
        _set_led_double_blink();
    }
}
