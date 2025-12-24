/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "startup_tests.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_lcd_st7735.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io_interface.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"

static esp_lcd_panel_handle_t panel_handle = NULL;

static void init_lcd_display(void)
{
    printf("Initializing LCD display...\n");

    // I80 bus configuration for LilyGo T-Display S3 (8-bit parallel)
    esp_lcd_i80_bus_handle_t i80_bus = NULL;
    esp_lcd_i80_bus_config_t bus_config = {
        .dc_gpio_num = GPIO_NUM_15, // Data/Command pin
        .wr_gpio_num = GPIO_NUM_18, // Write clock pin
        .data_gpio_nums = {
            GPIO_NUM_7,  // D0
            GPIO_NUM_8,  // D1
            GPIO_NUM_9,  // D2
            GPIO_NUM_10, // D3
            GPIO_NUM_11, // D4
            GPIO_NUM_12, // D5
            GPIO_NUM_13, // D6
            GPIO_NUM_14, // D7
        },
        .bus_width = 8,
        .max_transfer_bytes = 320 * 240 * sizeof(uint16_t),
        .psram_trans_align = 64,
        .sram_trans_align = 4,
    };
    ESP_ERROR_CHECK(esp_lcd_new_i80_bus(&bus_config, &i80_bus));

    // LCD panel IO configuration
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_i80_config_t io_config = {
        .cs_gpio_num = GPIO_NUM_6,   // Chip select (moved to GPIO6 per schematic)
        .pclk_hz = 20 * 1000 * 1000, // 20 MHz (slower for parallel)
        .trans_queue_depth = 10,
        .dc_levels = {
            .dc_idle_level = 0,
            .dc_cmd_level = 0,
            .dc_dummy_level = 0,
            .dc_data_level = 1,
        },
        .flags = {
            .swap_color_bytes = 0,
        },
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i80(i80_bus, &io_config, &io_handle));

    // LCD panel configuration
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = GPIO_NUM_43, // Reset pin
        .color_space = ESP_LCD_COLOR_SPACE_RGB,
        .bits_per_pixel = 16,
    };

    ESP_ERROR_CHECK(esp_lcd_new_panel_st7735(io_handle, &panel_config, &panel_handle));

    // Initialize LCD panel
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

    printf("LCD display initialized successfully!\n");
}

static void demo_lcd_display(void)
{
    if (panel_handle == NULL)
    {
        printf("LCD panel not initialized!\n");
        return;
    }

    printf("Running LCD display demo...\n");

    // Clear screen with red color
    uint16_t *buffer = heap_caps_malloc(160 * 80 * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    if (buffer == NULL)
    {
        printf("Failed to allocate buffer from PSRAM!\n");
        return;
    }

    // Fill buffer with red color (RGB565: 0xF800)
    for (int i = 0; i < 160 * 80; i++)
    {
        buffer[i] = 0xF800; // Red
    }

    // Draw red rectangle
    esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, 160, 80, buffer);

    // Fill buffer with blue color (RGB565: 0x001F)
    for (int i = 0; i < 160 * 80; i++)
    {
        buffer[i] = 0x001F; // Blue
    }

    // Draw blue rectangle
    esp_lcd_panel_draw_bitmap(panel_handle, 0, 80, 160, 160, buffer);

    free(buffer);
    printf("LCD demo completed!\n");
}

void app_main(void)
{
    printf("Hello world!\n");

    run_startup_tests();

    // Initialize and demo LCD display
    init_lcd_display();
    demo_lcd_display();

    for (int i = 10; i >= 0; i--)
    {
        printf("Restarting in %d seconds...\n", i);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
    printf("Restarting now.\n");
    fflush(stdout);
    esp_restart();
}
