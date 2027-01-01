#include "dht.h"
#include "esp_bit_defs.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <stdint.h>

#define DHT_TIMER_INTERVAL 2 // 2 us
#define DHT_DATA_BITS 40
#define DHT_DATA_BYTE (DHT_DATA_BITS / 8)

static const char *TAG = "dht";

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
#define PORT_ENTER_CRITICAL() portENTER_CRITICAL(&mux)
#define PORT_EXIT_CRITICAL() portEXIT_CRITICAL(&mux)

static esp_err_t g_dht_detect_pin_state(gpio_num_t pin, uint32_t timeout,
                                        int target_pin_state,
                                        uint32_t *duration) {
  int64_t start_time = esp_timer_get_time();

  while (1) {
    int64_t elapsed_time;

    esp_rom_delay_us(DHT_TIMER_INTERVAL);
    elapsed_time = esp_timer_get_time() - start_time;

    if (gpio_get_level(pin) == target_pin_state) {
      if (duration) {
        *duration = (uint32_t)elapsed_time;
      }
      return ESP_OK;
    }
    if ((uint32_t)elapsed_time >= timeout)
      return ESP_ERR_TIMEOUT;
  }
}

static esp_err_t g_dht_fetch_data(gpio_num_t pin, uint8_t data[DHT_DATA_BYTE],
                                  const char **failed_at) {

  esp_err_t err;
  uint32_t low_duration;
  uint32_t high_duration;

  // Setting level to 1 to begin the fetch sequence
  gpio_set_level(pin, 1);

  gpio_set_direction(pin, GPIO_MODE_INPUT);
  // Step 2: After sending the start signal, wait for 20 - 40 us for the dht to
  // pull low, then dht, pull from low to high for 80us, an dback to low for 80
  // us. Phase 'B'
  err = g_dht_detect_pin_state(pin, 40, 0, NULL);
  if (err != ESP_OK) {
    *failed_at = "Phase B";
    return err;
  }

  // Phase 'C'
  // 88us timeout used to account for software delay
  err = g_dht_detect_pin_state(pin, 88, 1, NULL);
  if (err != ESP_OK) {
    *failed_at = "Phase C";
    return err;
  }

  // Phase 'D'
  err = g_dht_detect_pin_state(pin, 88, 0, NULL);
  if (err != ESP_OK) {
    *failed_at = "Phase D";
    return err;
  }

  //  Step 3: DHT sends 40 bits of data, 26 - 28 us high pin is 0 | upto 70us
  //  high pin is 1 - every bit signal starts with 50us low signal

  for (int i = 0; i < DHT_DATA_BITS; i++) {

    // 65us to account for software delay, low duration checks, how long it
    // stayed low to determine the starts signal for the 50 us starts signal at
    // every bit
    err = g_dht_detect_pin_state(pin, 65, 1, &low_duration);
    if (err != ESP_OK) {
      *failed_at = "Data bits initialisation";
      return err;
    }

    // 90us also to account for software delays or whatever delays, high
    // duration to check for how long the pin stayed high.
    // This is to determine if pin is recieving 0 or 1 bit
    err = g_dht_detect_pin_state(pin, 90, 0, &high_duration);
    if (err != ESP_OK) {
      *failed_at = "Data bits";
      return err;
    }

    // Calculates the current byte the current bit should be
    // Uses modulo to id the bits poistion in the byte
    uint8_t b = i / 8;
    uint8_t m = i % 8;

    if (!m) {
      data[b] = 0;
    }

    // Determnies 0 or 1 bit by checking difference in length of  low and high
    // duration
    data[b] |= (high_duration > low_duration) << (7 - m);
  }
  return ESP_OK;
}

static esp_err_t g_dht_convert_data_bits(g_dht_sensor_type_t sensor_type,
                                         uint8_t msb, uint8_t lsb) {
  int16_t data;

  if (sensor_type == DHT_TYPE_DHT11) {
    data = msb * 10 + lsb;
  } else {
    data = msb & 0x7F;
    data <<= 8;
    data |= lsb;

    if (msb & BIT(7))
      data = -data;
  }

  return data;
}

esp_err_t g_dht_read_data(g_dht_sensor_type_t sensor_type, gpio_num_t pin,
                          int16_t *humidity, int16_t *temperature) {
  uint8_t data[DHT_DATA_BYTE] = {0};

  const char *failed_at = NULL;

  gpio_set_direction(pin, GPIO_MODE_OUTPUT_OD);
  gpio_set_level(pin, 1);

  // Step 1: Pull the dht low for at least 18ms (1ms for dht22) and release back
  // to high, wait for dht response
  //  Phase 'A'
  gpio_set_level(pin, 0);
  esp_rom_delay_us(20000); // 20_000 / 1000 => 20ms > 18ms
  // Ste 2 continue sin fetch_data()
  //
  // Entering critical mode to lock interrupt at core - i guess thats what
  // should be happening. This should ensure this is the only process running as
  // its time critical
  PORT_ENTER_CRITICAL();
  esp_err_t result = g_dht_fetch_data(pin, data, &failed_at);
  PORT_EXIT_CRITICAL();

  // Restoring the pin direction after the calling the fetch, as the pin mode
  // would have been changed in the call
  gpio_set_direction(pin, GPIO_MODE_OUTPUT_OD);
  gpio_set_level(pin, 1);

  if (result != ESP_OK) {
    ESP_LOGE(TAG, "Timeout at %s", failed_at);
    return result;
  }

  if (data[4] != ((data[0] + data[1] + data[2] + data[3]) & 0xFF)) {
    ESP_LOGE(TAG, "Checksum failed, invalid data has been read from the sensor "
                  "- try again");
    return ESP_ERR_INVALID_CRC;
  }

  if (humidity)
    *humidity = g_dht_convert_data_bits(sensor_type, data[0], data[1]);

  if (temperature)
    *temperature = g_dht_convert_data_bits(sensor_type, data[2], data[3]);

  return ESP_OK;
}

esp_err_t g_dht_float_data(g_dht_sensor_type_t sensor_type, gpio_num_t pin,
                           float *humidity, float *temperature) {
  int16_t i_humidity, i_temperature;
  esp_err_t result =
      g_dht_read_data(sensor_type, pin, &i_humidity, &i_temperature);

  if (result != ESP_OK)
    return result;

  if (humidity)
    *humidity = i_humidity / 10.0;
  if (temperature)
    *temperature = i_temperature / 10.0;

  return ESP_OK;
}
