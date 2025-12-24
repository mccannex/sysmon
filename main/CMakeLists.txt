idf_component_register(SRCS "hello_world_main.c"
                                 "startup_tests.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS "../include")
