#ifndef COLOR_H
#define COLOR_H

#define COLOR_FILE "data/theme.txt"

typedef struct {
    int r;
    int g;
    int b;
} RGBColor;

/*
 * 从文本文件读取 RGB。
 * 文件格式：R,G,B，例如 255,200,0
 * 成功返回 0，失败返回 -1。
 */
int color_load(const char *path, RGBColor *color);

/*
 * 将 RGB 保存到文本文件。
 * 成功返回 0，失败返回 -1。
 */
int color_save(const char *path, const RGBColor *color);

#endif
