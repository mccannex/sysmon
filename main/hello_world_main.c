/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <sdkconfig.h>
#include "freertos/FreeRTOS.h"
#include "esp_system.h"
#include "startup_tests.h"
#include "display.h"
#include "diagnostic.h"

void app_main(void)
{
    printf("Hello world!\n");

    run_startup_tests();

    // Initialize LCD display
    init_display();

    // Start FPS monitoring
    fps_monitor_start();

    // Create LVGL demo
    // lv_demo_widgets();

    lvgl_demo();

    // Keep the app running
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
        print_memory_info();
        print_fps_info();
        printf("LVGL demo running...\n");
    }
}
