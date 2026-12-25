/*
 * gui.c — 终端界面输出（ANSI 颜色、菜单、结果表格与提示）
 *
 * 业务模块不直接 printf，而是把要显示的文字交给本模块，方便统一控制
 * 颜色和交互方式。颜色优先级：成功/失败/警告等语义色固定不变；主菜单
 * 和结果标题可使用用户设置的主题色。终端不支持 ANSI 时仍正常输出文字。
 */

/* 在引入任何系统头文件前声明 POSIX 接口，供 termios/isatty 使用。 */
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

/* 主题颜色的三个分量；初始为黑色，但只有 theme_enabled=1 时才生效。 */
static RGBColor theme_color = {0, 0, 0};
/* 当前终端是否可使用 ANSI 颜色序列；Windows 初始化失败时置 0。 */
static int color_available = 1;
/* 是否已启用用户主题色。 */
static int theme_enabled = 0;
/*
 * 当前是否输出了尚未复位的前景色序列。用于保证恢复序列只输出一次，
 * 避免在未着色时多余地发送 ANSI 控制码。
 */
static int ansi_active = 0;

/* 设置菜单“致谢”页的固定文本；最后一行是输入层识别的彩蛋口令。 */
static const char *ACKNOWLEDGEMENT_TEXT =
    "创作者：陈扬帆,陈振华,龚星宇,李尔玄,黎昊扬,谢瑾翰(排名不分先后)\n"
    "感谢指导老师对本项目的悉心指导\n"
    "神秘数字:23333333\n";

/*
 * 启用用户主题色作为当前前景色。
 * 只有在终端支持颜色且用户已设置主题时输出 24 位真彩色转义序列
 * "\x1b[38;2;R;G;Bm"，并标记 ansi_active。不换行。
 */
static void theme_color_on(void)
{
    if (color_available && theme_enabled)
    {
        printf("\x1b[38;2;%d;%d;%dm",
               theme_color.r, theme_color.g, theme_color.b);
        ansi_active = 1;
    }
}

/*
 * 启用一个固定的 ANSI 前景色（例如 "33" 为黄色）。
 * 终端不支持颜色时什么也不做，文字仍照常输出。
 */
static void ansi_color_on(const char *code)
{
    if (color_available)
    {
        printf("\x1b[%sm", code);
        ansi_active = 1;
    }
}

/*
 * 若当前有活动颜色则发送 "\x1b[0m" 恢复终端默认前景色。
 * 恢复后清除标记，防止重复发送，也避免影响调用方的终端状态。
 */
static void ansi_color_reset(void)
{
    if (color_available && ansi_active)
    {
        printf("\x1b[0m");
        ansi_active = 0;
    }
}

/*
 * 初始化控制台显示环境。
 * Windows：将输入、输出代码页都设为 UTF-8（65001），再尝试为输出句柄
 * 开启虚拟终端处理以便解释 ANSI 序列；若句柄无效或设置失败，仅关闭
 * 颜色功能，不影响纯文本交互。其他平台无需初始化。
 */
void gui_init_console(void)
{
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (handle == INVALID_HANDLE_VALUE || !GetConsoleMode(handle, &mode) ||
        !SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
    {
        color_available = 0;
    }
#endif
}

/*
 * 设置主题色。先检查指针和各通道范围；任一非法就恢复默认颜色。
 * 本函数只更新内存状态，真正的 ANSI 序列在下次绘制标题时输出。
 */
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

/* 清除主题色；之后只有语义提示的固定黄/绿/红色生效。 */
void gui_reset_color(void)
{
    theme_enabled = 0;
}

/*
 * 以黄色显示输入提示并立即刷新输出流。
 * 提示字符串可能不以换行结尾，fflush 可确保它在等待用户输入前出现。
 */
void gui_prompt(const char *prompt)
{
    ansi_color_on("33");
    fputs(prompt == NULL ? "" : prompt, stdout);
    ansi_color_reset();
    fflush(stdout);
}

/* 以黄色输出一行警告；不等待按键。 */
void gui_show_warning(const char *msg)
{
    ansi_color_on("33");
    printf("%s\n", msg == NULL ? "" : msg);
    ansi_color_reset();
}

/*
 * 支持 printf 风格格式化的黄色提示。
 * 若 format 为 NULL 则只输出一个空行，避免向 vprintf 传空指针。
 */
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

/*
 * 等待用户按键，用于让失败信息停留到用户看清为止。
 *
 * Windows 使用不回显的 _getch()。POSIX 终端中临时关闭行缓冲和回显，
 * 通过 VMIN=1 等待一个字符，然后恢复原终端属性；不是交互终端或设置
 * 属性失败时退回 getchar()。函数最后换行，避免后续提示粘在提示语后。
 */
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
            /* 关闭规范模式（逐字符返回）和回显，一次读一个字节。 */
            raw = original;
            raw.c_lflag &= ~((tcflag_t)(ICANON | ECHO));
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;
            if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0)
            {
                (void)getchar();
                /* 无论读到什么，都恢复进入前的终端模式。 */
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

/*
 * 显示主菜单。编号分别对应 gui.h 中的 MENU_* 常量，main 的 switch
 * 按同一编号分派操作。菜单文字和边框使用主题色。
 */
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

/*
 * 显示设置菜单，并把当前自动保存状态显示在选项 4 后。
 * 参数 auto_save_enabled 非 0 显示“开启”，为 0 显示“关闭”。
 */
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

/* 显示致谢页：标题使用主题色，正文用终端默认颜色。 */
void gui_show_acknowledgements(void)
{
    theme_color_on();
    printf("\n---------- 致谢 ----------\n");
    ansi_color_reset();
    printf("%s", ACKNOWLEDGEMENT_TEXT);
    theme_color_on();
    printf("--------------------------\n");
}

/*
 * 显示记录管理子菜单。编号与 REC_* 常量对应，主循环据此调用相应
 * 的查询、筛选、排序、修改或删除流程。
 */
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

/*
 * 逐行打印表格/结果内容。空指针项被跳过；当数组为空时改显示“库为空”。
 * lines 中的每个字符串在调用期间必须有效。
 */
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

/*
 * 显示带标题的一组结果行（通常是表格）。标题使用主题色。
 * 空结果按“没有找到匹配的记录”提示；真正的空库由调用方在传入前
 * 通过 gui_show_empty() 处理，因此这里不重复区分两种空状态。
 */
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

/* 显示统计结果；text 为空（没有可显示内容）时按无匹配处理。 */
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

/* 用绿色显示 CSV 导入的文件路径和条数，不等待按键。 */
void gui_show_import_result(const char *path, int imported)
{
    ansi_color_on("32");
    printf("\nCSV 导入完成：%s\n", path);
    printf("成功导入：%d 条。\n", imported);
    ansi_color_reset();
}

/* 用绿色显示成功信息；msg 为 NULL 时使用默认文字。 */
void gui_show_success(const char *msg)
{
    ansi_color_on("32");
    printf("%s\n", msg == NULL ? "操作成功。" : msg);
    ansi_color_reset();
}

/*
 * 用红色显示失败信息，随后等待按键。这样在交互终端中用户不会因为
 * 下一条菜单立刻刷新而看不到错误；批处理/管道输入下会读取一个字符。
 */
void gui_show_failure(const char *msg)
{
    ansi_color_on("31");
    printf("%s\n", msg == NULL ? "操作失败。" : msg);
    ansi_color_reset();
    wait_for_key();
}

/* 空库的固定黄色提示。 */
void gui_show_empty(void)
{
    gui_show_warning("当前库为空。");
}

/* 查询/筛选无结果的固定黄色提示。 */
void gui_show_no_match(void)
{
    gui_show_warning("没有找到匹配的记录。");
}
