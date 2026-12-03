#pragma once

#include <esp_err.h>

#ifdef __cplusplus
extern "C"
{
#endif

    esp_err_t hasp_fs_get_info(const char *mount_point, uint64_t *total, uint64_t *used);
    esp_err_t hasp_fs_init();

#ifdef __cplusplus
}
#endif