#ifndef __G_DHT_H__
#define __G_DHT_H__

#include <driver/gpio.h>
#include <esp_err.h>
#include <stdint.h>

// The sensor type definition
typedef enum {
  DHT_TYPE_DHT11 = 0,
  DHT_TYPE_AM2301, // dht22

} g_dht_sensor_type_t;

esp_err_t g_dht_read_data(g_dht_sensor_type_t sensor_type, gpio_num_t pin,
                          int16_t *humidity, int16_t *temperature);

esp_err_t g_dht_float_data(g_dht_sensor_type_t sensor_type, gpio_num_t pin,
                          float *humidity, float *temperature);

#endif
