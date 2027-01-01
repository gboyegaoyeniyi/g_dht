idf_component_register(SRCS "dht.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_gpio
                       PRIV_REQUIRES esp_timer esp_rom log)