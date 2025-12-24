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
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"

static esp_lcd_panel_handle_t panel_handle = NULL;

static void init_lcd_display(void)
{
    printf("Initializing LCD display...\n");

    // SPI bus configuration for LilyGo T-Display S3
    spi_bus_config_t buscfg = {
        .sclk_io_num = GPIO_NUM_18, // SPI CLK
        .mosi_io_num = GPIO_NUM_16, // SPI MOSI
        .miso_io_num = GPIO_NUM_NC, // Not used for LCD
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = 320 * 240 * sizeof(uint16_t),
    };

    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));

    // SPI device configuration
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 40 * 1000 * 1000, // 40 MHz
        .mode = 0,
        .spics_io_num = GPIO_NUM_15, // SPI CS
        .queue_size = 7,
        .pre_cb = NULL,
        .post_cb = NULL,
    };

    spi_device_handle_t spi_handle;
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &devcfg, &spi_handle));

    // LCD panel IO configuration
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = GPIO_NUM_6,  // Data/Command pin
        .cs_gpio_num = GPIO_NUM_15, // Chip select
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };

    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)spi_handle, &io_config, &io_handle));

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
