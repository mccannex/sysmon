#include "esp_system.h"
#include "esp_heap_caps.h"
#include "display.h"

/* Print memory usage information */
void print_memory_info(void)
{
       // Total heap (SRAM + PSRAM)
       size_t free_heap_total = esp_get_free_heap_size();
       size_t total_heap_total = heap_caps_get_total_size(MALLOC_CAP_DEFAULT);
       size_t used_heap_total = total_heap_total - free_heap_total;
       float percentage_total = (float)used_heap_total / total_heap_total * 100.0f;

       // Internal SRAM only
       size_t free_heap_sram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
       size_t total_heap_sram = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
       size_t used_heap_sram = total_heap_sram - free_heap_sram;
       float percentage_sram = (float)used_heap_sram / total_heap_sram * 100.0f;

       printf("Total Heap (SRAM+PSRAM): Used %u bytes, Free %u bytes, Total %u bytes, Used %.2f%%\n",
              (unsigned int)used_heap_total, (unsigned int)free_heap_total, (unsigned int)total_heap_total, percentage_total);

       printf("Internal SRAM: Used %u bytes, Free %u bytes, Total %u bytes, Used %.2f%%\n",
              (unsigned int)used_heap_sram, (unsigned int)free_heap_sram, (unsigned int)total_heap_sram, percentage_sram);
}

/* Print FPS information using our custom FPS monitoring */
void print_fps_info(void)
{
       uint32_t fps = fps_monitor_get_fps();
       printf("Current FPS: %lu\n", fps);
}
