#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdarg.h>
#include <stdio.h>
#include "gui.h"

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <termios.h>
#include <unistd.h>
#endif

static RGBColor theme_color = {0, 0, 0};
static int color_available = 1;
static int theme_enabled = 0;
static int ansi_active = 0;

static const char *ACKNOWLEDGEMENT_TEXT =
    "创作者：陈扬帆,陈振华,龚星宇,李尔玄,黎昊扬,谢瑾翰(排名不分先后)\n"
    "感谢指导老师对本项目的悉心指导\n"
    "神秘数字:23333333\n";

static void theme_color_on(void)
{
    if (color_available && theme_enabled)
    {
        printf("\x1b[38;2;%d;%d;%dm",
               theme_color.r, theme_color.g, theme_color.b);
        ansi_active = 1;
    }
}

static void ansi_color_on(const char *code)
{
    if (color_available)
    {
        printf("\x1b[%sm", code);
        ansi_active = 1;
    }
}

static void ansi_color_reset(void)
{
    if (color_available && ansi_active)
    {
        printf("\x1b[0m");
        ansi_active = 0;
    }
}

void gui_init_console(void)
{
#ifdef _WIN32
    SetConsoleOutputCP(65001); /* 输出使用 UTF-8 */
    SetConsoleCP(65001);       /* 输入也使用 UTF-8 */
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (handle == INVALID_HANDLE_VALUE || !GetConsoleMode(handle, &mode) ||
        !SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
    {
        color_available = 0;
    }
#endif
}

void gui_set_color(const RGBColor *color)
{
    if (color == NULL ||
        color->r < 0 || color->r > 255 ||
        color->g < 0 || color->g > 255 ||
        color->b < 0 || color->b > 255)
    {
        gui_reset_color();
        return;
    }
    theme_color = *color;
    theme_enabled = 1;
}

void gui_reset_color(void)
{
    theme_enabled = 0;
}

void gui_prompt(const char *prompt)
{
    ansi_color_on("33");
    fputs(prompt == NULL ? "" : prompt, stdout);
    ansi_color_reset();
    fflush(stdout);
}

void gui_show_warning(const char *msg)
{
    ansi_color_on("33");
    printf("%s\n", msg == NULL ? "" : msg);
    ansi_color_reset();
}

void gui_show_warningf(const char *format, ...)
{
    va_list args;

    ansi_color_on("33");
    if (format != NULL)
    {
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
    }
    ansi_color_reset();
    printf("\n");
}

static void wait_for_key(void)
{
    ansi_color_on("33");
    printf("按任意键继续...");
    ansi_color_reset();
    fflush(stdout);

#ifdef _WIN32
    (void)_getch();
#else
    if (isatty(STDIN_FILENO))
    {
        struct termios original;
        struct termios raw;

        if (tcgetattr(STDIN_FILENO, &original) == 0)
        {
            raw = original;
            raw.c_lflag &= ~((tcflag_t)(ICANON | ECHO));
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;
            if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0)
            {
                (void)getchar();
                (void)tcsetattr(STDIN_FILENO, TCSANOW, &original);
            }
            else
                (void)getchar();
        }
        else
            (void)getchar();
    }
    else
    {
        (void)getchar();
    }
#endif
    printf("\n");
}

void gui_show_menu(void)
{
    theme_color_on();
    printf("\n========== 湛江渔港渔获登记管理系统 ==========\n");
    printf("1. 录入渔获信息\n");
    printf("2. 记录管理（查询/修改/删除/排序）\n");
    printf("3. 按渔船编号统计\n");
    printf("4. 保存数据\n");
    printf("5. 从 CSV 文件导入\n");
    printf("6. 设置\n");
    printf("0. 退出\n");
    printf("==============================================\n");
    ansi_color_reset();
}

void gui_show_settings_menu(int auto_save_enabled)
{
    theme_color_on();
    printf("\n-------------- 设置 --------------\n");
    printf("1. 修改字体颜色\n");
    printf("2. 恢复默认颜色\n");
    printf("3. 致谢\n");
    printf("4. 自动保存：%s\n", auto_save_enabled ? "开启" : "关闭");
    printf("0. 返回主菜单\n");
    printf("----------------------------------\n");
    ansi_color_reset();
}

void gui_show_acknowledgements(void)
{
    theme_color_on();
    printf("\n---------- 致谢 ----------\n");
    ansi_color_reset();
    printf("%s", ACKNOWLEDGEMENT_TEXT);
    printf("--------------------------\n");
}

void gui_show_record_menu(void)
{
    theme_color_on();
    printf("\n---------- 显示所有信息 ----------\n");
    printf("1. 显示全部记录\n");
    printf("2. 按渔船编号查询\n");
    printf("3. 按记录编号查询\n");
    printf("4. 按品种/海域筛选\n");
    printf("5. 排序显示\n");
    printf("6. 修改记录\n");
    printf("7. 删除记录\n");
    printf("0. 返回主菜单\n");
    printf("----------------------------------\n");
    ansi_color_reset();
}

static void show_records(const char *const lines[], int n)
{
    int i;
    if (lines == NULL || n <= 0)
    {
        gui_show_empty();
        return;
    }
    for (i = 0; i < n; i++)
    {
        if (lines[i] != NULL)
        {
            printf("%s\n", lines[i]);
        }
    }
}

void gui_show_result(const char *title, const char *const lines[], int n)
{
    if (lines == NULL || n <= 0)
    {
        gui_show_no_match();
        return;
    }
    if (title != NULL)
    {
        theme_color_on();
        printf("\n%s\n", title);
        ansi_color_reset();
    }
    show_records(lines, n);
}

void gui_show_stats(const char *text)
{
    if (text == NULL || text[0] == '\0')
    {
        gui_show_no_match();
        return;
    }
    theme_color_on();
    printf("\n统计结果：\n");
    ansi_color_reset();
    printf("%s\n", text);
}

void gui_show_import_result(const char *path, int imported)
{
    ansi_color_on("32");
    printf("\nCSV 导入完成：%s\n", path);
    printf("成功导入：%d 条。\n", imported);
    ansi_color_reset();
}

void gui_show_success(const char *msg)
{
    ansi_color_on("32");
    printf("%s\n", msg == NULL ? "操作成功。" : msg);
    ansi_color_reset();
}

void gui_show_failure(const char *msg)
{
    ansi_color_on("31");
    printf("%s\n", msg == NULL ? "操作失败。" : msg);
    ansi_color_reset();
    wait_for_key();
}

void gui_show_empty(void)
{
    gui_show_warning("当前库为空。");
}

void gui_show_no_match(void)
{
    gui_show_warning("没有找到匹配的记录。");
}
