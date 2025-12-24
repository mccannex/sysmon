idf_component_register(SRCS "hello_world_main.c"
                                 "startup_tests.c"
                       PRIV_REQUIRES spi_flash esp_lcd_st7735 esp_lcd driver
                       INCLUDE_DIRS "../include")
