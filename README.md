# g_dht

A small ESP-IDF driver for DHT11 and DHT22 (AM2301) temperature and humidity sensors.

- Reads humidity and temperature in a single call, as integers or floats
- Verifies the sensor's checksum on every read
- Protects the timing-critical part of the read from interrupts
- Returns standard `esp_err_t` codes and logs which phase of the read failed

## Requirements

- ESP-IDF v5.3 or later (the driver depends on the `esp_driver_gpio` component)
- A DHT11, DHT22 or AM2301 sensor
- A 4.7 kΩ to 10 kΩ pull-up resistor, unless your sensor module already has one

## Wiring

| Sensor pin | Connect to |
| ---------- | ---------- |
| VCC        | 3.3 V      |
| DATA       | Any GPIO that supports both input and output |
| GND        | GND        |

Connect the pull-up resistor between DATA and VCC. The driver uses the pin in open-drain mode and does not enable the internal pull-up, so the line needs an external one. Most 3-pin breakout modules include it; bare 4-pin sensors do not.

On the original ESP32, GPIO 34 to 39 are input-only and will not work.

## Installation

Add the driver to your project's `components` directory:

```bash
cd your_project
git submodule add https://github.com/gboyegaoyeniyi/g_dht.git components/g_dht
```

If your project is not a git repository, use `git clone` with the same URL and path.

ESP-IDF picks up the component automatically. If your `main` component declares `REQUIRES` or `PRIV_REQUIRES`, add `g_dht` to the list.

## Usage

```c
#include <stdio.h>
#include "dht.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DHT_PIN GPIO_NUM_4

void app_main(void) {
  float humidity, temperature;

  while (1) {
    vTaskDelay(pdMS_TO_TICKS(2000)); // the sensor needs time between reads

    esp_err_t err =
        g_dht_float_data(DHT_TYPE_DHT11, DHT_PIN, &humidity, &temperature);

    if (err == ESP_OK) {
      printf("Humidity: %.1f%%  Temperature: %.1f C\n", humidity, temperature);
    } else {
      printf("Read failed: %s\n", esp_err_to_name(err));
    }
  }
}
```

For a DHT22 or AM2301, pass `DHT_TYPE_AM2301` instead.

### Running the example

A complete project is in [`example/default`](example/default). It reads a DHT11 on GPIO 4; change the pin or sensor type in `main/main.c` if yours differ.

```bash
cd example/default
idf.py set-target esp32   # or your chip
idf.py flash monitor
```

## API

### `g_dht_float_data`

```c
esp_err_t g_dht_float_data(g_dht_sensor_type_t sensor_type, gpio_num_t pin,
                           float *humidity, float *temperature);
```

Reads the sensor and returns relative humidity in % and temperature in °C.

### `g_dht_read_data`

```c
esp_err_t g_dht_read_data(g_dht_sensor_type_t sensor_type, gpio_num_t pin,
                          int16_t *humidity, int16_t *temperature);
```

Does the same read without floating point. Values are in **tenths of a unit**: `253` means 25.3 °C.

For both functions, pass `NULL` for any value you don't need. Outputs are only written when the function returns `ESP_OK`.

### Sensor types

| Value             | Sensor         |
| ----------------- | -------------- |
| `DHT_TYPE_DHT11`  | DHT11          |
| `DHT_TYPE_AM2301` | DHT22 / AM2301 |

### Return values

| Code                  | Meaning                                          |
| --------------------- | ------------------------------------------------ |
| `ESP_OK`              | The read succeeded                               |
| `ESP_ERR_TIMEOUT`     | The sensor did not respond in time               |
| `ESP_ERR_INVALID_CRC` | Data arrived but failed its checksum; read again |

## Things to know

- **Leave time between reads.** Wait at least 1 second for a DHT11 and 2 seconds for a DHT22. The driver does not enforce this.
- **Each call blocks for about 25 ms.** The first 20 ms is a busy-wait for the start signal. Interrupts are then disabled on the calling core for the data transfer, which takes about 5 ms.
- **Do not call it from an ISR**, and do not read the same pin from two tasks at once. Use a mutex if several tasks share a sensor.
- **DHT11 readings below 0 °C are not supported.** Negative temperatures are decoded for DHT22 / AM2301 only.

## Troubleshooting

Failures are logged under the `dht` tag.

| Log message or symptom | What to check |
| ---------------------- | ------------- |
| `Timeout at Phase B`   | The sensor never answered. Check power, the GPIO number and the pull-up resistor. |
| `Timeout at Phase C` or `Phase D` | The sensor began to answer but the handshake did not finish. Check the pull-up and cable length. |
| `Timeout at Data bits` or `Data bits initialisation` | The signal was lost mid-transfer. Try a shorter cable or a more stable supply. |
| `Checksum failed`      | Some bits were corrupted. Retry after the minimum interval; if it keeps happening, check the wiring. |
| Reads succeed but the values are wrong | The sensor type probably doesn't match your hardware. |

## How it works

The DHT sensors use a single-wire protocol where the length of each pulse carries the data:

1. **Start (Phase A):** the ESP32 pulls the line low for 20 ms, then releases it.
2. **Response (Phases B to D):** the sensor pulls the line low for about 80 µs, then lets it go high for about 80 µs.
3. **Data:** the sensor sends 40 bits. Each starts with a low pulse of about 50 µs, followed by a high pulse of about 26 to 28 µs for `0` or 70 µs for `1`. The driver compares the two lengths to decide the bit.
4. **Checksum:** the fifth byte must equal the low 8 bits of the sum of the first four.

## License

MIT. See [LICENSE](LICENSE).
