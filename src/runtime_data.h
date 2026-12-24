#ifndef RUNTIME_DATA_H
#define RUNTIME_DATA_H

#include <stddef.h>

#define RUNTIME_PATH_MAX 4096
#define RUNTIME_DATA_DIR_NAME "data"

/*
 * 获取可执行文件旁的 data 目录，不存在时自动创建。
 * 成功返回 1，失败返回 0。
 */
int runtime_data_dir(char *out, size_t out_size);

/*
 * 在可执行文件旁的 data 目录下拼接文件名。
 * 成功返回 1，失败返回 0。
 */
int runtime_data_path(const char *filename, char *out, size_t out_size);

#endif
