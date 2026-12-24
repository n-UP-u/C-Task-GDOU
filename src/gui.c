#include <stdio.h>
#include <string.h>
#include "gui.h"
#include "input.h"

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

static RGBColor theme_color = {0, 0, 0};
static int color_available = 1;
static int theme_enabled = 0;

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
    }
}

static void ansi_color_on(const char *code)
{
    if (color_available && theme_enabled)
    {
        printf("\x1b[%sm", code);
    }
}

static void ansi_color_reset(void)
{
    if (color_available && theme_enabled)
    {
        printf("\x1b[0m");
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

int gui_set_text_color(int r, int g, int b)
{
    RGBColor color;
    if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
        return 0;
    color.r = r;
    color.g = g;
    color.b = b;
    gui_set_color(&color);
    return 1;
}

void gui_reset_text_color(void)
{
    gui_reset_color();
}

static int read_line(const char *prompt, char *buf, int size)
{
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, size, stdin) == NULL)
    {
        return 0;
    }
    if (strchr(buf, '\n') == NULL)
    {
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
        {
            /* 清掉这一行多出来的字符 */
        }
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    input_handle_secret(buf);
    return 1;
}

static int read_int(const char *prompt, int *value)
{
    char line[64];
    if (!read_line(prompt, line, sizeof(line)))
    {
        return 0;
    }
    return sscanf(line, "%d", value) == 1;
}

static int read_double(const char *prompt, double *value)
{
    char line[64];
    if (!read_line(prompt, line, sizeof(line)))
    {
        return 0;
    }
    return sscanf(line, "%lf", value) == 1;
}

void gui_show_menu(void)
{
    gui_init_console();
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

void gui_show_settings_menu(void)
{
    theme_color_on();
    printf("\n-------------- 设置 --------------\n");
    printf("1. 修改字体颜色\n");
    printf("2. 恢复默认颜色\n");
    printf("3. 致谢\n");
    printf("0. 返回主菜单\n");
    printf("----------------------------------\n");
    ansi_color_reset();
}

int gui_read_settings_choice(void)
{
    int choice;
    while (1)
    {
        if (!read_int("请选择(0-3)：", &choice))
            return -1;
        if (choice >= SET_EXIT && choice <= SET_ACKNOWLEDGEMENTS)
            return choice;
        printf("输入无效，请重新选择。\n");
    }
}

void gui_show_acknowledgements(void)
{
    theme_color_on();
    printf("\n---------- 致谢 ----------\n");
    ansi_color_reset();
    printf("%s", ACKNOWLEDGEMENT_TEXT);
    printf("--------------------------\n");
}

int gui_input_rgb(int *r, int *g, int *b)
{
    if (!read_int("R(0-255)：", r) || *r < 0 || *r > 255 ||
        !read_int("G(0-255)：", g) || *g < 0 || *g > 255 ||
        !read_int("B(0-255)：", b) || *b < 0 || *b > 255)
    {
        return 0;
    }
    return 1;
}

int gui_read_menu_choice(void)
{
    int choice;
    while (1)
    {
        if (!read_int("请选择菜单项(0-6)：", &choice))
        {
            return -1;
        }
        if (choice >= MENU_EXIT && choice <= MENU_SETTINGS)
        {
            return choice;
        }
        printf("输入无效，请重新选择。\n");
    }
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

int gui_read_record_choice(void)
{
    int choice;
    while (1)
    {
        if (!read_int("请选择(0-7)：", &choice))
        {
            return -1;
        }
        if (choice >= REC_EXIT && choice <= REC_DELETE)
        {
            return choice;
        }
        printf("输入无效，请重新选择。\n");
    }
}

int gui_input_record(char boat[], int boat_size,
                     char species[], int species_size,
                     char area[], int area_size,
                     double *weight, double *price,
                     char date[], int date_size)
{
    if (!read_line("渔船编号：", boat, boat_size) ||
        boat[0] == '\0' ||
        !read_line("品种：", species, species_size) ||
        species[0] == '\0' ||
        !read_line("捕捞海域：", area, area_size) ||
        area[0] == '\0' ||
        !read_double("重量：", weight) ||
        !read_double("单价：", price) ||
        !read_line("捕捞日期(YYYY-MM-DD)：", date, date_size) ||
        date[0] == '\0')
    {
        return 0;
    }

    if (*weight <= 0 || *price < 0)
    {
        return 0;
    }
    return 1;
}

int gui_input_record_id(void)
{
    int id;
    if (!read_int("请输入记录编号：", &id) || id <= 0)
    {
        return -1;
    }
    return id;
}

int gui_input_filter(int *type, char keyword[], int size)
{
    int choice;
    printf("筛选方式：1. 按品种  2. 按捕捞海域\n");
    if (!read_int("请选择(1/2)：", &choice))
    {
        return 0;
    }
    if (choice != 1 && choice != 2)
    {
        return 0;
    }
    if (!read_line(choice == 1 ? "请输入品种：" : "请输入捕捞海域：",
                   keyword, size) ||
        keyword[0] == '\0')
    {
        return 0;
    }
    *type = choice;
    return 1;
}

int gui_input_boat(char boat[], int size)
{
    if (!read_line("请输入渔船编号：", boat, size) ||
        boat[0] == '\0')
    {
        return 0;
    }
    return 1;
}

int gui_input_csv_path(char path[], int size)
{
    int len;
    if (!read_line("请输入 CSV 文件路径：", path, size) ||
        path[0] == '\0')
    {
        return 0;
    }
    /* 拖拽文件到终端时，路径两端可能带双引号，这里顺手去掉 */
    len = (int)strlen(path);
    if (len >= 2 && path[0] == '"' && path[len - 1] == '"')
    {
        memmove(path, path + 1, (size_t)(len - 2));
        path[len - 2] = '\0';
    }
    return 1;
}

int gui_input_save_path(char path[], int size)
{
    int len;
    if (!read_line("请输入保存文件路径：", path, size) ||
        path[0] == '\0')
    {
        return 0;
    }
    len = (int)strlen(path);
    if (len >= 2 && path[0] == '"' && path[len - 1] == '"')
    {
        memmove(path, path + 1, (size_t)(len - 2));
        path[len - 2] = '\0';
    }
    return 1;
}

void gui_show_records(const char *const lines[], int n)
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
    gui_show_records(lines, n);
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

void gui_show_import_result(const char *path, int imported, int skipped)
{
    theme_color_on();
    printf("\nCSV 导入完成：%s\n", path);
    ansi_color_reset();
    printf("成功导入：%d 条，跳过：%d 条。\n", imported, skipped);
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
}

void gui_show_empty(void)
{
    printf("当前库为空。\n");
}

void gui_show_no_match(void)
{
    printf("没有找到匹配的记录。\n");
}

void gui_pause(void)
{
    char line[32];
    printf("按回车键继续...");
    fflush(stdout);
    if (fgets(line, sizeof(line), stdin) != NULL)
    {
        line[strcspn(line, "\r\n")] = '\0';
        input_handle_secret(line);
    }
}
