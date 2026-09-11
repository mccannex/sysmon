if(IDF_VERSION_MAJOR GREATER_EQUAL 5)
#
#   needs idf version 5+ to be able to get processor clock speed from clk tree
#
    set (_srcs
        "src/sysmon.c"
        "src/sysmon_http.c"
        "src/sysmon_handlers.c"
        "src/sysmon_json_direct.c"
        "src/sysmon_json.c"
        "src/sysmon_utils.c"
        "src/sysmon_stack.c"
    )
    set (_incs 
        "include"
    )
    set (_requires 
        "esp_http_server"      # HTTP server for web UI and JSON API endpoints
        "esp_netif"            # Network interface statistics and network info
        "esp_wifi"             # WiFi statistics and connection information
        "esp_partition"        # Partition table enumeration and partition info display
        "bootloader_support"   # Required for esp_image_format.h to parse app partition image headers
        "nvs_flash"            # NVS (non-volatile storage) usage statistics
        "spi_flash"            # SPI flash size and flash information
        "freertos"             # FreeRTOS task statistics, system state, and CPU usage monitoring
    )
else()                          # esp-idf less that 5.0.0 setup nothing get build error/warning from idf_component.yml esp_idf requirements
    set (_srcs  )
    set (_incs )
    set (_requires )
endif()

idf_component_register(
    SRCS            ${_srcs}
    INCLUDE_DIRS    ${_incs}
    REQUIRES        ${_requires}
)

# Explicitly embed HTML, CSS, and JS files as TEXT
# ensures a trailing \0 is present even though we remove it in the HTTP response
target_add_binary_data(${COMPONENT_LIB} "www/sysmon_index.html" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/css/sysmon-theme-color-vars.css" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/css/sysmon-theme-utility-classes.css" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/css/sysmon-theme.css" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/js/sysmon_theme.js" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/js/sysmon_config.js" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/js/sysmon_utils.js" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/js/sysmon_charts.js" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/js/sysmon_table.js" TEXT)
target_add_binary_data(${COMPONENT_LIB} "www/js/sysmon_app.js" TEXT)