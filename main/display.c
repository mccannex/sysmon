#include <sdkconfig.h>
#include "freertos/FreeRTOS.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_dma_utils.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "product_pins.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "diagnostic.h"
#include "display.h"
#include "temp.h"

// FPS display variables
static lv_obj_t *fps_label = NULL;
static lv_timer_t *fps_update_timer = NULL;

// Temperature display variables
static lv_obj_t *temp_label = NULL;
static lv_obj_t *temp_chart = NULL;
static lv_chart_series_t *temp_series = NULL;
static lv_timer_t *temp_update_timer = NULL;

// Animation variables
static lv_obj_t *animated_btn = NULL;

// Forward declaration for animation callback
static void button_animation_cb(lv_timer_t *timer);

// FPS display update callback
static void fps_update_cb(lv_timer_t *timer)
{
  if (fps_label != NULL)
  {
    uint32_t fps = fps_monitor_get_fps();
    char buf[32];
    lv_snprintf(buf, sizeof(buf), "FPS: %lu", fps);
    lv_label_set_text(fps_label, buf);
  }
}

// Temperature display update callback
static void temp_update_cb(lv_timer_t *timer)
{
  // Update temperature label
  if (temp_label != NULL)
  {
    // Get latest temperature from circular buffer
    float temp = temp_sensor_get_reading();

    if (temp == -999.0f)
    {
      // No samples available yet
      lv_label_set_text(temp_label, "Temp: --°C");
      printf("Temperature: No samples available yet\n");
    }
    else
    {
      char buf[32];

      // Use integer formatting to avoid float formatting issues
      int temp_int = (int)(temp * 10); // Multiply by 10 to keep one decimal place
      int whole = temp_int / 10;
      int decimal = temp_int % 10;
      lv_snprintf(buf, sizeof(buf), "Temp: %d.%d°C", whole, decimal);

      lv_label_set_text(temp_label, buf);
      printf("Temperature updated: %.1f°C (display: %s)\n", temp, buf);
    }
  }

  // Update temperature chart
  if (temp_chart != NULL && temp_series != NULL)
  {
    size_t sample_count = temp_sensor_get_sample_count();

    // Clear existing points
    lv_chart_set_point_count(temp_chart, 0);

    if (sample_count > 0)
    {
      // Show last 20 samples (or all if less than 20)
      size_t points_to_show = (sample_count < 20) ? sample_count : 20;
      lv_chart_set_point_count(temp_chart, points_to_show);

      // Add points to chart (oldest to newest)
      for (size_t i = 0; i < points_to_show; i++)
      {
        float temp_val = temp_sensor_get_sample(sample_count - points_to_show + i);
        if (temp_val != -999.0f)
        {
          // Convert to integer for chart (multiply by 10 to preserve one decimal)
          lv_chart_set_next_value(temp_chart, temp_series, (int32_t)(temp_val * 10));
        }
      }
    }

    lv_chart_refresh(temp_chart);
  }
}

#define EXAMPLE_LCD_PIXEL_CLOCK_HZ (10 * 1000 * 1000)

static const char *TAG = "TFT";

typedef struct
{
  uint8_t addr;
  uint8_t param[14];
  uint8_t len;
} lcd_cmd_t;

static esp_lcd_panel_io_handle_t io_handle = NULL;
static esp_lcd_panel_handle_t panel_handle = NULL;

lcd_cmd_t lcd_st7789v[] = {
    {0x11, {0}, 0 | 0x80},
    {0x3A, {0X05}, 1},
    {0xB2, {0X0B, 0X0B, 0X00, 0X33, 0X33}, 5},
    {0xB7, {0X75}, 1},
    {0xBB, {0X28}, 1},
    {0xC0, {0X2C}, 1},
    {0xC2, {0X01}, 1},
    {0xC3, {0X1F}, 1},
    {0xC6, {0X13}, 1},
    {0xD0, {0XA7}, 1},
    {0xD0, {0XA4, 0XA1}, 2},
    {0xD6, {0XA1}, 1},
    {0x2A, {0X00, 0X23, 0X00, 0XCC}, 4}, // Column Address Set: 35 to 204 (170 pixels, accounting for ST7789V offset)
    {0x2B, {0X00, 0X00, 0X01, 0X3F}, 4}, // Row Address Set: 0 to 319 (320 pixels)
    {0xE0, {0XF0, 0X05, 0X0A, 0X06, 0X06, 0X03, 0X2B, 0X32, 0X43, 0X36, 0X11, 0X10, 0X2B, 0X32}, 14},
    {0xE1, {0XF0, 0X08, 0X0C, 0X0B, 0X09, 0X24, 0X2B, 0X22, 0X43, 0X38, 0X15, 0X16, 0X2F, 0X37}, 14},
};

void init_lcd_display(void)
{
  printf("Initializing LCD display...\n");

  // Configure RD pin to high level before initializing
  gpio_config_t rd_gpio_config = {
      .mode = GPIO_MODE_OUTPUT,
      .pin_bit_mask = 1ULL << BOARD_TFT_RD};
  ESP_ERROR_CHECK(gpio_config(&rd_gpio_config));
  gpio_set_level(BOARD_TFT_RD, 1);

  // I80 bus configuration for LilyGo T-Display S3 (8-bit parallel)
  esp_lcd_i80_bus_handle_t i80_bus = NULL;
  esp_lcd_i80_bus_config_t bus_config = {
      .dc_gpio_num = BOARD_TFT_DC,
      .wr_gpio_num = BOARD_TFT_WR,
      .clk_src = LCD_CLK_SRC_DEFAULT,
      .data_gpio_nums = {
          BOARD_TFT_DATA0,
          BOARD_TFT_DATA1,
          BOARD_TFT_DATA2,
          BOARD_TFT_DATA3,
          BOARD_TFT_DATA4,
          BOARD_TFT_DATA5,
          BOARD_TFT_DATA6,
          BOARD_TFT_DATA7,
      },
      .bus_width = 8,
      .max_transfer_bytes = AMOLED_HEIGHT * AMOLED_WIDTH * sizeof(uint16_t), // Full screen capacity
      .psram_trans_align = 64,
      .sram_trans_align = 4};
  ESP_ERROR_CHECK(esp_lcd_new_i80_bus(&bus_config, &i80_bus));

  // LCD panel IO configuration
  esp_lcd_panel_io_i80_config_t io_config = {
      .cs_gpio_num = BOARD_TFT_CS,
      .pclk_hz = EXAMPLE_LCD_PIXEL_CLOCK_HZ,
      .trans_queue_depth = 10,
      .on_color_trans_done = NULL, // lvgl_port handles this callback
      .user_ctx = NULL,
      .lcd_cmd_bits = 8,
      .lcd_param_bits = 8,
      .dc_levels = {
          .dc_idle_level = 0,
          .dc_cmd_level = 0,
          .dc_dummy_level = 0,
          .dc_data_level = 1,
      },
  };
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_i80(i80_bus, &io_config, &io_handle));

  // LCD panel configuration
  esp_lcd_panel_dev_config_t panel_config = {
      .reset_gpio_num = BOARD_TFT_RST,
      .color_space = ESP_LCD_COLOR_SPACE_RGB,
      .bits_per_pixel = 16,
  };

  ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle));

  // Initialize LCD panel
  ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
  ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
  ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
  // ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel_handle, true)); // Removed rotation
  // ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel_handle, false, false)); // Default: no mirroring
  ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel_handle, 35, 0)); // Add x_gap to shift coordinates right

  // Send initialization commands
  for (uint8_t i = 0; i < (sizeof(lcd_st7789v) / sizeof(lcd_cmd_t)); i++)
  {
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io_handle, lcd_st7789v[i].addr, lcd_st7789v[i].param, lcd_st7789v[i].len & 0x7f));
    if (lcd_st7789v[i].len & 0x80)
      vTaskDelay(pdMS_TO_TICKS(120));
  }

  ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

  // Turn on LCD backlight
  gpio_config_t bk_gpio_config = {
      .mode = GPIO_MODE_OUTPUT,
      .pin_bit_mask = 1ULL << BOARD_TFT_BL};
  ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
  gpio_set_level(BOARD_TFT_BL, 1);

  printf("LCD display initialized successfully!\n");
}

/* Initialize LVGL with esp_lvgl_port */
static void init_lvgl_display(void)
{
  printf("Initializing LVGL with esp_lvgl_port...\n");

  /* LVGL port initialization */
  static lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
  lvgl_cfg.task_priority = 4;    // Set task priority
  lvgl_cfg.task_stack = 6144;    // Set task stack size
  lvgl_cfg.task_affinity = 1;    // Allow any core affinity
  lvgl_cfg.timer_period_ms = 16; // 16ms timer period (~60Hz) for reduced CPU usage

  ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

  /* Add display to LVGL */
  const lvgl_port_display_cfg_t disp_cfg = {
      .io_handle = io_handle,
      .panel_handle = panel_handle,
      .buffer_size = AMOLED_WIDTH * 100, // Partial buffer seems to improve performance
      .double_buffer = false,
      .hres = AMOLED_WIDTH,
      .vres = AMOLED_HEIGHT,
      .monochrome = false,
      .rotation = {
          .swap_xy = false,
          .mirror_x = false,
          .mirror_y = false,
      },
      .flags = {
          .buff_dma = false,
          .buff_spiram = true,
          .sw_rotate = false,
      }};

  lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);
  if (disp == NULL)
  {
    ESP_LOGE(TAG, "Failed to add display to LVGL");
    return;
  }

  // Set up FPS monitoring callback on the display driver
  fps_monitor_setup_callback(disp);

  printf("LVGL initialized successfully!\n");
}

/* Initialize display (LCD + LVGL) */
void init_display(void)
{
  init_lcd_display();
  init_lvgl_display();
}

/* Simple LVGL demo */
void lvgl_demo(void)
{
  /* Create a button - positioned below the temperature chart */
  animated_btn = lv_btn_create(lv_scr_act());
  lv_obj_set_pos(animated_btn, 25, 150); // Position below the chart
  lv_obj_set_size(animated_btn, 120, 50);

  /* Create a label on the button */
  lv_obj_t *label = lv_label_create(animated_btn);
  lv_label_set_text(label, "Hello LVGL!");
  lv_obj_center(label);

  /* Create another label - positioned below button */
  lv_obj_t *info_label = lv_label_create(lv_scr_act());
  lv_label_set_text(info_label, "ESP32-S3 + LilyGo T-Display");
  lv_obj_set_pos(info_label, 10, 160); // Centered horizontally, below button

  /* Create a counter label - positioned lower on the tall display */
  lv_obj_t *counter_label = lv_label_create(lv_scr_act());
  lv_label_set_text(counter_label, "Counter: 0");
  lv_obj_set_pos(counter_label, 10, 200); // Further down on the 320-pixel tall display

  /* Create temperature display label */
  temp_label = lv_label_create(lv_scr_act());
  lv_label_set_text(temp_label, "Temp: --°C");
  lv_obj_set_pos(temp_label, 10, 280); // Position below FPS label

  /* Create temperature chart */
  temp_chart = lv_chart_create(lv_scr_act());
  lv_obj_set_pos(temp_chart, 40, 10);    // Position above the animated button
  lv_obj_set_size(temp_chart, 120, 120); // Chart size
  lv_chart_set_type(temp_chart, LV_CHART_TYPE_LINE);
  lv_chart_set_range(temp_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 1000); // 0-100°C (multiplied by 10)
  lv_chart_set_point_count(temp_chart, 0);                          // Start with no points
  lv_chart_set_axis_tick(temp_chart, LV_CHART_AXIS_PRIMARY_Y, 5, 2, 5, 3, true, 20);

  /* Create chart series */
  temp_series = lv_chart_add_series(temp_chart, lv_palette_main(LV_PALETTE_RED), LV_CHART_AXIS_PRIMARY_Y);

  /* Create FPS display label */
  fps_label = lv_label_create(lv_scr_act());
  lv_label_set_text(fps_label, "FPS: 0");
  lv_obj_set_pos(fps_label, 10, 240); // Position below other labels

  /* Initialize temperature sensor */
  temp_sensor_init();

  /* Start temperature display update timer (update every 1000ms) */
  temp_update_timer = lv_timer_create(temp_update_cb, 1000, NULL);

  /* Start FPS display update timer (update every 500ms) */
  fps_update_timer = lv_timer_create(fps_update_cb, 500, NULL);

  /* Start animation timer for the button (move left and right) */
  lv_timer_create(button_animation_cb, 16, NULL); // ~60 FPS animation

  /* Start FPS monitoring */
  fps_monitor_start();
}

// Animation callback for button movement
static void button_animation_cb(lv_timer_t *timer)
{
  static int x_pos = 25;
  static int direction = 1; // 1 = right, -1 = left

  // Move button
  x_pos += direction * 2;

  // Bounce at edges
  if (x_pos <= 0 || x_pos >= 50)
  { // 170 - 120 = 50px max movement
    direction = -direction;
  }

  lv_obj_set_pos(animated_btn, x_pos, 150);
}
