#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

#define RUNTIME_PATH_MAX 4096
#define RUNTIME_DATA_DIR_NAME "data"
#define COLOR_FILE "theme.txt"
#define AUTO_SAVE_FILE "config.txt"

typedef struct {
    int r;
    int g;
    int b;
} RGBColor;

/* 获取可执行文件旁的 data 目录，不存在时自动创建。 */
int runtime_data_dir(char *out, size_t out_size);

/* 在可执行文件旁的 data 目录下拼接单个文件名。 */
int runtime_data_path(const char *filename, char *out, size_t out_size);

/* 读取/保存主题颜色，文件格式为 R,G,B；成功返回 0，失败返回 -1。 */
int color_load(const char *path, RGBColor *color);
int color_save(const char *path, const RGBColor *color);

/* 读取/保存自动保存开关；文件缺失或无效时按开启处理。 */
int config_auto_save_load(void);
int config_auto_save_save(int enabled);

#endif
