#include <stdio.h>
#include "dht.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PIN_NUM GPIO_NUM_4

void app_main(void) {
  int16_t humidity, temperature;

  while (1) {
    vTaskDelay(pdMS_TO_TICKS(2000)); // the sensor needs time between reads

    if (g_dht_read_data(DHT_TYPE_DHT11, PIN_NUM, &humidity, &temperature) == ESP_OK) {
      printf("Humidity: %.1f%%  Temperature: %.1fC\n",
             humidity / 10.0, temperature / 10.0);
    }
  }
}