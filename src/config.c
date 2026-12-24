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

#ifdef _WIN32
#define RUNTIME_PATH_SEPARATOR '\\'
#else
#define RUNTIME_PATH_SEPARATOR '/'
#endif

static int is_path_separator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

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

static int executable_dir(char *out, size_t out_size)
{
    char path[RUNTIME_PATH_MAX];
    char *slash = NULL;

    if (!executable_path(path, sizeof(path)))
        return 0;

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

    if (slash == path)
        slash[1] = '\0';
    else
        *slash = '\0';
    if (strlen(path) >= out_size)
        return 0;
    strcpy(out, path);
    return 1;
}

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
    failed = fprintf(fp, "%d,%d,%d\n", color->r, color->g, color->b) < 0;
    if (fclose(fp) != 0 || failed)
        return -1;
    return 0;
}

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
