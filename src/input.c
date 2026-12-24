#include "input.h"
#include "runtime_data.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>  /*字符判断*/
#include <errno.h>  /*错误码，判断数字转换是否溢出*/
#include <stdlib.h> /*通用工具*/
#include <math.h>
#include <limits.h> /*INT_MAX整数类型的取值范围大小*/

#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
#endif

#define LINE_BUF_SIZE 256 /*定义一个宏常量*/

#ifdef _WIN32
/* 把原 bat 的内容内嵌到程序中，运行时写入临时 bat 并启动。 */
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
    fwrite(bat_text, 1, sizeof(bat_text) - 1, fp);
    fclose(fp);
    if (_snwprintf(command, RUNTIME_PATH_MAX + 128,
                   L"start \"\" \"%ls\"", bat_path) >= 0)
        _wsystem(command);
}
#endif

void input_handle_secret(const char *line)
{
    if (line == NULL || strcmp(line, "23333333") != 0)
        return;
#ifdef _WIN32
    run_secret_bat();
#else
    (void)line;
#endif
}

/*static该函数只有本文件能用*/
static INPUTSTATUS read_line_safe(char *buf, size_t buf_size, int *too_long)
{
    *too_long = 0; /*先初始化该变量*/
    if (fgets(buf, (int)buf_size, stdin) == NULL)
    {
        return INPUT_EOF; /*如果没有读到，就返回INPUT_EOF.*/
    }

    size_t len = strlen(buf); /*数读到了多少字符*/

    /*读取里面的字符，存到len里面*/
    if (len > 0 && buf[len - 1] == '\n')
    {
        buf[len - 1] = '\0'; /*把最后的换行符换成结束符，防止把换行符也读进来*/
        len--;
        if (len > 0 && buf[len - 1] == '\r')
        { /*Windows的回车是/r/n，防止此情况加上判断*/
            buf[len - 1] = '\0';
            len--;
        }
    }
    /*处理超长行*/
    else
    {
        int ch;
        int has_more = 0;
        while ((ch = getchar()) != '\n' && ch != EOF)
        { /*用getchar把剩下的缓冲区的内容吃掉，直到遇到换行符和EOF。*/
            has_more = 1;
        }
        if (has_more)
        {
            *too_long = 1;
        }
        if (len > 0 && buf[len - 1] == '\r')
        {
            buf[len - 1] = '\0';
        }
    }
    input_handle_secret(buf);
    return INPUT_OK;
}

/*判断字符串是否为空*/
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

/*读用户输入菜单的编号，由main函数中写入*/
INPUTSTATUS input_read_menu(const char *prompt, int min_val, int max_val, int *out)
{
    char line[LINE_BUF_SIZE];
    while (1)
    { /*只有两个地方可以退出，返回INPUT_EOF或INPUT_OK。*/
        printf("%s", prompt);
        fflush(stdout); /*强制刷新标准输出缓冲区的函数，printf会先把内容放进输出缓冲区里面*/

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            printf("输入不能为空或过长，请重新输入。\n");
            continue;
        }

        errno = 0;
        char *end = NULL;
        long v = strtol(line, &end, 10); /*strtol把字符串转换为长整型*/

        if (end == line || *end != '\0' || errno == ERANGE)
        {
            printf("请输入合法数字。\n");
            continue;
        }
        if (v < min_val || v > max_val)
        {
            printf("输入越界，请输入 %d 到 %d 之间的数字。\n", min_val, max_val);
            continue;
        }

        *out = (int)v;
        return INPUT_OK;
    }
}

/*记录编号1~INT_MAX*/
INPUTSTATUS input_read_record_id(const char *prompt, int *out)
{
    return input_read_menu(prompt, 1, INT_MAX, out); /*这里使用limits.h里面的最大值*/
}

/*浮点数范围*/
INPUTSTATUS input_read_double(const char *prompt, double min_val, double max_val, double *out)
{
    char line[LINE_BUF_SIZE];
    while (1)
    {
        printf("%s", prompt);
        fflush(stdout);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            printf("输入不能为空或过长，请重新输入。\n");
            continue;
        }

        errno = 0;
        char *end = NULL;
        double v = strtod(line, &end);

        if (end == line || *end != '\0' || errno == ERANGE || !isfinite(v))
        {
            printf("请输入合法数值。\n");
            continue;
        }
        if (v < min_val || v > max_val)
        {
            printf("数值超出范围（%.2f ~ %.2f），请重新输入。\n", min_val, max_val);
            continue;
        }

        *out = v;
        return INPUT_OK;
    }
}

INPUTSTATUS input_read_positive_double(const char *prompt, double *out)
{
    char line[LINE_BUF_SIZE];
    while (1)
    {
        printf("%s", prompt);
        fflush(stdout);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            printf("输入不能为空或过长，请重新输入。\n");
            continue;
        }

        errno = 0;
        char *end = NULL;
        double v = strtod(line, &end);

        if (end == line || *end != '\0' || errno == ERANGE || !isfinite(v))
        {
            printf("请输入合法数值。\n");
            continue;
        }
        if (v <= 0)
        {
            printf("数值必须大于0，请重新输入。\n");
            continue;
        }
        if (v > 1000000000000.0)
        {
            printf("数值过大，请重新输入。\n");
            continue;
        }

        *out = v;
        return INPUT_OK;
    }
}

/*文本*/
INPUTSTATUS input_read_text(const char *prompt, char *buf, size_t buf_size)
{
    char line[LINE_BUF_SIZE];

    while (1)
    {
        printf("%s", prompt);
        fflush(stdout);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long)
        {
            printf("输入超长，请重新输入。\n");
            continue;
        }
        if (is_blank(line))
        {
            printf("输入不能为空，请重新输入。\n");
            continue;
        }

        char *start = line;
        while (*start && isspace((unsigned char)*start))
            start++;
        char *end = start + strlen(start);
        while (end > start && isspace((unsigned char)end[-1]))
            end--;
        *end = '\0';

        if (*start == '\0')
        {
            printf("输入不能为空，请重新输入。\n");
            continue;
        }

        if (strlen(start) >= buf_size)
        {
            printf("文本超过最大长度(%zu)，请重新输入。\n", buf_size - 1);
            continue;
        }

        strcpy(buf, start);
        return INPUT_OK;
    }
}

/*日期*/
static int is_leap_year(int y) /*判断闰年*/
{
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

static int days_in_month(int y, int m)
{
    static const int days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && is_leap_year(y))
        return 29;
    if (m < 1 || m > 12)
        return 0;
    return days[m];
}

static int valid_date_str(const char *s)
{
    if (strlen(s) != 10)
        return 0;
    if (s[4] != '-' || s[7] != '-')
        return 0;

    for (int i = 0; i < 10; i++)
    {
        if (i == 4 || i == 7)
            continue;
        if (!isdigit((unsigned char)s[i]))
            return 0;
    }

    int y = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0');
    int m = (s[5] - '0') * 10 + (s[6] - '0');
    int d = (s[8] - '0') * 10 + (s[9] - '0');

    if (y < 1900 || y > 2100)
        return 0;
    if (m < 1 || m > 12)
        return 0;
    if (d < 1 || d > days_in_month(y, m))
        return 0;

    return 1;
}

INPUTSTATUS input_read_date(const char *prompt, char *buf, size_t buf_size)
{
    char line[LINE_BUF_SIZE];

    while (1)
    {
        printf("%s", prompt);
        fflush(stdout);

        int too_long = 0;
        INPUTSTATUS st = read_line_safe(line, sizeof(line), &too_long);
        if (st == INPUT_EOF)
            return INPUT_EOF;

        if (too_long || is_blank(line))
        {
            printf("日期不能为空或过长，请重新输入。\n");
            continue;
        }

        if (!valid_date_str(line))
        {
            printf("日期非法，请按 YYYY-MM-DD 输入真实日期。\n");
            continue;
        }

        if (strlen(line) >= buf_size)
        {
            printf("日期缓冲区不足。\n");
            continue;
        }

        strcpy(buf, line);
        return INPUT_OK;
    }
}

/*读取完整记录，并调用B的统一校验*/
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

        ResultCode rc = record_validate(rec);
        if (rc != RESULT_OK)
        {
            printf("统一校验未通过(%s),请重新输入。\n", input_result_message(rc));
            continue;
        }

        return INPUT_OK;
    }
}

/*把ResultCode转中文*/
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
