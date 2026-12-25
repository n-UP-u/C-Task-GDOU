#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

/*
 * config.h — 运行路径、主题颜色和自动保存配置接口
 *
 * 数据目录固定为“可执行文件所在目录/data”，而不是当前工作目录/data；
 * 这样无论从哪个目录启动程序，读写到的都是同一份数据。
 */

#define RUNTIME_PATH_MAX 4096         /* 运行路径缓冲区上限（含 '\0'） */
#define RUNTIME_DATA_DIR_NAME "data"  /* 数据目录名 */
#define COLOR_FILE "theme.txt"        /* 主题颜色文件名 */
#define AUTO_SAVE_FILE "config.txt"   /* 自动保存开关文件名 */

/* 主题色，每个分量都是 0–255 的整数。 */
typedef struct {
    int r;
    int g;
    int b;
} RGBColor;

/*
 * 获取可执行文件旁的 data 目录，不存在时自动创建。
 * 参数 out：接收目录路径；out_size：容量。成功返回 1，失败返回 0。
 * 路径长度不足或创建/确认目录失败时，会把 out 首字节清空。
 */
int runtime_data_dir(char *out, size_t out_size);

/*
 * 在可执行文件旁的 data 目录下拼接单个文件名。
 * filename 必须非空且不能包含 '/' 或 '\\'，防止拼接后越出数据目录。
 * 成功返回 1；任何检查、目录创建或缓冲区大小检查失败返回 0。
 */
int runtime_data_path(const char *filename, char *out, size_t out_size);

/*
 * 读取主题颜色。文件格式为一行 "R,G,B"，三个分量均须在 0–255。
 * path 为 NULL 时使用 data/theme.txt。
 * 成功填充 color 并返回 0；文件缺失、内容非法等失败返回 -1。
 */
int color_load(const char *path, RGBColor *color);

/*
 * 保存主题颜色。color 必须非空且三个分量合法；path 为 NULL 时使用
 * data/theme.txt。成功返回 0，参数非法或打开/写入/关闭失败返回 -1。
 */
int color_save(const char *path, const RGBColor *color);

/*
 * 读取自动保存开关，返回 0 或 1。
 * data/config.txt 缺失、无法读取或内容不是 0/1 时一律按开启（1）处理，
 * 保证首次运行和损坏的配置都不会静默关闭自动保存。
 */
int config_auto_save_load(void);

/*
 * 保存自动保存开关，enabled 只能是 0 或 1。
 * 成功返回 0；参数非法、路径不可用或文件写入/关闭失败返回 -1。
 * 只有本函数成功返回后，调用方才应更新内存中的开关状态。
 */
int config_auto_save_save(int enabled);

#endif
