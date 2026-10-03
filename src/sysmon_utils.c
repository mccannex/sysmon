/**
 * @file sysmon_utils.c
 * @brief Utility functions for sysmon HTTP module.
 *
 * This file implements utility functions used across the sysmon HTTP
 * subsystem for content type detection, task name formatting, and JSON
 * cleanup operations.
 */

// System includes
#include <stdarg.h>
#include <string.h>
#include <stdio.h>

// Project-specific includes
#include "sysmon_utils.h"

// ESP-IDF includes
#if defined (CONFIG_SYSMON_USE_CJSON_LIBRARY)
#include "cJSON.h"
#endif
// #include "esp_log.h"
// #include "esp_wifi.h"
// #include "esp_netif.h"
// #include "esp_system.h"
// #include "nvs_flash.h"
// #include "esp_chip_info.h"
// #include "esp_partition.h"

// Logger tag for this module
static const char *LOG_TAG = "sysmon_utils";

/**
 * @brief Get display name for a task, renaming "main" to "app_main" for clarity.
 *
 * @param task_name Original task name.
 * @return Display name for the task.
 */
const char *_get_task_display_name(const char *task_name)
{
    // Rename "main" task to "app_main" to make it clear this is the initialization task
    if (task_name != NULL && strcmp(task_name, "main") == 0)
    {
        return "app_main";
    }
    return task_name;
}

/**
 * @brief Determine content type from URI path.
 *
 * @param uri URI path string.
 * @return Content type string based on URI extension.
 */
const char *_get_content_type_from_uri(const char *uri)
{
    if (uri == NULL)
    {
        return "application/octet-stream";
    }

    // Root URI is HTML
    if (strcmp(uri, "/") == 0)
    {
        return "text/html; charset=utf-8";
    }

    // Check file extension
    size_t uri_len = strlen(uri);
    if (uri_len >= 4 && strcmp(uri + uri_len - 4, ".css") == 0)
    {
        return "text/css; charset=utf-8";
    }
    if (uri_len >= 3 && strcmp(uri + uri_len - 3, ".js") == 0)
    {
        return "application/javascript; charset=utf-8";
    }

    // Default fallback
    return "application/octet-stream";
}

#if defined (CONFIG_SYSMON_USE_CJSON_LIBRARY)
/**
 * @brief Clean up multiple cJSON objects.
 *
 * @param first First cJSON object to delete (required).
 * @param ... Additional cJSON objects to delete, terminated by NULL.
 *
 * Deletes all provided cJSON objects. Safe to call with NULL pointers.
 */
void _json_cleanup(cJSON *first, ...)
{
    if (first != NULL)
    {
        cJSON_Delete(first);
    }

    va_list args;
    va_start(args, first);
    cJSON *item = va_arg(args, cJSON *);
    while (item != NULL)
    {
        cJSON_Delete(item);
        item = va_arg(args, cJSON *);
    }
    va_end(args);
}
#endif

/**
 * @brief Get connected WiFi SSID.
 *
 * @param ssid_buffer Buffer to store SSID string (must be at least 33 bytes).
 * @param buffer_size Size of the buffer.
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t _get_wifi_ssid(char *ssid_buffer, size_t buffer_size)
{
    if (ssid_buffer == NULL || buffer_size == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    wifi_ap_record_t ap_info;
    esp_err_t err = esp_wifi_sta_get_ap_info(&ap_info);
    if (err != ESP_OK)
    {
        // WiFi not connected or not initialized
        snprintf(ssid_buffer, buffer_size, "Not Connected");
        return err;
    }

    // Copy SSID (max 32 bytes + null terminator)
    size_t copy_size = (buffer_size - 1 < sizeof(ap_info.ssid)) ? (buffer_size - 1) : sizeof(ap_info.ssid);
    strncpy(ssid_buffer, (const char *)ap_info.ssid, copy_size);
    ssid_buffer[copy_size] = '\0';

    return ESP_OK;
}

/**
 * @brief Get WiFi signal strength (RSSI) in dBm.
 *
 * @param rssi Pointer to store RSSI value.
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t _get_wifi_rssi(int8_t *rssi)
{
    if (rssi == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    wifi_ap_record_t ap_info;
    esp_err_t err = esp_wifi_sta_get_ap_info(&ap_info);
    if (err != ESP_OK)
    {
        // WiFi not connected or not initialized
        *rssi = 0;
        return err;
    }

    *rssi = ap_info.rssi;
    return ESP_OK;
}

/**
 * @brief Get WiFi IP address as string.
 *
 * @param ip_buffer Buffer to store IP address string (must be at least 16 bytes for "xxx.xxx.xxx.xxx").
 * @param buffer_size Size of the buffer.
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t _get_wifi_ip_info(char *ip_buffer, size_t buffer_size)
{
    if (ip_buffer == NULL || buffer_size == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta_netif == NULL)
    {
        snprintf(ip_buffer, buffer_size, "N/A");
        return ESP_ERR_INVALID_STATE;
    }

    esp_netif_ip_info_t ip_info = { 0 };
    esp_err_t err = esp_netif_get_ip_info(sta_netif, &ip_info);
    if (err != ESP_OK || ip_info.ip.addr == 0)
    {
        snprintf(ip_buffer, buffer_size, "N/A");
        return (err != ESP_OK) ? err : ESP_ERR_INVALID_STATE;
    }

    // Format IP address as string
    snprintf(ip_buffer, buffer_size, IPSTR, IP2STR(&ip_info.ip));
    return ESP_OK;
}

/**
 * @brief Check if WiFi is connected and has an IP address.
 *
 * Verifies that the default WiFi STA netif exists and has a valid IPv4 address.
 * This is required for the HTTP server to function properly.
 *
 * @return ESP_OK if WiFi is connected with valid IP, ESP_ERR_INVALID_STATE otherwise.
 */
esp_err_t _check_wifi_connectivity(void)
{
    esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta_netif == NULL)
    {
        ESP_LOGE(LOG_TAG, "WiFi STA netif not found. WiFi must be initialized before sysmon.");
        ESP_LOGE(LOG_TAG, "Please ensure esp_netif_create_default_wifi_sta() has been called.");
        return ESP_ERR_INVALID_STATE;
    }

    esp_netif_ip_info_t ip_info = { 0 };
    esp_err_t err = esp_netif_get_ip_info(sta_netif, &ip_info);
    if (err != ESP_OK)
    {
        ESP_LOGE(LOG_TAG, "Failed to get IP info from WiFi STA netif: %s", esp_err_to_name(err));
        ESP_LOGE(LOG_TAG, "WiFi may not be connected. Please ensure WiFi is connected before initializing sysmon.");
        return ESP_ERR_INVALID_STATE;
    }

    if (ip_info.ip.addr == 0)
    {
        ESP_LOGE(LOG_TAG, "WiFi is not connected (no IP address assigned).");
        ESP_LOGE(LOG_TAG, "Please ensure WiFi is connected and has obtained an IP address before initializing sysmon.");
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(LOG_TAG, "WiFi connectivity verified, IP: %d.%d.%d.%d", IP2STR(&ip_info.ip));
    return ESP_OK;
}

/**
 * @brief Determine chip variant string based on model, features, and memory configuration.
 *
 * @param chip_info Chip information structure.
 * @param psram_total Total PSRAM size in bytes (0 if not present).
 * @return Variant string (e.g., "ESP32-S3R8", "ESP32-S3FN8"), or NULL for base model.
 *
 * Note: Embedded flash size cannot be determined programmatically, so variants
 * with embedded flash will show "F" prefix but without size specification.
 */
const char *_determine_chip_variant(const esp_chip_info_t *chip_info, uint32_t psram_total)
{
    if (chip_info == NULL)
    {
        return NULL;
    }

    // Only ESP32-S3 has multiple variants
    if (chip_info->model != CHIP_ESP32S3)
    {
        return NULL;
    }

    bool has_emb_flash = (chip_info->features & CHIP_FEATURE_EMB_FLASH) != 0;
    bool has_emb_psram = (chip_info->features & CHIP_FEATURE_EMB_PSRAM) != 0;

    // If no embedded flash or PSRAM, it's the base ESP32-S3
    if (!has_emb_flash && !has_emb_psram)
    {
        return NULL;
    }

    // Build variant string
    // Note: We use a static buffer since this is called during JSON creation
    // and the result is immediately copied to JSON
    static char variant_str[32];
    size_t pos = 0;

    // Start with base model
    pos = snprintf(variant_str, sizeof(variant_str), "ESP32-S3");

    // Add embedded flash indicator (F)
    if (has_emb_flash)
    {
        // Note: Embedded flash size cannot be determined programmatically
        // Common sizes are 4MB (H4) and 8MB (N8), but we can't detect which
        variant_str[pos++] = 'F';
    }

    // Add PSRAM size indicator (R2, R8, R16)
    if (has_emb_psram && psram_total > 0)
    {
        // Convert bytes to MB and determine variant suffix
        uint32_t psram_mb = psram_total / (1024 * 1024);
        if (psram_mb == 2)
        {
            pos += snprintf(variant_str + pos, sizeof(variant_str) - pos, "R2");
        }
        else if (psram_mb == 8)
        {
            pos += snprintf(variant_str + pos, sizeof(variant_str) - pos, "R8");
        }
        else if (psram_mb == 16)
        {
            pos += snprintf(variant_str + pos, sizeof(variant_str) - pos, "R16");
        }
        else
        {
            // Unknown PSRAM size, just add the size
            pos += snprintf(variant_str + pos, sizeof(variant_str) - pos, "R%" PRIu32, psram_mb);
        }
    }

    variant_str[pos] = '\0';
    return variant_str;
}

/**
 * @brief Get usage statistics for a partition based on its type.
 *
 * @param part Partition to get stats for.
 * @param used_bytes Output parameter for used bytes (0 if unavailable).
 * @param free_bytes Output parameter for free bytes (0 if unavailable).
 * @return true if usage stats are available, false otherwise.
 *
 * Details:
 *   - For NVS partitions: Uses nvs_get_stats() to get actual usage.
 *   - For App partitions: Assumes fully used (contains firmware).
 *   - For other partition types: Returns false (stats not available).
 */
bool _get_partition_usage(const esp_partition_t *part, 
                                 uint32_t *used_bytes, 
                                 uint32_t *free_bytes)
{
    if (part == NULL || used_bytes == NULL || free_bytes == NULL)
    {
        return false;
    }

    *used_bytes = 0;
    *free_bytes = 0;

    // NVS partitions - can get actual usage stats
    if (part->type == ESP_PARTITION_TYPE_DATA && 
        part->subtype == ESP_PARTITION_SUBTYPE_DATA_NVS)
    {
        nvs_stats_t nvs_stats;
        esp_err_t err = nvs_get_stats(part->label, &nvs_stats);
        if (err == ESP_OK)
        {
            // NVS doesn't directly give bytes, but we can estimate
            // Each entry has overhead, so we calculate based on entries
            // This is approximate - NVS has variable entry sizes
            uint32_t total_entries = nvs_stats.used_entries + nvs_stats.free_entries;
            if (total_entries > 0)
            {
                // Estimate: used entries / total entries * partition size
                *used_bytes = (uint32_t)((double)nvs_stats.used_entries / 
                                        (double)total_entries * part->size);
                *free_bytes = part->size - *used_bytes;
            }
            else
            {
                *free_bytes = part->size;
            }
            return true;
        }
        else
        {
            ESP_LOGW(LOG_TAG, "nvs_get_stats() failed for partition '%s': %s (0x%x). Usage stats unavailable.", 
                     part->label, esp_err_to_name(err), err);
        }
    }

    // App partitions - read actual image size from image header
    if (part->type == ESP_PARTITION_TYPE_APP)
    {
        // Read image header to verify it's a valid app image
        esp_image_header_t image_header;
        esp_err_t err = esp_flash_read(NULL, &image_header, part->address, sizeof(esp_image_header_t));
        if (err == ESP_OK && image_header.magic == ESP_IMAGE_HEADER_MAGIC)
        {
            // Calculate image size by reading all segment headers sequentially
            uint32_t image_size = sizeof(esp_image_header_t);
            uint8_t segment_count = image_header.segment_count;
            uint32_t current_offset = sizeof(esp_image_header_t);
            
            // Read each segment header and sum data lengths
            for (uint8_t i = 0; i < segment_count; i++)
            {
                esp_image_segment_header_t seg_header;
                err = esp_flash_read(NULL, &seg_header, part->address + current_offset, 
                                    sizeof(esp_image_segment_header_t));
                if (err != ESP_OK)
                
                // Use PRIx32 for current_offset because it is a uint32_t and must be printed with the correct format
                // specifier for portability across different platforms/architectures (see inttypes.h).
                {
                    ESP_LOGW(LOG_TAG, "esp_flash_read() failed for partition '%s' at offset 0x%" PRIx32 ": %s (0x%x). Using fallback size calculation.", 
                             part->label, current_offset, esp_err_to_name(err), err);
                    break;
                }
                
                // Add segment header size
                image_size += sizeof(esp_image_segment_header_t);
                
                // Add segment data length (aligned to 4 bytes)
                uint32_t data_len = seg_header.data_len;
                if (data_len % 4 != 0)
                {
                    data_len = (data_len + 3) & ~3; // Align to 4 bytes
                }
                image_size += data_len;
                
                // Move to next segment header
                current_offset += sizeof(esp_image_segment_header_t) + data_len;
            }
            
            // Add app description size (typically 32 bytes at end of image)
            // Using constant size since esp_app_desc_t may not be available in all ESP-IDF versions
            image_size += 32; // sizeof(esp_app_desc_t) is typically 32 bytes
            
            // Ensure we don't exceed partition size
            if (image_size > part->size)
            {
                image_size = part->size;
            }
            
            *used_bytes = image_size;
            *free_bytes = part->size - image_size;
            return true;
        }
        
        // Fallback: if we can't read the header, assume fully used
        // This is safer than showing incorrect free space
        *used_bytes = part->size;
        *free_bytes = 0;
        return true;
    }

    // Other partition types - usage stats not available
    return false;
}

