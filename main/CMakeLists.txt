idf_component_register(SRCS "main.c" "blue.c" "debug.c"
                       REQUIRES bt nvs_flash spi_flash esp_driver_uart
                       INCLUDE_DIRS ".")
