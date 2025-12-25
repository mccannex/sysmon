idf_component_register(SRCS "hello_world_main.c"
                                 "startup_tests.c"
                                 "display.c"
                                 "diagnostic.c"
                       PRIV_REQUIRES spi_flash esp_lcd lvgl esp_lvgl_port driver
                       INCLUDE_DIRS "../include")
