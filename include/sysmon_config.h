/**
 * @file sysmon_config.h
 * @brief Configuration structures and macros for HTTP server route handlers.
 *
 * This header defines the configuration structures and helper macros used to
 * configure static file handlers and JSON endpoint handlers in the sysmon
 * HTTP server.
 */

#pragma once

// System includes
#include <stdint.h>                 // this includes sdkconfig.h which defines CONFIG..... defines

// ESP-IDF includes
#if defined (CONFIG_SYSMON_USE_CJSON_LIBRARY)
#include "cJSON.h"
#endif              // CONFIG_SYSMON_USE_CJSON_LIBRARY
#include "esp_err.h"
#include "esp_log.h"
#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Configuration structure for static file handlers.
 */
typedef struct
{
    const char *uri;
    const uint8_t *start;
    const uint8_t *end;
} static_file_config_t;

#if defined (CONFIG_SYSMON_USE_CJSON_LIBRARY)
/**
 * @brief Configuration structure for JSON endpoint handlers.
 */
typedef struct
{
    const char *uri;
    cJSON *(*create_json)(void);
} json_handler_config_t;
#else
/**
 * @brief Configuration structure for JSON endpoint handlers not using cJSON.
 */
typedef struct
{
    const char *uri;
   esp_err_t (*create_json)(httpd_req_t *request);
} json_handler_config_t;
#endif              // CONFIG_SYSMON_USE_CJSON_LIBRARY

/**
 * @brief Macro to simplify binary file entry configuration.
 *
 * @param uri_path URI path for the static file
 * @param name Base name of the binary symbol (e.g., "index_html" for _binary_index_html_start)
 */
#define STATIC_FILE_ENTRY(uri_path, name) \
    { \
        .uri   = uri_path, \
        .start = _binary_##name##_start, \
        .end   = _binary_##name##_end \
    }

/**
 * @brief Macro to simplify JSON endpoint entry configuration.
 *
 * @param uri_path URI path for the JSON endpoint
 * @param create_json_func Function pointer to JSON creation function
 */
#define JSON_ENDPOINT_ENTRY(uri_path, create_json_func) \
    { \
        .uri         = uri_path, \
        .create_json = create_json_func \
    }

#ifdef __cplusplus
}
#endif

