/* MIT License - Copyright (c) 2019-2026 Francis Van Roie
   For full license information read the LICENSE file in the project folder */

#include "hasp_mem.h"
#include "lvgl.h"

#include "sdkconfig.h"

#if defined(ESP_PLATFORM) || defined(IDF_VER)
#pragma message "Using custom allocator"
#include "esp_heap_caps.h"
#if CONFIG_SPIRAM
#include "esp_psram.h"
#endif
#else
#include <stdlib.h>
#endif

/* Drempelwaarde in bytes:
 * <= 1024 bytes: UI-objecten, stijlen, labels -> Snel intern SRAM
 * >  1024 bytes: FreeType caches, TinyTTF bestanden, grote buffers -> PSRAM */
#define HASP_SRAM_THRESHOLD 1024

#if defined(ESP_PLATFORM) || defined(IDF_VER)
static bool _has_psram = false;
#endif

bool hasp_use_psram(void)
{
#if defined(ESP_PLATFORM) || defined(IDF_VER)
    return _has_psram;
#else
    return false;
#endif
}

void *hasp_malloc(size_t size)
{
#if defined(ESP_PLATFORM) || defined(IDF_VER)
    if (hasp_use_psram())
    {
        void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p != NULL)
            return p;
    }
    return heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#else
    return malloc(size);
#endif
}

void *hasp_calloc(size_t num, size_t size)
{
#if defined(ESP_PLATFORM) || defined(IDF_VER)
    if (hasp_use_psram())
    {
        void *p = heap_caps_calloc(num, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p != NULL)
            return p;
    }
    return heap_caps_calloc(num, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#else
    return calloc(num, size);
#endif
}

void *hasp_realloc(void *ptr, size_t new_size)
{
#if defined(ESP_PLATFORM) || defined(IDF_VER)
    if (hasp_use_psram())
    {
        void *p = heap_caps_realloc(ptr, new_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p != NULL)
            return p;
    }
    return heap_caps_realloc(ptr, new_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#else
    return realloc(ptr, new_size);
#endif
}

void hasp_free(void *ptr)
{
#if defined(ESP_PLATFORM) || defined(IDF_VER)
    heap_caps_free(ptr);
#else
    free(ptr);
#endif
}

void *hasp_draw_buf_malloc(size_t size)
{
    /* Afbeeldingen gaan altijd eerst naar PSRAM, ongeacht de grootte */
    return hasp_malloc(size);
}

/*===========================================================================
 * LVGL 9.6.0 LV_STDLIB_CUSTOM HOOKS
 *===========================================================================*/
extern "C"
{

    void lv_mem_init(void)
    {
#if defined(ESP_PLATFORM) || defined(IDF_VER)
        _has_psram = esp_psram_is_initialized() && (esp_psram_get_size() > 0);
#endif
    }

    void lv_mem_deinit(void)
    {
    }

    void *lv_malloc_core(size_t size)
    {
#if defined(ESP_PLATFORM) || defined(IDF_VER)
        /* Kleine UI-objecten in snel intern SRAM houden */
        if (size <= HASP_SRAM_THRESHOLD)
        {
            void *p = heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            if (p != NULL)
                return p;
        }
#endif
        return hasp_malloc(size);
    }

    void *lv_realloc_core(void *p, size_t new_size)
    {
#if defined(ESP_PLATFORM) || defined(IDF_VER)
        if (new_size <= HASP_SRAM_THRESHOLD)
        {
            void *new_p = heap_caps_realloc(p, new_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            if (new_p != NULL)
                return new_p;
        }
#endif
        return hasp_realloc(p, new_size);
    }

    void lv_free_core(void *p)
    {
        hasp_free(p);
    }

    void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
    {
#if defined(ESP_PLATFORM) || defined(IDF_VER)
        multi_heap_info_t info;
        uint32_t caps = hasp_use_psram() ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL;
        heap_caps_get_info(&info, caps);

        mon_p->total_size = info.total_free_bytes + info.total_allocated_bytes;
        mon_p->free_size = info.total_free_bytes;
        mon_p->free_biggest_size = info.largest_free_block;
        mon_p->used_pct = (mon_p->total_size > 0)
                              ? (uint8_t)(100 - (mon_p->free_size * 100 / mon_p->total_size))
                              : 0;
        mon_p->frag_pct = (mon_p->free_size > 0)
                              ? (uint8_t)(100 - (mon_p->free_biggest_size * 100 / mon_p->free_size))
                              : 0;
#else
        (void)mon_p;
#endif
    }

    lv_res_t lv_mem_test_core(void)
    {
#if defined(ESP_PLATFORM) || defined(IDF_VER)
        return heap_caps_check_integrity_all(true) ? LV_RES_OK : LV_RES_INV;
#else
        return LV_RES_OK;
#endif
    }

} /* extern "C" */
