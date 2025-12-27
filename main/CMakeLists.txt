idf_component_register(SRCS "sysmon.c" "hello_world_main.c"
                                 "startup_tests.c"
                                 "display.c"
                                 "diagnostic.c"
                                 "wifi.c"
                                 "temp.c"

                       PRIV_REQUIRES spi_flash esp_lcd lvgl esp_lvgl_port driver
                                     esp_wifi nvs_flash esp_netif freertos
                                     ssotangkur__sysmon
                       INCLUDE_DIRS "../include")
