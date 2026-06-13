# Biosyntix Edge

ESP32 firmware for the Biosyntix bio-fertilizer bioreactor sensor node.
Built with Arduino framework via PlatformIO.

The firmware reads temperature, humidity, and gas sensors every 30 seconds,
publishes JSON payloads to an MQTT broker, subscribes to a command topic for
remote pump control, and implements automatic pump activation based on a
humidity threshold.

> ⚠ **IMPORTANT**: `src/config.h` contains your WiFi credentials and server IP
> and is gitignored. The committed template is `src/config.h.example` — copy it
> to `src/config.h` and fill in your values before building.

## Hardware requirements

| Component             | Model                  | Pin            | Notes                                  |
|-----------------------|------------------------|----------------|----------------------------------------|
| Microcontroller       | ESP32 DevKit v1 38-pin | —              | WiFi integrated                        |
| Temperature sensors   | DS18B20 ×2             | GPIO4          | OneWire, 4.7kΩ pull-up to 3.3V         |
| Moisture sensors      | Resistive ×2           | GPIO34, GPIO35 | ADC1 only                              |
| Methane gas sensor    | MQ-4                   | GPIO32         | VCC to VIN (5V), AOUT to GPIO          |
| General gas sensor    | MQ-135                 | GPIO33         | VCC to VIN (5V), AOUT to GPIO          |
| pH sensor (optional)  | Analog                 | GPIO36         | Disabled by default                    |
| Water pump relay      | 5V relay module        | GPIO26         | Active HIGH                            |
| Status LED            | Built-in               | GPIO2          | Blink patterns for status              |

> ⚠ ADC2 pins (GPIO0, 2, 12-15, 25-27) are unavailable when WiFi is active.
> All analog sensors use ADC1 pins only.

> ⚠ MQ-4 and MQ-135 require 5V for the heater element. Connect VCC to VIN
> (5V pin), not to 3.3V. Only AOUT connects to the GPIO pin.

## Prerequisites

- VS Code with PlatformIO extension
- PlatformIO Core
- ESP32 DevKit connected via USB

## Configuration

1. Copy the config template:

   ```bash
   cp src/config.h.example src/config.h
   ```

2. Edit `src/config.h` with your values:
   - `WIFI_SSID` — your WiFi network name
   - `WIFI_PASSWORD` — your WiFi password
   - `MQTT_BROKER` — IP of your biosyntix-core server
   - `REACTOR_ID` — UUID from `GET /reactor/reactors` endpoint

How to get `REACTOR_ID`:

```bash
curl http://YOUR_SERVER_IP/reactor/reactors \
  -H "X-Api-Key: key-dev-local"
```

Copy the `id` field from the response.

> `src/config.h` is gitignored — your credentials stay local. Only
> `src/config.h.example` is tracked.

## Building and uploading

```bash
# Build only
pio run

# Build and upload
pio run --target upload

# Monitor serial output
pio device monitor

# Build, upload, and monitor
pio run --target upload && pio device monitor
```

## Expected serial output

After successful startup:

```
Biosyntix Edge starting...
Setup complete. Publishing every 30s.
WiFi connected, IP: X.X.X.X
Connecting to MQTT broker X.X.X.X:1883
MQTT connected
Subscribed to biosyntix/reactor/{REACTOR_ID}/cmd
```

Every 30 seconds (when sensors connected):

```
Published: {"reactor_id":"...","timestamp":"...","temperature":52.4,...}
```

If DS18B20 not connected:

```
ERROR: Temperature sensor failed, skipping publish
```

This is expected behavior — firmware skips publish when the temperature sensor
returns -127°C (not connected).

## MQTT topics

| Topic                              | Direction       | Description                  |
|------------------------------------|-----------------|------------------------------|
| `biosyntix/reactor/{id}/sensors`   | ESP32 → Broker  | Sensor readings every 30s    |
| `biosyntix/reactor/{id}/cmd`       | Broker → ESP32  | Pump commands from backend   |

## Payload format

Sensor reading published to the sensors topic:

```json
{
  "reactor_id": "uuid",
  "timestamp": "2026-01-01T12:00:00Z",
  "temperature": 52.4,
  "humidity": 61.2,
  "mq4_ppm": 120.5,
  "mq135_aqi": 85.2,
  "pump_active": false
}
```

Note: `mq4_ppm` and `mq135_aqi` are omitted during the 2-minute MQ warmup
period after boot. The `ph` field is included only if `PH_SENSOR_ENABLED = true`
in [src/config.h](src/config.h).

Command received on the cmd topic:

```json
{
  "command": "pump_on",
  "params": { "duration_seconds": 5 },
  "timestamp": "2026-01-01T12:00:00Z"
}
```

Supported commands: `pump_on`, `pump_off`.

## LED status patterns

| Pattern                  | Meaning                       |
|--------------------------|-------------------------------|
| Fast blink (200ms)       | Connecting to WiFi            |
| Slow blink (1000ms)      | WiFi ok, connecting to MQTT   |
| Double blink every 3s    | Connected, normal operation   |
| Solid ON                 | Pump active                   |
| 3 rapid blinks           | Sensor error detected         |

## Auto pump behavior

The pump activates automatically when humidity drops below
`MOISTURE_AUTO_PUMP_THRESHOLD` (default 40%).

- Pump runs for `MOISTURE_PUMP_DURATION_MS` (default 5 seconds)
- Cooldown of `MOISTURE_PUMP_COOLDOWN_MS` (default 10 minutes) prevents
  repeated activation
- Manual override available via MQTT command or backend API

## pH sensor (optional)

The pH sensor is disabled by default. To enable:

1. Connect analog pH sensor to GPIO36
2. Set `PH_SENSOR_ENABLED = true` in [src/config.h](src/config.h)
3. Rebuild and upload

No other code changes required — the field appears automatically in the MQTT
payload when enabled.

## Project structure

```
biosyntix-edge/
├── platformio.ini      ← board config and dependencies
├── src/
│   ├── main.cpp        ← setup(), loop(), publish timer
│   ├── config.h        ← WiFi, MQTT, pins, thresholds
│   ├── sensors.h/cpp   ← read all sensors
│   ├── mqtt_client.h/cpp ← connect, publish, subscribe
│   └── pump.h/cpp      ← auto logic, manual command
└── README.md
```

## Dependencies (auto-installed by PlatformIO)

- `paulstoffregen/OneWire @ ^2.3.7`
- `milesburton/DallasTemperature @ ^3.11.0`
- `knolleary/PubSubClient @ ^2.8`
- `bblanchon/ArduinoJson @ ^7.0.0`

## Related repositories

- **biosyntix-core** — Python/FastAPI microservices backend
- **biosyntix-mobile** — Android mobile app

