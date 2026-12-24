#include "color.h"
#include "runtime_data.h"
#include <stdio.h>

int color_load(const char *path, RGBColor *color)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];
    char line[128];
    int r;
    int g;
    int b;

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

    if (sscanf(line, "%d,%d,%d", &r, &g, &b) != 3)
        return -1;

    if (r < 0 || r > 255 ||
        g < 0 || g > 255 ||
        b < 0 || b > 255)
        return -1;

    color->r = r;
    color->g = g;
    color->b = b;
    return 0;
}

int color_save(const char *path, const RGBColor *color)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];

    if (color == NULL)
        return -1;

    if (color->r < 0 || color->r > 255 ||
        color->g < 0 || color->g > 255 ||
        color->b < 0 || color->b > 255)
        return -1;

    if (path == NULL)
    {
        if (!runtime_data_path(COLOR_FILE, default_path, sizeof(default_path)))
            return -1;
        path = default_path;
    }

    fp = fopen(path, "w");
    if (fp == NULL)
        return -1;

    if (fprintf(fp, "%d,%d,%d\n", color->r, color->g, color->b) < 0)
    {
        fclose(fp);
        return -1;
    }

    if (fclose(fp) != 0)
        return -1;

    return 0;
}
