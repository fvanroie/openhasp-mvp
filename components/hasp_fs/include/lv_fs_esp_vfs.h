#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

void lv_fs_esp_vfs_init(char letter, const char * base_path);

#ifdef __cplusplus
} /* extern "C" */
#endif
