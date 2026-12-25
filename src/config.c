/*
 * config.c — 跨平台运行路径、主题颜色和自动保存配置的实现
 *
 * 运行数据固定在“可执行文件旁/data”。程序先通过操作系统接口取得
 * 可执行文件路径，再截取所在目录并确保 data 子目录存在。这样做比使用
 * 当前工作目录稳定：从同一程序的不同启动位置打开，始终读写同一份数据。
 * 支持 Windows、macOS 和 Linux 三种路径获取方式。
 */

#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <sys/stat.h>
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <stdlib.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

/* 拼接目录和文件名时使用的本机路径分隔符。 */
#ifdef _WIN32
#define RUNTIME_PATH_SEPARATOR '\\'
#else
#define RUNTIME_PATH_SEPARATOR '/'
#endif

/*
 * 判断字符是否为路径分隔符。
 * Windows 同时接受 '/' 和 '\\'，避免用户从不同接口得到的路径形式
 * 导致最后一级目录定位错误；其他平台只接受 '/'。
 */
static int is_path_separator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

/*
 * 取得当前进程可执行文件的绝对/规范化路径并写入 out。
 * 成功返回 1，缓冲区不足或系统调用失败返回 0。
 *
 * Windows：GetModuleFileNameA 返回值达到缓冲区大小表示可能被截断；
 * macOS：_NSGetExecutablePath 可能返回带 .. 的路径，再用 realpath 规范化；
 * 其他 POSIX：读取 /proc/self/exe（Linux），并手工补 '\0'。
 * 调用方必须提供容量为 RUNTIME_PATH_MAX 的缓冲区，macOS 分支未使用
 * out_size，直接依赖该缓冲区约定。
 */
static int executable_path(char *out, size_t out_size)
{
#ifdef _WIN32
    DWORD len = GetModuleFileNameA(NULL, out, (DWORD)out_size);
    return len > 0 && (size_t)len < out_size;
#elif defined(__APPLE__)
    char raw[RUNTIME_PATH_MAX];
    uint32_t raw_size = (uint32_t)sizeof(raw);

    (void)out_size;
    if (_NSGetExecutablePath(raw, &raw_size) != 0)
        return 0;
    return realpath(raw, out) != NULL;
#else
    ssize_t len;

    if (out_size < 2)
        return 0;
    len = readlink("/proc/self/exe", out, out_size - 1);
    if (len <= 0 || (size_t)len >= out_size)
        return 0;
    out[len] = '\0';
    return 1;
#endif
}

/*
 * 从可执行文件完整路径中截取所在目录。
 * 找到最后一个路径分隔符后把它替换为字符串终止符；若可执行文件就在
 * 根目录（分隔符就是首字符），则保留根目录 "/"（或 Windows 下的根）。
 * 路径中没有任何分隔符时，相对路径的目录约定为当前目录 "."。
 * 成功返回 1；获取路径失败或 out 容量不足返回 0。
 */
static int executable_dir(char *out, size_t out_size)
{
    char path[RUNTIME_PATH_MAX];
    char *slash = NULL;

    if (!executable_path(path, sizeof(path)))
        return 0;

    /* 从左到右记录最后一次出现的分隔符，即父目录的边界。 */
    for (char *p = path; *p != '\0'; p++)
    {
        if (is_path_separator(*p))
            slash = p;
    }
    if (slash == NULL)
    {
        if (out_size < 2)
            return 0;
        strcpy(out, ".");
        return 1;
    }

    /* 保留根目录的前导 '/'，否则去掉最后一个分隔符本身。 */
    if (slash == path)
        slash[1] = '\0';
    else
        *slash = '\0';
    if (strlen(path) >= out_size)
        return 0;
    strcpy(out, path);
    return 1;
}

/*
 * 确保 path 存在且确实是目录。
 * mkdir 返回 EEXIST 可能表示目录已存在，因此继续用 stat + S_ISDIR 确认；
 * 若同名位置是普通文件，最终会返回失败。POSIX 权限为 0755。
 * 成功返回 1，失败返回 0。
 */
static int ensure_data_dir(const char *path)
{
    struct stat st;

#ifdef _WIN32
    if (_mkdir(path) != 0 && errno != EEXIST)
        return 0;
#else
    if (mkdir(path, 0755) != 0 && errno != EEXIST)
        return 0;
#endif
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/*
 * 取得（必要时创建）可执行文件旁的 data 目录。
 * out 必须可写，out_size 必须大于 0。先截取可执行文件目录，再按该
 * 目录末尾是否已有分隔符拼上 "data"。任何一步失败都把 out[0] 清空并
 * 返回 0，成功写入完整路径并返回 1。
 */
int runtime_data_dir(char *out, size_t out_size)
{
    char dir[RUNTIME_PATH_MAX];
    size_t len;
    int written;

    if (out == NULL || out_size == 0 || !executable_dir(dir, sizeof(dir)))
        return 0;

    len = strlen(dir);
    if (len > 0 && is_path_separator(dir[len - 1]))
        written = snprintf(out, out_size, "%s%s", dir, RUNTIME_DATA_DIR_NAME);
    else
        written = snprintf(out, out_size, "%s%c%s", dir,
                           RUNTIME_PATH_SEPARATOR, RUNTIME_DATA_DIR_NAME);
    if (written < 0 || (size_t)written >= out_size || !ensure_data_dir(out))
    {
        out[0] = '\0';
        return 0;
    }
    return 1;
}

/*
 * 拼接 data 目录和单个文件名。
 * filename 只允许是单级名称：非空、不能含 '/' 或 '\\'，否则拒绝，
 * 防止 ".."、绝对路径等把配置写到数据目录之外。目录通过
 * runtime_data_dir() 获取并确保存在。
 * 成功返回 1；参数、路径容量或目录创建失败返回 0，并清空 out。
 */
int runtime_data_path(const char *filename, char *out, size_t out_size)
{
    char dir[RUNTIME_PATH_MAX];
    size_t len;
    int written;

    if (filename == NULL || filename[0] == '\0' ||
        strchr(filename, '/') != NULL || strchr(filename, '\\') != NULL ||
        out == NULL || out_size == 0 ||
        !runtime_data_dir(dir, sizeof(dir)))
    {
        return 0;
    }

    len = strlen(dir);
    if (len > 0 && is_path_separator(dir[len - 1]))
        written = snprintf(out, out_size, "%s%s", dir, filename);
    else
        written = snprintf(out, out_size, "%s%c%s", dir,
                           RUNTIME_PATH_SEPARATOR, filename);
    if (written < 0 || (size_t)written >= out_size)
    {
        out[0] = '\0';
        return 0;
    }
    return 1;
}

/*
 * 读取主题颜色文件。
 * 文件预期只有一行 "R,G,B"，三个分量必须都能按十进制解析且在 0–255。
 * path 为 NULL 时使用 data/theme.txt。只有全部校验通过才写入 *color，
 * 失败时保持调用方传入的结构不变；成功返回 0，失败返回 -1。
 */
int color_load(const char *path, RGBColor *color)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];
    char line[128];
    int r, g, b;

    if (color == NULL)
        return -1;
    if (path == NULL)
    {
        if (!runtime_data_path(COLOR_FILE, default_path, sizeof(default_path)))
            return -1;
        path = default_path;
    }

    fp = fopen(path, "r");
    if (fp == NULL)
        return -1;
    if (fgets(line, sizeof(line), fp) == NULL)
    {
        fclose(fp);
        return -1;
    }
    fclose(fp);

    /* sscanf 必须成功取出三个整数，且每个值都在 0–255 范围内。 */
    if (sscanf(line, "%d,%d,%d", &r, &g, &b) != 3 ||
        r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
    {
        return -1;
    }

    color->r = r;
    color->g = g;
    color->b = b;
    return 0;
}

/*
 * 将主题颜色写入配置文件。参数指针为空或任一分量越界时返回 -1，
 * 不打开文件。path 为 NULL 时使用 data/theme.txt。
 * 写出失败或 fclose 失败都返回 -1；成功返回 0。
 */
int color_save(const char *path, const RGBColor *color)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];
    int failed;

    if (color == NULL ||
        color->r < 0 || color->r > 255 ||
        color->g < 0 || color->g > 255 ||
        color->b < 0 || color->b > 255)
    {
        return -1;
    }
    if (path == NULL)
    {
        if (!runtime_data_path(COLOR_FILE, default_path, sizeof(default_path)))
            return -1;
        path = default_path;
    }

    fp = fopen(path, "w");
    if (fp == NULL)
        return -1;
    /* 记住写入是否失败，再无条件 close，最后合并两种失败原因。 */
    failed = fprintf(fp, "%d,%d,%d\n", color->r, color->g, color->b) < 0;
    if (fclose(fp) != 0 || failed)
        return -1;
    return 0;
}

/*
 * 读取自动保存开关。
 * 文件缺失、无法打开、为空或内容不满足 "auto_save=0/1" 时，统一返回 1
 * （默认开启），避免配置损坏后用户在不知情的情况下丢失自动保存。
 * 合法的 0 返回 0，合法的 1 返回 1。
 */
int config_auto_save_load(void)
{
    char path[RUNTIME_PATH_MAX];
    char line[64];
    FILE *fp;
    int enabled;

    if (!runtime_data_path(AUTO_SAVE_FILE, path, sizeof(path)))
        return 1;
    fp = fopen(path, "r");
    if (fp == NULL)
        return 1;
    if (fgets(line, sizeof(line), fp) == NULL)
    {
        fclose(fp);
        return 1;
    }
    fclose(fp);
    if (sscanf(line, "auto_save=%d", &enabled) != 1 ||
        (enabled != 0 && enabled != 1))
    {
        return 1;
    }
    return enabled;
}

/*
 * 保存自动保存开关。只接受 0（关闭）或 1（开启）；路径或文件操作
 * 失败返回 -1，成功返回 0。调用方应在返回 0 后才更新内存状态，避免
 * 屏幕显示的开关与磁盘配置不一致。
 */
int config_auto_save_save(int enabled)
{
    char path[RUNTIME_PATH_MAX];
    FILE *fp;
    int failed;

    if (enabled != 0 && enabled != 1)
        return -1;
    if (!runtime_data_path(AUTO_SAVE_FILE, path, sizeof(path)))
        return -1;
    fp = fopen(path, "w");
    if (fp == NULL)
        return -1;
    failed = fprintf(fp, "auto_save=%d\n", enabled) < 0;
    if (fclose(fp) != 0 || failed)
        return -1;
    return 0;
}
