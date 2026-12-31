#include <esp_err.h>
#include <driver/gpio.h>
#include <stdint.h>
#include "esp_rom_sys.h"
#include <esp_timer.h>


#define DHT_TIMER_INTERVAL 2 // 2 us

static esp_err_t g_dht_detect_pin_state(gpio_num_t pin, uint32_t timeout, int target_pin_state, uint32_t *duration) {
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

static esp_err_t g_dht_fetch_data(gpio_num_t gpio_num) {


    //Step 1: Pull the dht low for at least 18ms (1ms for dht22) and release back to high, wait for dht response
    // Phase 'A'
    gpio_set_level(gpio_num, 0);
    esp_rom_delay_us(20000); // 20_000 / 1000 => 20ms > 18ms
    gpio_set_level(gpio_num, 1);


    
}