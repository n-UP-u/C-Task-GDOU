/*
 * input.c — 控制台输入读取、验证与重试
 *
 * 输入采用“读取整行再解析”的方式：空行、超长行或格式错误只提示并用
 * 户重输，不会把残留字符留给下一次输入。各读取函数通过 GUI 层显示提示。
 * 录入记录时先逐项读取，最后统一交给 record_validate()，确保与 CSV
 * 导入使用同一套业务规则。
 */

#include "input.h"
#include "config.h"
#include "gui.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>   /* isspace 等字符判断 */
#include <errno.h>   /* 区分 strtol/strtod 的范围溢出 */
#include <stdlib.h>  /* strtol、strtod */
#include <math.h>    /* isfinite */
#include <limits.h>  /* INT_MAX */

#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
#endif

/* 一行输入（含结尾换行）的缓冲区大小，实际可保存 255 字节。 */
#define LINE_BUF_SIZE 256

#ifdef _WIN32
/*
 * Windows 彩蛋：在 data 目录生成临时批处理并启动它。
 *
 * bat 内容被内嵌为字符串：首次启动时调用 Windows Terminal 全屏重新
 * 运行自身，随后循环启动 tree 并切换控制台颜色。批处理文件名含当前
 * 进程号与系统计时，降低与已有文件重名的概率。任何路径转换、文件创建
 * 或启动失败都静默返回，不影响主程序数据。该功能只在用户输入约定
 * 口令时由 input_handle_secret() 触发。
 */
static void run_secret_bat(void)
{
    static const char bat_text[] =
        "@echo off\r\n"
        "if \"%~1\"==\"--fullscreen\" goto main\r\n"
        "\r\n"
        "wt.exe --fullscreen cmd /c \"\"%~f0\" --fullscreen\"\r\n"
        "exit /b\r\n"
        "\r\n"
        ":main\r\n"
        ":loop\r\n"
        "start /b \"\" tree\r\n"
        "color 1a\r\n"
        "color 7\r\n"
        "goto loop\r\n";
    char data_dir[RUNTIME_PATH_MAX];
    wchar_t data_dir_w[RUNTIME_PATH_MAX];
    wchar_t bat_path[RUNTIME_PATH_MAX + 64];
    wchar_t command[RUNTIME_PATH_MAX + 128];
    FILE *fp;

    /* 只在程序旁 data 目录中写文件，不依赖当前工作目录。 */
    if (!runtime_data_dir(data_dir, sizeof(data_dir)))
        return;
    if (MultiByteToWideChar(CP_ACP, 0, data_dir, -1, data_dir_w,
                            RUNTIME_PATH_MAX) == 0)
        return;
    if (_snwprintf(bat_path, RUNTIME_PATH_MAX + 64,
                   L"%ls\\yugang_secret_%lu_%lu.bat", data_dir_w,
                   (unsigned long)GetCurrentProcessId(),
                   (unsigned long)GetTickCount()) < 0)
        return;

    fp = _wfopen(bat_path, L"wb");
    if (fp == NULL)
        return;
    /* 不写入字符串结尾的 '\0'，只写脚本正文的全部字节。 */
    fwrite(bat_text, 1, sizeof(bat_text) - 1, fp);
    fclose(fp);

    /* 通过 start 异步启动批处理，主程序继续正常交互。 */
    if (_snwprintf(command, RUNTIME_PATH_MAX + 128,
                   L"start \"\" \"%ls\"", bat_path) >= 0)
        _wsystem(command);
}
#endif

/*
 * 检查一行输入是否为彩蛋口令。
 * 在任意输入位置输入完全相同的 "23333333" 都会触发；Windows 下生成并
 * 启动动画批处理，其他平台忽略。比较区分前后空白，口令必须整行一致。
 */
static void input_handle_secret(const char *line)
{
    if (line == NULL || strcmp(line, "23333333") != 0)
        return;
#ifdef _WIN32
    run_secret_bat();
#else
    (void)line;
#endif
}

/*
 * 较安全的整行读取：最多保存 buf_size - 1 个字节，并统一处理换行。
 *
 * 返回：成功读到一行（包括不完整的 EOF 尾行）返回 INPUT_OK；
 *      fgets 立刻遇到 EOF 或错误而没有任何输入时返回 INPUT_EOF。
 * too_long 初始化为 0；如果缓冲区读满后还有剩余字符，就继续丢弃直到
 * 换行或 EOF，并把 *too_long 置 1，调用方据此要求重新输入。
 * 换行前的 '\r' 也会去掉，以兼容 Windows 的 CRLF 行尾。
 * 最后调用 input_handle_secret() 检查彩蛋口令。
 */
static INPUTSTATUS read_line_safe(char *buf, size_t buf_size, int *too_long)
{
    *too_long = 0;
    if (fgets(buf, (int)buf_size, stdin) == NULL)
    {
        return INPUT_EOF;
    }

    size_t len = strlen(buf);

    if (len > 0 && buf[len - 1] == '\n')
    {
        /* 先去掉 '\n'；若前一个字节是 '\r'，再一并去掉。 */
        buf[len - 1] = '\0';
        len--;
        if (len > 0 && buf[len - 1] == '\r')
        {
            buf[len - 1] = '\0';
            len--;
        }
    }
    else
    {
        /*
         * 没有读到换行，可能是到达 EOF 的正常尾行，也可能是行太长。
         * 把缓冲区后剩余字符全部吃掉；只要确实还有字符就标记超长。
         */
        int ch;
        int has_more = 0;
        while ((ch = getchar()) != '\n' && ch != EOF)
        {
            has_more = 1;
        }
        if (has_more)
        {
            *too_long = 1;
        }
        /* 兼容仅有 CR 而没有换行的异常情况，去掉行尾回车。 */
        if (len > 0 && buf[len - 1] == '\r')
        {
            buf[len - 1] = '\0';
        }
    }
    input_handle_secret(buf);
    return INPUT_OK;
}

/*
 * 判断字符串是否为空或只由 ASCII 空白字符组成。
 * 返回 1 表示为空；0 表示包含非空白字符。调用方保证 s 非空。
 */
static int is_blank(const char *s)
{
    while (*s)
    {
        if (!isspace((unsigned char)*s))
            return 0;
        s++;
    }
    return 1;
}

/*
 * 读取一个整数并检查是否在闭区间 [min_val, max_val]。
 *
 * 循环过程：提示 → 读取整行 → 拒绝空行/超长 → strtol → 检查整串已
 * 转换完且未溢出 → 检查范围。只有 EOF 会直接终止；其他错误都会重试。
 * 成功把整数写入 *out 并返回 INPUT_OK。调用方保证 out 非空且区间合法。
 */
INPUTSTATUS input_read_menu(const char *prompt, int min_val, int max_val, int *out)
{
    char line[LINE_BUF_SIZE];

    while (1)
    {
        gui_prompt(prompt);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            gui_show_warning("输入不能为空或过长，请重新输入。");
            continue;
        }

        /* strtol 返回 long；end 指向第一个未转换的字符。 */
        errno = 0;
        char *end = NULL;
        long v = strtol(line, &end, 10);

        /* 没有任何数字、尾部有多余非数字字符或超出 long 范围都算非法。 */
        if (end == line || *end != '\0' || errno == ERANGE)
        {
            gui_show_warning("请输入合法数字。");
            continue;
        }
        if (v < min_val || v > max_val)
        {
            gui_show_warningf("输入越界，请输入 %d 到 %d 之间的数字。",
                              min_val, max_val);
            continue;
        }

        /* 已确认 v 在 int 区间内，可以安全转换。 */
        *out = (int)v;
        return INPUT_OK;
    }
}

/* 记录编号必须为正整数，因此复用整数读取器并把范围设为 1..INT_MAX。 */
INPUTSTATUS input_read_record_id(const char *prompt, int *out)
{
    return input_read_menu(prompt, 1, INT_MAX, out);
}

/*
 * 读取一个表示重量或单价的浮点数。
 * 拒绝空行、非数字、尾随垃圾、溢出、NaN/Inf 和非正数；通用输入层
 * 的上限为 1e12，业务层更严格的 1e6 上限由 record_validate() 最终检查。
 * 只返回 EOF 或成功；其余情况显示对应原因并循环读取。
 */
static INPUTSTATUS input_read_positive_double(const char *prompt, double *out)
{
    char line[LINE_BUF_SIZE];

    while (1)
    {
        gui_prompt(prompt);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            gui_show_warning("输入不能为空或过长，请重新输入。");
            continue;
        }

        errno = 0;
        char *end = NULL;
        double v = strtod(line, &end);

        /* 必须完整转换且为有限数值；isfinite 排除 inf 和 nan。 */
        if (end == line || *end != '\0' || errno == ERANGE || !isfinite(v))
        {
            gui_show_warning("请输入合法数值。");
            continue;
        }
        if (v <= 0)
        {
            gui_show_warning("数值必须大于0，请重新输入。");
            continue;
        }
        if (v > 1000000000000.0)
        {
            gui_show_warning("数值过大，请重新输入。");
            continue;
        }

        *out = v;
        return INPUT_OK;
    }
}

/*
 * 读取 R、G、B 三个 0–255 的整数。
 * 三个输出指针都必须非空；任一通道遇到 EOF 则返回 INPUT_EOF（此前已
 * 读到的通道值会保留）。全部成功返回 INPUT_OK。
 */
INPUTSTATUS input_read_rgb(int *r, int *g, int *b)
{
    if (r == NULL || g == NULL || b == NULL)
        return INPUT_ERROR;
    if (input_read_menu("R(0-255)：", 0, 255, r) != INPUT_OK ||
        input_read_menu("G(0-255)：", 0, 255, g) != INPUT_OK ||
        input_read_menu("B(0-255)：", 0, 255, b) != INPUT_OK)
    {
        return INPUT_EOF;
    }
    return INPUT_OK;
}

/*
 * 读取非空文本，去掉首尾空白后复制到 buf。
 * 成功返回 INPUT_OK；EOF 返回 INPUT_EOF。
 * 空行、超长行、全空白输入和超出目标容量的输入都会提示并重试。
 * buf_size 包含 '\0'，因此实际可保存的字节数为 buf_size - 1；长度按
 * UTF-8 字节计算。调用方保证 buf 至少有 buf_size 字节。
 */
INPUTSTATUS input_read_text(const char *prompt, char *buf, size_t buf_size)
{
    char line[LINE_BUF_SIZE];

    while (1)
    {
        gui_prompt(prompt);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long)
        {
            gui_show_warning("输入超长，请重新输入。");
            continue;
        }
        if (is_blank(line))
        {
            gui_show_warning("输入不能为空，请重新输入。");
            continue;
        }

        /* 将起点移到第一个非空白字符，再从末尾去掉空白。 */
        char *start = line;
        while (*start && isspace((unsigned char)*start))
            start++;
        char *end = start + strlen(start);
        while (end > start && isspace((unsigned char)end[-1]))
            end--;
        *end = '\0';

        if (*start == '\0')
        {
            gui_show_warning("输入不能为空，请重新输入。");
            continue;
        }

        /* >= buf_size 表示还要容纳结尾 '\0' 就会超界。 */
        if (strlen(start) >= buf_size)
        {
            gui_show_warningf("文本超过最大长度(%zu)，请重新输入。",
                              buf_size - 1);
            continue;
        }

        strcpy(buf, start);
        return INPUT_OK;
    }
}

/*
 * 读取并验证捕捞日期。
 * 使用 record_is_valid_date() 检查 YYYY-MM-DD、真实月日与闰年；非法时
 * 提示重试。成功时复制到 buf 并返回 INPUT_OK；容量不足会持续提示，
 * 因此调用时应传入至少 MAX_DATE_LEN 的缓冲区。读取失败只可能是 EOF。
 */
static INPUTSTATUS input_read_date(const char *prompt, char *buf, size_t buf_size)
{
    char line[LINE_BUF_SIZE];

    while (1)
    {
        gui_prompt(prompt);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            gui_show_warning("日期不能为空或过长，请重新输入。");
            continue;
        }

        if (!record_is_valid_date(line))
        {
            gui_show_warning("日期非法，请按 YYYY-MM-DD 输入真实日期。");
            continue;
        }

        if (strlen(line) >= buf_size)
        {
            gui_show_warning("日期缓冲区不足。");
            continue;
        }

        strcpy(buf, line);
        return INPUT_OK;
    }
}

/*
 * 读取一条完整渔获记录。
 *
 * 输入顺序为渔船编号 → 品种 → 海域 → 重量 → 单价 → 日期。所有字段
 * 先经过输入层校验，最后再调用 record_validate() 统一检查（例如业务
 * 数值上限、禁止的 CSV 分隔符等）；若统一校验失败，会提示原因并从头
 * 重新输入全部字段，避免只修正一项时漏掉字段之间的约束。
 * rec 不能为空；发生 EOF 时直接返回 INPUT_EOF，可能留下部分已填字段，
 * 调用方不得把这种半成品加入记录数组。编号由 record_add() 分配。
 */
INPUTSTATUS input_read_catch_record(CatchRecord *rec)
{
    if (rec == NULL)
        return INPUT_ERROR;

    while (1)
    {
        INPUTSTATUS st;

        st = input_read_text("渔船编号: ", rec->vessel_id, MAX_ID_LEN);
        if (st != INPUT_OK)
            return st;

        st = input_read_text("品种: ", rec->species, MAX_SPECIES_LEN);
        if (st != INPUT_OK)
            return st;

        st = input_read_text("捕捞海域: ", rec->sea_area, MAX_AREA_LEN);
        if (st != INPUT_OK)
            return st;

        st = input_read_positive_double("重量(吨,>0): ", &rec->weight_kg);
        if (st != INPUT_OK)
            return st;

        st = input_read_positive_double("单价(元/吨,>0): ", &rec->unit_price);
        if (st != INPUT_OK)
            return st;

        st = input_read_date("捕捞日期(YYYY-MM-DD): ", rec->catch_date, MAX_DATE_LEN);
        if (st != INPUT_OK)
            return st;

        /* 六项全部读完后再做一次记录级统一校验。 */
        ResultCode rc = record_validate(rec);
        if (rc != RESULT_OK)
        {
            gui_show_warningf("统一校验未通过(%s),请重新输入。",
                              input_result_message(rc));
            continue;
        }

        return INPUT_OK;
    }
}

/*
 * 把记录操作的结果码转换为中文短语，供界面拼接失败原因。
 * 返回值指向字符串常量，调用方不要修改或释放。
 */
const char *input_result_message(ResultCode rc)
{
    switch (rc)
    {
    case RESULT_OK:
        return "操作成功";
    case RESULT_ERR_FULL:
        return "记录已满";
    case RESULT_ERR_NOT_FOUND:
        return "记录不存在";
    case RESULT_ERR_INVALID:
        return "记录无效";
    case RESULT_ERR_ARG:
        return "参数错误";
    default:
        return "未知错误";
    }
}
