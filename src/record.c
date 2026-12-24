#include "record.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
/*检查字符串是否为空*/
static int is_valid_str(const char *s, int max_len)
{
    if (!s || max_len <= 0)
        return 0;
    int len = 0;
    while (len < max_len && s[len])
    {
        if (s[len] == ',' || s[len] == '\n' || s[len] == '\r')
            return 0;
        len++;
    }
    return (len > 0 && len < max_len);
}
/*检查日期，包含闰年判断*/
int record_is_valid_date(const char *date)
{
    if (!date || strlen(date) != 10)
        return 0;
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
    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0))
        days[1] = 29;
    return d <= days[m - 1];
}

/*统一检查*/
ResultCode record_validate(const CatchRecord *rec)
{
    if (!rec)
        return RESULT_ERR_ARG;
    if (!isfinite(rec->weight_kg) || rec->weight_kg <= 0 ||
        rec->weight_kg > 1000000.0)
        return RESULT_ERR_INVALID; // 重量大于0
    if (!isfinite(rec->unit_price) || rec->unit_price <= 0 ||
        rec->unit_price > 1000000.0)
        return RESULT_ERR_INVALID; // 单价合法（一般>0）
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
/*查*/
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
/*增*/
ResultCode record_add(CatchRecord records[], int *count, CatchRecord new_rec, int *out_new_id)
{
    if (!records || !count || !out_new_id)
        return RESULT_ERR_ARG;
    if (*count >= MAX_RECORD)
        return RESULT_ERR_FULL;
    // 先校验，失败不改数组
    ResultCode rc = record_validate(&new_rec);
    if (rc != RESULT_OK)
        return rc;
    // 自动分配编号：比如找当前最大ID+1，或者用 count+1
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
/*删*/
ResultCode record_delete(CatchRecord records[], int *count, int id)
{
    if (!records || !count || *count < 0 || *count > MAX_RECORD)
        return RESULT_ERR_ARG;
    int idx = record_find_by_id(records, *count, id);
    if (idx == -1)
        return RESULT_ERR_NOT_FOUND;
    for (int i = idx; i < *count - 1; i++)
        records[i] = records[i + 1];
    (*count)--;
    records[*count] = (CatchRecord){0};
    return RESULT_OK;
}
/*改*/
ResultCode record_modify(CatchRecord records[], int count, int id, CatchRecord modified_rec)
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
