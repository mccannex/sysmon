/**
 * @file sysmon_json.c
 * @brief JSON creation functions for sysmon HTTP endpoints.
 *
 * This file implements all JSON builder functions used to generate responses
 * for the sysmon HTTP API endpoints.
 */

// Project-specific includes
#include "sysmon_json_direct.h"
#include "sysmon.h"
#include "sysmon_utils.h"

// System includes
#include <stdbool.h>
#include <inttypes.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <time.h>

// ESP-IDF includes
#include "esp_err.h"
//#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_clk_tree.h"
#include "soc/clk_tree_defs.h"
#include "esp_partition.h"
#include "esp_flash.h"
#include "nvs_flash.h"
#include "esp_image_format.h"
#include "freertos/task.h"

// Logger tag for this module
static const char *LOG_TAG = "sysmon_json";

// ============================================================================
// Internal Helper Functions (Build Sub-components)
// ============================================================================

#define SIZE_CHUNK_BUFFER 256
char _chunk_buffer[SIZE_CHUNK_BUFFER];

static esp_err_t  _send_response(httpd_req_t *request, char * chunk, char * portion)
{
    esp_err_t result = ESP_OK;
    // check adding this portion does not exceed buffer size
    // if it does send it as a chunk and clear it
    // works for any length of portion > SIZE_CHUNK_BUFFER
    // because it flushes existing chunk and then sends all of portion
    // then add the portion unless it in itself is bigger than the buffer so send it as is
    if ((strlen(chunk) + strlen (portion)) >= SIZE_CHUNK_BUFFER)
    {
        ESP_LOGD(LOG_TAG,"Sending chunk - %s",chunk);
        // portion may be >= SIZE_CHUNK_BUFFER and strlen(chunk) == 0 because previous _send_response caused chunk to be sent
        // sending a 0 length string closes httpd_resp_sendstr_chunk maybe prematurely 
        if (strlen(chunk) != 0) result = httpd_resp_sendstr_chunk (request, chunk);
        chunk[0] = 0;
    }
    if (strlen(portion) >= SIZE_CHUNK_BUFFER){
        ESP_LOGD(LOG_TAG,"Sending chunk - %s",chunk);
        result = httpd_resp_sendstr_chunk (request, portion);
    }
    else
    {
    strcat (chunk, portion);
    }
    return (result);
}

static esp_err_t  _send_response_as_float(httpd_req_t *request, char * chunk, float value, bool leading_comma){
    char _tValue[25];
    esp_err_t result = ESP_OK;
    _tValue[0] = 0;
    if (leading_comma) result =_send_response(request, _chunk_buffer, ",");
    snprintf(_tValue, 25,"%5.2f",value);
    result |= _send_response(request, _chunk_buffer, _tValue);
    return result;
 
}

static esp_err_t  _send_response_as_int(httpd_req_t *request, char * chunk, int value){
    char _tValue[25];
    esp_err_t result = ESP_OK;
    _tValue[0] = 0;
    snprintf(_tValue, 25,"%d",value);
    _send_response(request, _chunk_buffer, _tValue);
    return result;
     
}

static esp_err_t  _send_response_within_quotes(httpd_req_t *request, char * chunk, char * portion)
{
    esp_err_t result = ESP_OK;
    result = _send_response(request, _chunk_buffer, "\"");
    result |= _send_response(request, _chunk_buffer, portion);
    result |= _send_response(request, _chunk_buffer, "\"");
    return result;
}

static esp_err_t _send_response_object_start(httpd_req_t *request, char * chunk, char * field)
{
    esp_err_t result = ESP_OK;
    result = _send_response(request, _chunk_buffer, "\"");
    result |= _send_response(request, _chunk_buffer, field);
    result |= _send_response(request, _chunk_buffer, "\":");
    return result;
}

static esp_err_t  _send_response_field_with_int(httpd_req_t *request, char * chunk, char * field, int value, bool leading_comma)
{
    char _tValue[25];
    _tValue[0] = 0;
    esp_err_t result = ESP_OK;
    if (leading_comma) result =_send_response(request, _chunk_buffer, ",");
    result |= _send_response_object_start(request, chunk, field);
    snprintf(_tValue, 25,"%d",value);
    result |= _send_response(request, _chunk_buffer, _tValue);
    return result;
}

static esp_err_t  _send_response_field_with_float(httpd_req_t *request, char * chunk, char * field, double value, bool leading_comma)
{
    char _tValue[25];
    _tValue[0] = 0;
    esp_err_t result = ESP_OK;
    if (leading_comma) result =_send_response(request, _chunk_buffer, ",");
    result |= _send_response_object_start(request, chunk, field);
    snprintf(_tValue, 25,"%5.2f",value);
    result |= _send_response(request, _chunk_buffer, _tValue);
    return result;
}

static esp_err_t  _send_response_field_with_string(httpd_req_t *request, char * chunk, char * field, char * value, bool leading_comma)
{
    esp_err_t result = ESP_OK;
    if (leading_comma) result =_send_response(request, _chunk_buffer, ",");
    result |= _send_response_object_start(request, chunk, field);
    result |= _send_response(request, _chunk_buffer, "\"");
    result |= _send_response(request, _chunk_buffer, value);
    result |= _send_response(request, _chunk_buffer, "\"");
    return result;
}

static esp_err_t  _send_response_field_with_null(httpd_req_t *request, char * chunk, char * field, bool leading_comma)
{
    esp_err_t result = ESP_OK;
    if (leading_comma) result =_send_response(request, _chunk_buffer, ",");
    result |= _send_response_object_start(request, chunk, field);
    result |= _send_response(request, _chunk_buffer, "null");
    return result;
}

// ============================================================================
// Public API Functions (Endpoint Handlers)
// ============================================================================

/**
 * @brief send task metadata JSON string as request response for all monitored tasks.
 *
 * @return esp_err_t
 *
 * Details:
 *   - Iterates over all known tasks, skipping inactive or missing entries.
 *   - For each active task, emits static task metadata: core, priority, stack sizes.
 *   - Top-level dictionary keys are task names, values are per-task metadata objects.
 */
esp_err_t _create_tasks_json_direct(httpd_req_t *request)
{
    ESP_LOGD(LOG_TAG,"Starting _create_tasks_json");

    _chunk_buffer[0] = 0;                                                           // clear to start
    _send_response(request, _chunk_buffer, "{");                                    // open json object for all tasks

    for (int i = 0; i < self.task_capacity; i++)
    {

        // Defensive skip for inactive or missing tasks.
        if (!self.tasks || !self.tasks[i].is_active)
        {
            continue;
        }

        int read_index = (self.tasks[i].write_index - 1 + CONFIG_SYSMON_SAMPLE_COUNT) % CONFIG_SYSMON_SAMPLE_COUNT;

        // Use display name for JSON key (renames "main" to "app_main")
        const char *display_name = _get_task_display_name(self.tasks[i].task_name);
        if (i != 0) _send_response(request, _chunk_buffer, ",");                             // need , to sperate list in for loop 1st one does not send , subsequent ones do
        _send_response_object_start(request, _chunk_buffer, (char *)display_name);          // send json object start for next task

        _send_response(request, _chunk_buffer, "{");                                        // open json object for task details
        _send_response_field_with_int(request, _chunk_buffer, "core", self.tasks[i].core_id, false);
        _send_response_field_with_int(request, _chunk_buffer, "prio", self.tasks[i].current_priority, true);
        _send_response_field_with_int(request, _chunk_buffer, "stackSize", self.tasks[i].stack_size_bytes, true);

         // calculate stack details to send
        uint32_t stack_bytes = self.tasks[i].stack_usage_bytes_history[read_index];
        double stack_pct   = (double)self.tasks[i].stack_usage_percent_history[read_index];

        _send_response_field_with_int(request, _chunk_buffer, "stackUsed", stack_bytes, true);
        _send_response_field_with_float(request, _chunk_buffer, "stackUsedPct", stack_pct, true);

        // Only include stackRemaining if stack & stackPct are nonzero
        if (stack_bytes > 0.0 && stack_pct > 0.0)
        {
            int stack_remaining_bytes = self.tasks[i].stack_high_water_mark * sizeof(StackType_t);
            _send_response_field_with_int(request, _chunk_buffer, "stackRemaining", stack_remaining_bytes, true);
        }

        _send_response(request, _chunk_buffer, "}");                                            // close json object for task details

    }
    _send_response(request, _chunk_buffer, "}");                                                // close json object for all tasks

    // send last chunk if anything and then end of chunks
    ESP_LOGD(LOG_TAG,"Sending chunk - %s",_chunk_buffer);
    httpd_resp_sendstr_chunk (request, _chunk_buffer);
    httpd_resp_sendstr_chunk (request, NULL);
    _chunk_buffer[0] = 0;

    return ESP_OK;
}

/**
 * @brief send JSON string as request response for tracing task usage history for all monitored tasks.
 *
 * @return esp_err_t
 *
 * Details:
 *   - Each key (task name) maps to an object with "cpu" and "stack" arrays.
 *   - "cpu" array contains CPU usage percent samples over time (rounded to 1 decimal place).
 *   - "stack" array contains stack usage in bytes samples over time (only for registered tasks).
 *   - Only active, known tasks included.
 *   - Array order is oldest-to-newest based on cyclic buffer logic.
 */
esp_err_t _create_history_json_direct(httpd_req_t *request)
{
    ESP_LOGD(LOG_TAG,"Starting create_history_json");

    _chunk_buffer[0] = 0;                                                               // clear to start
    _send_response(request, _chunk_buffer, "{");                                        // open json object for all history

    for (int i = 0; i < self.task_capacity; i++)
    {
        if (!self.tasks || !self.tasks[i].is_active)
        {
            continue;
        }

        if (i != 0) _send_response(request, _chunk_buffer, ",");                            // need , to sperate list in for loop 1st one does not send , subsequent ones do
        char *display_name = (char *)_get_task_display_name(self.tasks[i].task_name);
        _send_response_object_start(request, _chunk_buffer, display_name);
        _send_response(request, _chunk_buffer, "{");                                        // open json object for each task history details
        // find if task registered for deciding whether to send stack history
        bool is_registered = (self.tasks[i].stack_size_bytes > 0U);

        _send_response_object_start(request, _chunk_buffer, "cpu");
        _send_response(request, _chunk_buffer, "[");                                        // open json object for history/<task>/cpu array details
    // Start from current write index (oldest sample). and do cpu first
        int read_index = self.tasks[i].write_index;
        for (int j = 0; j < CONFIG_SYSMON_SAMPLE_COUNT; j++)
        {
            if (j != 0) _send_response(request, _chunk_buffer, ",");                        // need , to sperate list in for loop 1st one does not send , subsequent ones do
            // Round CPU usage to 2 decimal place to reduce JSON size
            float cpu_raw = self.tasks[i].usage_percent_history[read_index];
            double cpu_rounded = round(cpu_raw * 100.0) / 100.0;
            _send_response_as_float(request, _chunk_buffer, cpu_rounded, false);
            read_index = (read_index + 1) % CONFIG_SYSMON_SAMPLE_COUNT;
        }
        _send_response(request, _chunk_buffer, "]");                                        // close json object for history/<task>/cpu array details

        if (is_registered)
        {
            _send_response(request, _chunk_buffer, ",");
            _send_response_object_start(request, _chunk_buffer, "stack");
            _send_response(request, _chunk_buffer, "[");                                    // open json object for history/<task>/stack array details
    // Start from current write index (oldest sample). and do task second
            int read_index = self.tasks[i].write_index;
            for (int j = 0; j < CONFIG_SYSMON_SAMPLE_COUNT; j++)
            {
                if (j != 0) _send_response(request, _chunk_buffer, ",");
                _send_response_as_int(request, _chunk_buffer, self.tasks[i].stack_usage_bytes_history[read_index]);
                read_index = (read_index + 1) % CONFIG_SYSMON_SAMPLE_COUNT;
            }
            _send_response(request, _chunk_buffer, "]");                                    // close json object for history/<task>/stack array details
        }

        _send_response(request, _chunk_buffer, "}");                                    // open json object for summary details
    }
     _send_response(request, _chunk_buffer, "}");                                    // open json object for summary details

    // send last chunk if anything and then end of chunks
    ESP_LOGD(LOG_TAG,"Sending chunk - %s",_chunk_buffer);
    httpd_resp_sendstr_chunk (request, _chunk_buffer);
    httpd_resp_sendstr_chunk (request, NULL);
    _chunk_buffer[0] = 0;

 
    return ESP_OK;
}

/**
 * @brief Send a complete telemetry JSON object as request response summarizing CPU/memory and current registered task usage.
 *
 * @return esp_err_t
 *
 * Details:
 *   - Produces a two-level structure:
 *       root->summary: {cpu, mem}, root->current: {task current usages}
 *   - 'cpu' includes overall percent + per-core array.
 *   - 'mem' summary embeds DRAM and (if present) PSRAM details.
 */
esp_err_t _create_telemetry_json_direct(httpd_req_t *request)
{
    ESP_LOGD(LOG_TAG,"Starting _create_telemetry_json");
    _chunk_buffer[0] = 0;                                                       // clear to start
    _send_response(request, _chunk_buffer, "{");                                 // open json object for all telemetry

    int read_index = (self.series_write_index - 1 + CONFIG_SYSMON_SAMPLE_COUNT) % CONFIG_SYSMON_SAMPLE_COUNT;

    _send_response_object_start(request, _chunk_buffer, "summary");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for summary details

    _send_response_object_start(request, _chunk_buffer, "cpu");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for summary/cpu details
    // Round CPU overall to 2 decimal places (XX.XX%)
    float overall_raw = self.cpu_overall_percent[read_index];
    double overall_rounded = round(overall_raw * 100.0) / 100.0;
    _send_response_field_with_float(request, _chunk_buffer, "overall", overall_rounded, false);
    // Round CPU core percentages to 2 decimal places (XX.XX%)
    float core0_raw = self.cpu_core_percent[0][read_index];
    float core1_raw = self.cpu_core_percent[1][read_index];
    double core0_rounded = round(core0_raw * 100.0) / 100.0;
    double core1_rounded = round(core1_raw * 100.0) / 100.0;
    _send_response(request, _chunk_buffer, ",");
    _send_response_object_start(request, _chunk_buffer, "cores");
    _send_response(request, _chunk_buffer, "[");                                    // open json object for summary/cpu/cores details
    _send_response_as_float(request, _chunk_buffer, core0_rounded, false);
    _send_response_as_float(request, _chunk_buffer, core1_rounded, true);
    _send_response(request, _chunk_buffer, "]");                                    // close json object for summary/cpu/cores details
    _send_response(request, _chunk_buffer, "}");                                    // close json object for summary/cpu details

    _send_response(request, _chunk_buffer, ",");                                    // open json object for summary/mem
    _send_response_object_start(request, _chunk_buffer,"mem");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for summary/mem/dram details
    _send_response_object_start(request, _chunk_buffer,"dram");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for summary/mem/dram details
    _send_response_field_with_int(request, _chunk_buffer, "free", self.dram_free[read_index], false);
    _send_response_field_with_int(request, _chunk_buffer, "largest", self.dram_largest_block[read_index], true);
    _send_response_field_with_int(request, _chunk_buffer, "total", self.dram_total[read_index], true);
    _send_response_field_with_float(request, _chunk_buffer, "usedPct", self.dram_used_percent[read_index], true);
    _send_response(request, _chunk_buffer, "}");                                    // close json object for summary/mem/dram details
    _send_response(request, _chunk_buffer, ",");
    _send_response_object_start(request, _chunk_buffer,"psram");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for ummary/mem/psram details
    _send_response_field_with_int(request, _chunk_buffer, "free", self.psram_free[read_index], false);
    _send_response_field_with_int(request, _chunk_buffer, "total", self.psram_total[read_index], true);
    _send_response_field_with_float(request, _chunk_buffer, "usedPct", self.psram_used_percent[read_index], true);
    _send_response(request, _chunk_buffer, ",");
    _send_response_object_start(request, _chunk_buffer,"present");
    if (self.psram_seen == true) _send_response(request, _chunk_buffer, "true");
    if (self.psram_seen == false) _send_response(request, _chunk_buffer, "false");
    _send_response(request, _chunk_buffer, "}");                                    // close json object for summary/mem/present details
    _send_response(request, _chunk_buffer, "}");                                    // close json object for summary/mem details

     // WiFi RSSI (signal strength)
     int8_t rssi = 0;
    _send_response(request, _chunk_buffer, ",");                                    // send json object for summary/wifiRssi details
     esp_err_t rssi_err = _get_wifi_rssi(&rssi);
    if (rssi_err == ESP_OK) _send_response_field_with_int(request, _chunk_buffer, "wifiRssi", rssi, false);
    if (rssi_err != ESP_OK) _send_response_field_with_null(request, _chunk_buffer, "wifiRssi", false);

    _send_response(request, _chunk_buffer, "}");                                    // close json object for summary


    // Current task usage
    _send_response(request, _chunk_buffer, ",");
    _send_response_object_start(request, _chunk_buffer,"current");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for current details
    for (int i = 0; i < self.task_capacity; i++)
    {
        if (!self.tasks || !self.tasks[i].is_active)
        {
            continue;
        }

        int read_index = (self.tasks[i].write_index - 1 + CONFIG_SYSMON_SAMPLE_COUNT) % CONFIG_SYSMON_SAMPLE_COUNT;
        if (i != 0) _send_response(request, _chunk_buffer, ",");                            // need , to sperate list in for loop 1st one does not send , subsequent ones do
//         c2JSON *task_obj = c2JSON_CreateObject();
    // Use display name for JSON key (renames "main" to "app_main")
        char *display_name = (char *) _get_task_display_name(self.tasks[i].task_name);
        _send_response_object_start(request, _chunk_buffer,display_name);
        _send_response(request, _chunk_buffer, "{");                                        // open json object for current/<task> details
        // calculate details
        float cpu_raw = self.tasks[i].usage_percent_history[read_index];
        double cpu_rounded = round(cpu_raw * 100.0) / 100.0;
        int stack_bytes = self.tasks[i].stack_usage_bytes_history[read_index];
        double stack_pct   = (double)self.tasks[i].stack_usage_percent_history[read_index];
        _send_response_field_with_float(request, _chunk_buffer, "cpu", cpu_rounded, false);
        _send_response_field_with_int(request, _chunk_buffer, "stack", stack_bytes, true);
        _send_response_field_with_float(request, _chunk_buffer, "stackPct", stack_pct, true);
        // Only include stackRemaining if stack & stackPct are nonzero
        if (stack_bytes > 0.0 && stack_pct > 0.0)
            {
                uint32_t stack_remaining_bytes = self.tasks[i].stack_high_water_mark * sizeof(StackType_t);
                _send_response_field_with_int(request, _chunk_buffer, "stackRemaining", stack_remaining_bytes, true);
            }
        _send_response(request, _chunk_buffer, "}");                                        // close json object for current/<task> details
    }
    _send_response(request, _chunk_buffer, "}");                                            // open json object for current details

    _send_response(request, _chunk_buffer, "}");                                            // open json object for telemetry details
 
    // send last chunk if anything and then end of chunks
    ESP_LOGD(LOG_TAG,"Sending chunk - %s",_chunk_buffer);
    httpd_resp_sendstr_chunk (request, _chunk_buffer);
    httpd_resp_sendstr_chunk (request, NULL);
    _chunk_buffer[0] = 0;
 
    return ESP_OK;
}

/**
 * @brief send hardware information JSON object as request response with static chip and system info.
 *
 * @return esp_err
 *
 * Details:
 *   - Retrieves static hardware information that doesn't change during execution.
 *   - Includes chip model, revision, cores, features.
 *   - Includes ESP-IDF version, build info, memory totals.
 *   - All allocations checked for robustness.
 */
esp_err_t _create_hardware_json_direct(httpd_req_t *request)
{
    ESP_LOGD(LOG_TAG,"Starting _create_hardware_json");
     _chunk_buffer[0] = 0;                                                           // clear to start
    _send_response(request, _chunk_buffer, "{");                                    // open json object for all hardware

    // Chip information
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);


    _send_response_object_start(request, _chunk_buffer, "chip");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for chip details
    // Chip model string
    char *model_str = "Unknown";
    switch (chip_info.model)
    {
        case CHIP_ESP32:
            model_str = "ESP32";
            break;
        case CHIP_ESP32S2:
            model_str = "ESP32-S2";
            break;
        case CHIP_ESP32S3:
            model_str = "ESP32-S3";
            break;
        case CHIP_ESP32C3:
            model_str = "ESP32-C3";
            break;
        case CHIP_ESP32C2:
            model_str = "ESP32-C2";
            break;
        case CHIP_ESP32C6:
            model_str = "ESP32-C6";
            break;
        case CHIP_ESP32H2:
            model_str = "ESP32-H2";
            break;
        case CHIP_ESP32P4:
            model_str = "ESP32-P4";
            break;
        case CHIP_ESP32C61:
            model_str = "ESP32-C61";
            break;
        case CHIP_ESP32C5:
            model_str = "ESP32-C5";
            break;
        case CHIP_POSIX_LINUX:
            model_str = "POSIX-Linux";
            break;
        default:
            model_str = "Unknown";
            break;
    }
    _send_response_field_with_string(request, _chunk_buffer, "model", model_str, false);
    _send_response_field_with_int(request, _chunk_buffer, "revision", chip_info.revision, true);
    _send_response_field_with_int(request, _chunk_buffer, "cores", chip_info.cores, true);
    // Get PSRAM size for variant determination (needed before variant check)
    uint32_t psram_total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    // Determine chip variant (e.g., ESP32-S3R8, ESP32-S3FN8)
    char *variant_str = (char *)_determine_chip_variant(&chip_info, psram_total);
    if (variant_str != NULL) _send_response_field_with_string(request, _chunk_buffer, "variant", variant_str, true);
    // Get current CPU frequency in MHz using ESP-IDF 5+ clock tree API
    // According to ESP-IDF 5+ docs: https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/clk_tree.html
    uint32_t cpu_freq_hz = 0;
    esp_err_t freq_err = esp_clk_tree_src_get_freq_hz(SOC_MOD_CLK_CPU, ESP_CLK_TREE_SRC_FREQ_PRECISION_CACHED, &cpu_freq_hz);
    uint32_t cpu_freq_mhz = 0;
    if (freq_err == ESP_OK && cpu_freq_hz > 0) cpu_freq_mhz = cpu_freq_hz / 1000000;
    _send_response_field_with_int(request, _chunk_buffer, "cpuFreqMHz", cpu_freq_mhz, true);
    // Chip features
    int _first_feature = 0;                                                     // not sent anything in the array
    _send_response(request, _chunk_buffer, ",");                                // need , to sperate list
    _send_response_object_start(request,_chunk_buffer,"features");
    _send_response(request, _chunk_buffer, "[");                                // open json object for all features array
    if (chip_info.features & CHIP_FEATURE_EMB_FLASH)
        {
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response_within_quotes(request, _chunk_buffer, "Embedded Flash");
        }
    if (chip_info.features & CHIP_FEATURE_WIFI_BGN)
        {
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response_within_quotes(request, _chunk_buffer, "WiFi 2.4GHz");
        }
    if (chip_info.features & CHIP_FEATURE_BLE)
        {
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response_within_quotes(request, _chunk_buffer, "Bluetooth LE");
        }
    if (chip_info.features & CHIP_FEATURE_BT)
        {
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response_within_quotes(request, _chunk_buffer, "Bluetooth Classic");
        }
    if (chip_info.features & CHIP_FEATURE_IEEE802154)
        {
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response_within_quotes(request, _chunk_buffer, "IEEE 802.15.4");
        }
    if (chip_info.features & CHIP_FEATURE_EMB_PSRAM)
        {
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response_within_quotes(request, _chunk_buffer, "Embedded PSRAM");
        }
    _send_response(request,_chunk_buffer, "]");                                                             // Close chip/features array
    _send_response(request,_chunk_buffer, "}");                                                             // Close chip/features

    // Memory information (totals are static)
    _send_response(request, _chunk_buffer, ",");
    _send_response_object_start(request, _chunk_buffer, "memory");
    _send_response(request, _chunk_buffer, "{");                                                            // open json object for memory details
    uint32_t dram_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    _send_response_field_with_int(request, _chunk_buffer, "dramTotal", dram_total, false);
    if (psram_total > 0U)
    {
        _send_response_field_with_int(request, _chunk_buffer, "psramTotal", psram_total, true);
        // PSRAM speed from config (static value)
        // CONFIG_SPIRAM_SPEED is only available when PSRAM is enabled in sdkconfig
        // The #ifdef guard is intentional - this config option may not exist if PSRAM is disabled
#ifdef CONFIG_SPIRAM_SPEED
        _send_response_field_with_int(request, _chunk_buffer, "psramSpeed", CONFIG_SPIRAM_SPEED, true);
#endif
    }
    else
    {
        _send_response_field_with_int(request, _chunk_buffer, "psramTotal", 0, true);
    }
    _send_response(request,_chunk_buffer, "}");                                                        // Close memory

    // System information
    _send_response(request, _chunk_buffer, ",");                                                    // need , to sperate list
    _send_response_object_start(request, _chunk_buffer, "system");
    _send_response(request, _chunk_buffer, "{");                                                    // open json object for system details
    char *idf_version = (char *)esp_get_idf_version();
    _send_response_field_with_string(request, _chunk_buffer, "idfVersion", idf_version, false);
    // Compile time
    char compile_time[64];
    snprintf(compile_time, sizeof(compile_time), "%s %s", __DATE__, __TIME__);
    _send_response_field_with_string(request, _chunk_buffer, "compileTime", compile_time, true);
    // Boot time - show current date/time as ESP32 sees it
    // Format matches compile time: "MMM DD YYYY HH:MM:SS" (e.g., "Nov 11 2025 02:17:56")
    time_t now = time(NULL);
    char boot_time_str[64];
    if (now > 0)
    {
        struct tm timeinfo;
        if (localtime_r(&now, &timeinfo) != NULL)
        {
            strftime(boot_time_str, sizeof(boot_time_str), "%b %d %Y %H:%M:%S", &timeinfo);
        }
        else
        {
            snprintf(boot_time_str, sizeof(boot_time_str), "Time not available");
        }
    }
    else
    {
        snprintf(boot_time_str, sizeof(boot_time_str), "Time not set");
    }
    _send_response_field_with_string(request, _chunk_buffer, "bootTime", boot_time_str, true);
    _send_response(request,_chunk_buffer, "}");                                                        // Close system

     // Partition information
    _send_response(request, _chunk_buffer, ",");                                                // need , to sperate list
    _send_response_object_start(request, _chunk_buffer, "partitions");
    _send_response(request, _chunk_buffer, "[");                                               // open json object for partition details
 
    esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, 
                                                     ESP_PARTITION_SUBTYPE_ANY, 
                                                     NULL);
    _first_feature = 0;
    uint32_t total_partition_size = 0;
    while (it != NULL)
    {
        const esp_partition_t *part = esp_partition_get(it);
        if (part == NULL)
        {
            it = esp_partition_next(it);
            continue;
        }

        // Skip system partitions that don't need to be displayed
        // phy_init is a system partition for PHY initialization data
        // Note: part->label is a char array, not a pointer, so we can compare directly
        if (strcmp(part->label, "phy_init") == 0)
        {
            it = esp_partition_next(it);
            continue;
        }

        total_partition_size += part->size;                                                 // sum for later use
        if (_first_feature != 0) _send_response(request, _chunk_buffer, ",");
        _first_feature++;
        _send_response(request, _chunk_buffer, "{");                                       // open json object for task details
        _send_response_field_with_string(request, _chunk_buffer, "label", (char*)part->label, false);
        _send_response_field_with_int(request, _chunk_buffer, "type", part->type, true);
        _send_response_field_with_int(request, _chunk_buffer, "address", part->address, true);
        _send_response_field_with_int(request, _chunk_buffer, "size", part->size, true);
        // Get usage statistics if available
        uint32_t used_bytes = 0;
        uint32_t free_bytes = 0;
        bool usage_available = _get_partition_usage(part, &used_bytes, &free_bytes);
        
        _send_response(request, _chunk_buffer, ",");                                    // need , to sperate list
        _send_response_object_start(request, _chunk_buffer,"usageAvailable");
        if (usage_available)
            {
            _send_response(request, _chunk_buffer, "true");
            _send_response_field_with_int(request, _chunk_buffer, "used", used_bytes, true);
            _send_response_field_with_int(request, _chunk_buffer, "free", free_bytes, true);
            if (part->size > 0)
                {
                double used_pct = ((double)used_bytes / (double)part->size) * 100.0;
                _send_response_field_with_float(request, _chunk_buffer, "usedPct", used_pct, true);
                }
            }
        else
            {
            _send_response(request, _chunk_buffer, "false");
            }
        it = esp_partition_next(it);
        _send_response(request, _chunk_buffer, "}");                                    // close json object for partition details
    }
    esp_partition_iterator_release(it);
    _send_response(request, _chunk_buffer, "]");                                        // close json array for partitions

    // Calculate flash summary (total flash size and unused space)
    uint32_t total_flash_size = 0;
    esp_err_t flash_ret = esp_flash_get_size(NULL, &total_flash_size);
    if (flash_ret != ESP_OK)
        {
        ESP_LOGE(LOG_TAG, "esp_flash_get_size() failed: %s (0x%x). Flash summary unavailable.", 
                 esp_err_to_name(flash_ret), flash_ret);
        total_flash_size = 0;
        }
    if (total_flash_size > 0)
        {
        uint32_t unused_flash = total_flash_size - total_partition_size;
        
        _send_response(request, _chunk_buffer, ",");                                    // need , to sperate list
        _send_response_object_start(request, _chunk_buffer, "flashSummary");
        _send_response(request, _chunk_buffer, "{");                                    // open json object for flashSummary details
        _send_response_field_with_int(request, _chunk_buffer, "totalFlash", total_flash_size, false);
        _send_response_field_with_int(request, _chunk_buffer, "totalPartitions", total_partition_size, true);
        _send_response_field_with_int(request, _chunk_buffer, "unused", unused_flash, true);
        if (total_flash_size > 0)
            {
            double unused_pct = ((double)unused_flash / (double)total_flash_size) * 100.0;
            double partitions_pct = ((double)total_partition_size / (double)total_flash_size) * 100.0;
            _send_response_field_with_float(request, _chunk_buffer, "unusedPct", unused_pct, true);
            _send_response_field_with_float(request, _chunk_buffer, "partitionsPct", partitions_pct, true);
            }
        else
            {
            _send_response_field_with_float(request, _chunk_buffer, "unusedPct", 0, true);
            _send_response_field_with_float(request, _chunk_buffer, "partitionsPct", 0, true);
            }
        _send_response(request, _chunk_buffer, "}");                                    // close json object for flashSummary
        }

    // WiFi information
    _send_response(request, _chunk_buffer, ",");                                    // need , to sperate list
    _send_response_object_start(request, _chunk_buffer, "wifi");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for wifi details

    // Get WiFi SSID
    char ssid_buffer[33] = { 0 };
    esp_err_t ssid_err = _get_wifi_ssid(ssid_buffer, sizeof(ssid_buffer));
    if (ssid_err == ESP_OK)
        {
        _send_response_field_with_string(request, _chunk_buffer, "ssid", ssid_buffer, false);
        }
        else
        {
        _send_response_field_with_string(request, _chunk_buffer, "ssid", "Not Connected", false);
        }

    // Get WiFi RSSI
        int8_t rssi = 0;
        esp_err_t rssi_err = _get_wifi_rssi(&rssi);
        if (rssi_err == ESP_OK)
        {
            _send_response_field_with_int(request, _chunk_buffer, "rssi", rssi, true);
        }
        else
        {
            _send_response_field_with_null(request, _chunk_buffer, "rssi", true);
        }

    // Get WiFi IP address
        char ip_buffer[16] = { 0 };
        esp_err_t ip_err = _get_wifi_ip_info(ip_buffer, sizeof(ip_buffer));
        if (ip_err == ESP_OK)
        {
            _send_response_field_with_string(request, _chunk_buffer, "ip", ip_buffer, true);
        }
        else
        {
            _send_response_field_with_string(request, _chunk_buffer, "ip", "N/A", true);
        }

    // HTTP server port
        _send_response_field_with_int(request, _chunk_buffer, "port", CONFIG_SYSMON_HTTPD_SERVER_PORT, true);

        _send_response(request, _chunk_buffer, "}");                                    // close json object for wifi

    // Configuration section for frontend
    _send_response(request, _chunk_buffer, ",");                                    // need , to sperate list
    _send_response_object_start(request, _chunk_buffer, "config");
    _send_response(request, _chunk_buffer, "{");                                    // open json object for config details

    _send_response_field_with_int(request, _chunk_buffer, "cpuSamplingIntervalMs", CONFIG_SYSMON_CPU_SAMPLING_INTERVAL_MS, false);

    _send_response_field_with_int(request, _chunk_buffer, "sampleCount", CONFIG_SYSMON_SAMPLE_COUNT, true);
    _send_response(request, _chunk_buffer, "}");                                    // close json object for config

    _send_response(request, _chunk_buffer, "}");                                 // close json object for all hardware

    // send last chunk if anything and then end of chunks
    ESP_LOGD(LOG_TAG,"Sending chunk - %s",_chunk_buffer);
    httpd_resp_sendstr_chunk (request, _chunk_buffer);
    httpd_resp_sendstr_chunk (request, NULL);
    _chunk_buffer[0] = 0;

    return ESP_OK;
}
