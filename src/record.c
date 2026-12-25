/*
 * record.c — 记录合法性校验与记录数组的增、删、改、查
 *
 * 这里的函数不访问文件，也不向控制台输出。所有入口共用同一套字段规则，
 * 使手工录入、CSV 导入和修改记录受到相同的约束。数组操作按记录编号
 * 查找元素；排列顺序由查询/排序模块处理，本模块不改变相对顺序。
 */

#include "record.h"

#include <math.h>
#include <string.h>
#include <stdio.h>

/*
 * 检查一个以 '\0' 结尾的字符串能否用于 CSV 的非数值字段。
 * 条件：指针有效；max_len > 0；长度在 1 到 max_len-1 之间（必须容纳
 * 结尾 '\0'）；内容不含逗号、回车或换行。最后一条既保护 CSV 列结构，
 * 也避免把一条记录拆成多行。
 * 返回 1 表示合法，0 表示非法。长度按字节计数，因此中文会占多个字节。
 */
static int is_valid_str(const char *s, int max_len)
{
    if (!s || max_len <= 0)
        return 0;

    int len = 0;
    while (len < max_len && s[len])
    {
        /* 这些字符会破坏 CSV 的列分隔或行结构，不能原样写回文件。 */
        if (s[len] == ',' || s[len] == '\n' || s[len] == '\r')
            return 0;
        len++;
    }
    return (len > 0 && len < max_len);
}

/*
 * 检查日期是否为真实存在的 YYYY-MM-DD。
 *
 * 先验证固定格式，再用 sscanf 取年、月、日，最后根据月份表和闰年
 * 规则检查日号。例如 2026-02-29 和 2026-04-31 都会被拒绝。
 * 年份限定在 1900–2100，避免明显不合理的业务日期。
 * 返回 1 表示日期合法，0 表示格式或日期非法。
 */
int record_is_valid_date(const char *date)
{
    if (!date || strlen(date) != 10)
        return 0;

    /* 第 4、7 位必须是 '-'，其余位置必须是十进制数字。 */
    for (int i = 0; i < 10; i++)
    {
        if (i == 4 || i == 7)
        {
            if (date[i] != '-')
                return 0;
        }
        else if (date[i] < '0' || date[i] > '9')
            return 0;
    }

    int y, m, d;
    if (sscanf(date, "%4d-%2d-%2d", &y, &m, &d) != 3)
        return 0;
    if (y < 1900 || y > 2100)
        return 0;
    if (m < 1 || m > 12 || d < 1 || d > 31)
        return 0;

    /* 平年各月天数；二月遇到闰年时改为 29 天。 */
    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0))
        days[1] = 29;
    return d <= days[m - 1];
}

/*
 * 统一校验一条记录的完整内容。
 * 重量、单价必须是有限且大于 0 的数，并设置 1,000,000 的上限，防止
 * 明显异常的数量或输入溢出参与货值计算。三个文本字段不能为空，不能
 * 包含会破坏 CSV 的字符；日期必须为真实日期。
 * 记录编号由增改函数分配，因此这里不检查 id。
 */
ResultCode record_validate(const CatchRecord *rec)
{
    if (!rec)
        return RESULT_ERR_ARG;
    if (!isfinite(rec->weight_kg) || rec->weight_kg <= 0 ||
        rec->weight_kg > 1000000.0)
        return RESULT_ERR_INVALID;
    if (!isfinite(rec->unit_price) || rec->unit_price <= 0 ||
        rec->unit_price > 1000000.0)
        return RESULT_ERR_INVALID;
    if (!is_valid_str(rec->vessel_id, MAX_ID_LEN))
        return RESULT_ERR_INVALID;
    if (!is_valid_str(rec->species, MAX_SPECIES_LEN))
        return RESULT_ERR_INVALID;
    if (!is_valid_str(rec->sea_area, MAX_AREA_LEN))
        return RESULT_ERR_INVALID;
    if (!record_is_valid_date(rec->catch_date))
        return RESULT_ERR_INVALID;
    return RESULT_OK;
}

/*
 * 在数组前 count 个元素中线性查找指定编号。
 * 返回数组下标（0..count-1）；找不到或参数非法返回 -1。
 * 该下标只在本模块的数组操作中使用，界面上的“记录编号”是 id 字段。
 */
int record_find_by_id(const CatchRecord records[], int count, int id)
{
    if (!records || count < 0)
        return -1;
    for (int i = 0; i < count; i++)
    {
        if (records[i].id == id)
            return i;
    }
    return -1;
}

/*
 * 追加一条新记录。
 *
 * 编号分配规则：扫描现有记录找出最大编号 max_id，新编号为 max_id + 1；
 * 空数组得到编号 1。先检查容量并校验记录，再写入数组，所以失败不会
 * 改变原数组、计数或输出参数。新记录中的原 id 值无关紧要，会被覆盖。
 */
ResultCode record_add(CatchRecord records[], int *count, CatchRecord new_rec,
                      int *out_new_id)
{
    if (!records || !count || !out_new_id)
        return RESULT_ERR_ARG;
    if (*count >= MAX_RECORD)
        return RESULT_ERR_FULL;

    /* 先校验，失败时完全不改动数组。 */
    ResultCode rc = record_validate(&new_rec);
    if (rc != RESULT_OK)
        return rc;

    /* 取当前最大编号加一，删除中间记录后仍能保留编号的可用性。 */
    int max_id = 0;
    for (int i = 0; i < *count; i++)
    {
        if (records[i].id > max_id)
            max_id = records[i].id;
    }
    new_rec.id = max_id + 1;
    records[*count] = new_rec;
    (*count)++;
    *out_new_id = new_rec.id;
    return RESULT_OK;
}

/*
 * 删除指定编号的记录。
 * 查找到下标后，把后面的元素逐个前移，保持有效记录连续；随后递减
 * 计数并用全零结构清空旧末尾槽位。参数 count 必须指向合法的当前条数。
 */
ResultCode record_delete(CatchRecord records[], int *count, int id)
{
    if (!records || !count || *count < 0 || *count > MAX_RECORD)
        return RESULT_ERR_ARG;

    int idx = record_find_by_id(records, *count, id);
    if (idx == -1)
        return RESULT_ERR_NOT_FOUND;

    /* 将删除位置之后的记录整体左移一个位置。 */
    for (int i = idx; i < *count - 1; i++)
        records[i] = records[i + 1];
    (*count)--;

    /* 清空已经不属于有效范围的旧槽位，避免残留已删除的数据。 */
    records[*count] = (CatchRecord){0};
    return RESULT_OK;
}

/*
 * 修改一条记录。
 * 先按 id 定位旧记录，再把新内容的 id 强制设为原编号并做统一校验。
 * 只有校验通过才覆盖，因此失败时旧记录保持原样。记录在数组中的位置
 * 不因修改而变化，排序顺序也不会被本函数重排。
 */
ResultCode record_modify(CatchRecord records[], int count, int id,
                         CatchRecord modified_rec)
{
    if (!records || count < 0 || count > MAX_RECORD)
        return RESULT_ERR_ARG;

    int idx = record_find_by_id(records, count, id);
    if (idx == -1)
        return RESULT_ERR_NOT_FOUND;

    modified_rec.id = id;
    ResultCode rc = record_validate(&modified_rec);
    if (rc != RESULT_OK)
        return rc;
    records[idx] = modified_rec;
    return RESULT_OK;
}
