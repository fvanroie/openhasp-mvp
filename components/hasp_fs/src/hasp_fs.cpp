#include "hasp_fs.hpp"

#include "esp_vfs_fat.h"
#include "esp_littlefs.h"

static const char *TAG = "HASP_FS";

// Unified info router based on mount path prefix
esp_err_t hasp_fs_get_info(const char *mount_point, uint64_t *total, uint64_t *used)
{
    if (!mount_point || !total || !used)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *total = 0;
    *used = 0;

    if (strcmp(mount_point, "/sdcard") == 0)
    {
        uint64_t free_bytes = 0;
        esp_err_t err = esp_vfs_fat_info("/sdcard", total, &free_bytes);
        if (err == ESP_OK && used && total)
        {
            *used = *total - free_bytes;
        }
        return err;
    }
    else if (strcmp(mount_point, "/littlefs") == 0)
    {
        size_t t = 0, u = 0;
        esp_err_t err = esp_littlefs_info("littlefs", &t, &u);
        if (err == ESP_OK)
        {
            if (total)
                *total = (uint64_t)t;
            if (used)
                *used = (uint64_t)u;
        }
        return err;
    }

    return ESP_ERR_INVALID_ARG;
}
