#include "lvgl.h"
#include <stdio.h>
#include <dirent.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "lv_fs_esp_vfs.h"

static const char *TAG = "HASP_FS";

static void *fs_open(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode)
{
    const char *flags = "";
    if (mode == LV_FS_MODE_WR)
        flags = "wb";
    else if (mode == LV_FS_MODE_RD)
        flags = "rb";
    else if (mode == (LV_FS_MODE_WR | LV_FS_MODE_RD))
        flags = "rb+";

    char full_path[256];
    snprintf(full_path, sizeof(full_path), "%s%s%s",
             (const char *)drv->user_data,
             (path[0] == '/') ? "" : "/",
             path);

    return fopen(full_path, flags);
}

static lv_fs_res_t fs_close(lv_fs_drv_t *drv, void *file_p)
{
    LV_UNUSED(drv);
    fclose((FILE *)file_p);
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_read(lv_fs_drv_t *drv, void *file_p, void *buf, uint32_t btr, uint32_t *br)
{
    LV_UNUSED(drv);
    *br = fread(buf, 1, btr, (FILE *)file_p);
    return (*br > 0 || feof((FILE *)file_p)) ? LV_FS_RES_OK : LV_FS_RES_FS_ERR;
}

static lv_fs_res_t fs_write(lv_fs_drv_t *drv, void *file_p, const void *buf, uint32_t btw, uint32_t *bw)
{
    LV_UNUSED(drv);
    *bw = fwrite(buf, 1, btw, (FILE *)file_p);
    return (*bw == btw) ? LV_FS_RES_OK : LV_FS_RES_FS_ERR;
}

static lv_fs_res_t fs_seek(lv_fs_drv_t *drv, void *file_p, uint32_t pos, lv_fs_whence_t whence)
{
    LV_UNUSED(drv);
    int origin = SEEK_SET;
    if (whence == LV_FS_SEEK_CUR)
        origin = SEEK_CUR;
    else if (whence == LV_FS_SEEK_END)
        origin = SEEK_END;

    return (fseek((FILE *)file_p, pos, origin) == 0) ? LV_FS_RES_OK : LV_FS_RES_FS_ERR;
}

static lv_fs_res_t fs_tell(lv_fs_drv_t *drv, void *file_p, uint32_t *pos_p)
{
    LV_UNUSED(drv);
    long pos = ftell((FILE *)file_p);
    if (pos < 0)
        return LV_FS_RES_FS_ERR;
    *pos_p = (uint32_t)pos;
    return LV_FS_RES_OK;
}

static void *fs_dir_open(lv_fs_drv_t *drv, const char *path)
{
    char full_path[256];
    if (path[0] == '\0' || (path[0] == '/' && path[1] == '\0'))
    {
        snprintf(full_path, sizeof(full_path), "%s", (const char *)drv->user_data);
    }
    else
    {
        snprintf(full_path, sizeof(full_path), "%s%s%s",
                 (const char *)drv->user_data,
                 (path[0] == '/') ? "" : "/",
                 path);
    }

    return opendir(full_path);
}

static lv_fs_res_t fs_dir_read(lv_fs_drv_t *drv, void *rddir_p, char *fn, uint32_t fn_len)
{
    LV_UNUSED(drv);
    DIR *dir = (DIR *)rddir_p;
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        if (entry->d_type == DT_DIR)
        {
            snprintf(fn, fn_len, "/%s", entry->d_name);
        }
        else
        {
            snprintf(fn, fn_len, "%s", entry->d_name);
        }
        return LV_FS_RES_OK;
    }

    fn[0] = '\0';
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_dir_close(lv_fs_drv_t *drv, void *rddir_p)
{
    LV_UNUSED(drv);
    closedir((DIR *)rddir_p);
    return LV_FS_RES_OK;
}

void lv_fs_esp_vfs_init(char letter, const char *base_path)
{
    lv_fs_drv_t *fs_drv = lv_malloc(sizeof(lv_fs_drv_t));
    lv_fs_drv_init(fs_drv);

    fs_drv->letter = letter;
    fs_drv->user_data = (void *)base_path;
    fs_drv->open_cb = fs_open;
    fs_drv->close_cb = fs_close;
    fs_drv->read_cb = fs_read;
    fs_drv->write_cb = fs_write;
    fs_drv->seek_cb = fs_seek;
    fs_drv->tell_cb = fs_tell;
    fs_drv->dir_open_cb = fs_dir_open;
    fs_drv->dir_read_cb = fs_dir_read;
    fs_drv->dir_close_cb = fs_dir_close;

    lv_fs_drv_register(fs_drv);
}

esp_err_t hasp_fs_init()
{
    lv_fs_esp_vfs_init('L', "/littlefs");
    lv_fs_esp_vfs_init('S', "/sdcard");

    if (!lv_fs_is_ready('L'))
    {
        ESP_LOGE(TAG, "Failed to verify drive '%c:'", 'L');
        return ESP_FAIL;
    }
    if (!lv_fs_is_ready('S'))
    {
        ESP_LOGE(TAG, "Failed to verify drive '%c:'", 'S');
        return ESP_OK;
    }

    return ESP_OK;
}
