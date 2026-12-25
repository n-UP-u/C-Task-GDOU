/*
 * storage.c — 渔获数据 CSV 文件的读取与保存
 *
 * CSV 采用固定的英文表头和 7 列格式，不使用引号转义。因此写入的文本
 * 字段不能包含逗号或换行，这一点由 record_validate() 统一保证。
 * 读取时会逐行解析并复用同一校验函数，损坏的文件不会被悄悄接受。
 */

#include "storage.h"
#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/*
 * CSV 列顺序及中文对应：
 * data_id,boat_id,species,sea_area,weight,price,date
 * 数据编号,渔船编号,品种,海域,重量,单价,捕捞日期
 * 例如：1,B01,带鱼,东海,100.00,25.50,2026-12-20
 * 货值不在文件中存储，而是在需要时由重量 × 单价计算。
 */
static const char *expected_header =
    "data_id,boat_id,species,sea_area,weight,price,date";

/*
 * 原地位移并去掉字符串首尾的 ASCII 空白。
 * 先在开头找到第一个非空白字符并把余下内容整体左移，再从末尾截断。
 * 调用方保证 s 非空；函数无返回值。
 */
static void trim_whitespace(char *s)
{
    int i = 0;
    int j = 0;

    while (s[i] != '\0' && isspace((unsigned char)s[i]))
        i++;
    while (s[i] != '\0')
        s[j++] = s[i++];
    s[j] = '\0';
    while (j > 0 && isspace((unsigned char)s[j - 1]))
        s[--j] = '\0';
}

/*
 * 从 path 指向的 CSV 文件读取记录。
 *
 * 约定文件第 1 行为表头、第 2 行起为数据；空行和空文件都视为格式错误。
 * 数据行用 sscanf 一次拆成 8 个转换结果：前 7 个是实际字段，最后的
 * `%c` 用来捕获日期之后的任何非空白残留，从而拒绝多余列或脏数据。
 * 每行解析后再次执行 record_validate()，保证内存中的每条记录都合法。
 *
 * 错误处理：所有失败路径都关闭文件并设置 *err_line。已经成功解析的
 * 前序记录仍留在 records 中，*out_cnt 也可能大于 0，因此调用方必须把
 * 本次结果视为“失败且不可用”，不能只根据 out_cnt 继续使用数据。
 * 文件不存在（fopen 返回 NULL）按空库处理：返回 STORAGE_OK、条数 0。
 */
int storage_load(const char *path, CatchRecord *records, int *out_cnt, int *err_line)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];
    char buf[512];
    int line_now = 2;

    /* 输出参数必填；先初始化，避免调用方在失败时读到随机值。 */
    if (out_cnt == NULL || err_line == NULL)
        return ERR_BAD_ARG;
    *out_cnt = 0;
    *err_line = 0;
    if (records == NULL)
        return ERR_BAD_ARG;

    /* path 为 NULL 时使用可执行文件旁 data/catches.csv。 */
    if (path == NULL)
    {
        if (!runtime_data_path(STORAGE_FILE, default_path, sizeof(default_path)))
            return ERR_READ;
        path = default_path;
    }

    fp = fopen(path, "r");
    if (fp == NULL)
        /*
         * 首次运行尚无数据文件是正常情况，返回空数组和成功；
         * 其他打开失败也被这一分支归为“空库”，后续保存会再次报告错误。
         */
        return STORAGE_OK;

    /* 读取并验证表头。fgets 为 NULL 时需区分 I/O 错误和空文件。 */
    if (fgets(buf, sizeof(buf), fp) == NULL)
    {
        int read_error = ferror(fp);
        fclose(fp);
        *err_line = 1;
        return read_error ? ERR_READ : ERR_HEADER_MISMATCH;
    }
    /* 既没有读到换行又没有到文件尾，说明表头超过缓冲区容量。 */
    if (strchr(buf, '\n') == NULL && !feof(fp))
    {
        fclose(fp);
        *err_line = 1;
        return ERR_HEADER_MISMATCH;
    }
    trim_whitespace(buf);
    if (strcmp(buf, expected_header) != 0)
    {
        fclose(fp);
        *err_line = 1;
        return ERR_HEADER_MISMATCH;
    }

    /* 逐行读取数据记录；line_now 对应用户在编辑器中看到的行号。 */
    while (fgets(buf, sizeof(buf), fp) != NULL)
    {
        int data_id;
        char boat_id[MAX_ID_LEN];
        char species[MAX_SPECIES_LEN];
        char area[MAX_AREA_LEN];
        double weight;
        double price;
        char date[MAX_DATE_LEN];
        char extra;
        int fields;

        /* 长于 buf 的行会被截断；显式拒绝，避免把半行误当成一条记录。 */
        if (strchr(buf, '\n') == NULL && !feof(fp))
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }

        trim_whitespace(buf);
        /* 数据区中的空行不是合法记录，报告为当前行的列数/格式错误。 */
        if (buf[0] == '\0')
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }

        /* 解析前检查容量，确保最多写入 MAX_RECORD 条。 */
        if (*out_cnt >= MAX_RECORD)
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_TOO_MANY;
        }

        /*
         * 转换规则：
         *   %d         数据编号
         *   %19[^,]    最多 19 字节的渔船编号（遇逗号停止）
         *   %19[^,]    品种
         *   %49[^,]    海域
         *   %lf,%lf    重量、单价
         *   %10[^,]    日期
         *   末尾 %c    若日期后还有非空白字符则多读一项，使 fields 变 8
         * 列宽恰好对应目标数组容量，防止 sscanf 写入越界。
         */
        fields = sscanf(buf, "%d,%19[^,],%19[^,],%49[^,],%lf,%lf,%10[^,] %c",
                        &data_id, boat_id, species, area,
                        &weight, &price, date, &extra);

        /* 文本列允许前后空格，规格化后再保存。 */
        trim_whitespace(boat_id);
        trim_whitespace(species);
        trim_whitespace(area);
        trim_whitespace(date);

        /* 必须恰好 7 列，数据编号必须为正数。 */
        if (fields != COL_COUNT || data_id <= 0)
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }

        /* 先写入临时目标槽，再做统一业务校验；校验通过才增加计数。 */
        records[*out_cnt].id = data_id;
        strcpy(records[*out_cnt].vessel_id, boat_id);
        strcpy(records[*out_cnt].species, species);
        strcpy(records[*out_cnt].sea_area, area);
        records[*out_cnt].weight_kg = weight;
        records[*out_cnt].unit_price = price;
        strcpy(records[*out_cnt].catch_date, date);
        if (record_validate(&records[*out_cnt]) != RESULT_OK)
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }

        (*out_cnt)++;
        line_now++;
    }

    /* fgets 返回 NULL 也可能由读错误引起，需用 ferror 区分。 */
    if (ferror(fp))
    {
        *err_line = line_now;
        fclose(fp);
        return ERR_READ;
    }
    fclose(fp);
    return STORAGE_OK;
}

/*
 * 保存全部记录到 CSV。
 *
 * 写入步骤：打开同目录 .tmp 文件 → 写表头 → 逐条写数据 → fflush →
 * fclose → remove 旧文件 → rename 临时文件为目标文件。每步失败都会
 * 删除临时文件并返回相应错误。由于替换阶段先 remove 后 rename，
 * 若 rename 失败，旧目标文件已经不存在；调用方不应把失败理解成旧文件
 * 仍完整。记录应已通过校验，本函数只检查参数和数量，不重复校验字段。
 */
int storage_save(const char *path, const CatchRecord *records, int cnt)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];
    char tmp_path[RUNTIME_PATH_MAX + 8];
    int written;

    if (records == NULL || cnt < 0)
        return ERR_BAD_ARG;
    if (cnt > MAX_RECORD)
        return ERR_TOO_MANY;

    /* path 为空时使用默认数据文件；否则由调用方指定导入/保存的路径。 */
    if (path == NULL)
    {
        if (!runtime_data_path(STORAGE_FILE, default_path, sizeof(default_path)))
            return ERR_OPEN_SAVE;
        path = default_path;
    }

    /* 临时文件名在目标后追加 .tmp，并检查是否超出缓冲区。 */
    written = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    if (written < 0 || (size_t)written >= sizeof(tmp_path))
        return ERR_OPEN_SAVE;

    fp = fopen(tmp_path, "w");
    if (fp == NULL)
        return ERR_OPEN_SAVE;

    /* 先写表头；一旦失败就关闭并清理临时文件。 */
    if (fprintf(fp, "%s\n", expected_header) < 0)
    {
        fclose(fp);
        remove(tmp_path);
        return ERR_WRITE;
    }

    /*
     * 逐条写数据。浮点数统一保留两位小数，文本字段不含分隔符
     * （由记录校验保证）；每个字段之间用逗号连接，末尾换行。
     */
    for (int i = 0; i < cnt; i++)
    {
        if (fprintf(fp, "%d,%s,%s,%s,%.2f,%.2f,%s\n",
                    records[i].id,
                    records[i].vessel_id,
                    records[i].species,
                    records[i].sea_area,
                    records[i].weight_kg,
                    records[i].unit_price,
                    records[i].catch_date) < 0)
        {
            fclose(fp);
            remove(tmp_path);
            return ERR_WRITE;
        }
    }

    /* 刷新用户态缓冲并检查关闭结果，确保内容真正写入文件。 */
    if (fflush(fp) != 0)
    {
        fclose(fp);
        remove(tmp_path);
        return ERR_WRITE;
    }
    if (fclose(fp) != 0)
    {
        remove(tmp_path);
        return ERR_WRITE;
    }

    /* 用完整的临时文件替换旧数据文件。 */
    remove(path);
    if (rename(tmp_path, path) != 0)
    {
        remove(tmp_path);
        return ERR_WRITE;
    }
    return STORAGE_OK;
}
