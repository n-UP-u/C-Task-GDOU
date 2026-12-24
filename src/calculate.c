/*
 * calculate.c - P6：单条货值与单船渔获总价值统计。
 */
#include "calculate.h"

#include <ctype.h>
#include <string.h>

CalcResult calculate_value(const CatchRecord *record, double *out_value)
{
    if (record == NULL || out_value == NULL) {
        return CALC_ERR_ARGUMENT;
    }
    *out_value = record->weight_kg * record->unit_price;
    return CALC_OK;
}

/* 关键字为空或只含空白时返回 1，否则返回 0。 */
static int keyword_is_blank(const char *keyword)
{
    while (*keyword != '\0') {
        if (isspace((unsigned char)*keyword) == 0) {
            return 0;
        }
        keyword++;
    }
    return 1;
}

/*
 * 判断 stored 与 keyword 各自去掉首尾空白后是否完全相同。
 * 只读两个字符串，不做任何修改。
 */
static int vessel_matches(const char *stored, const char *keyword)
{
    const char *text_begin = stored;
    const char *text_end;
    const char *key_begin = keyword;
    const char *key_end;

    while (*text_begin != '\0' && isspace((unsigned char)*text_begin) != 0) {
        text_begin++;
    }
    text_end = text_begin + strlen(text_begin);
    while (text_end > text_begin && isspace((unsigned char)text_end[-1]) != 0) {
        text_end--;
    }
    while (*key_begin != '\0' && isspace((unsigned char)*key_begin) != 0) {
        key_begin++;
    }
    key_end = key_begin + strlen(key_begin);
    while (key_end > key_begin && isspace((unsigned char)key_end[-1]) != 0) {
        key_end--;
    }
    if (text_end - text_begin != key_end - key_begin) {
        return 0;
    }
    return memcmp(text_begin, key_begin, (size_t)(text_end - text_begin)) == 0;
}

CalcResult calculate_vessel_total(const CatchRecord records[], int count,
                                  const char *vessel_id,
                                  int *out_record_count, double *out_total_value)
{
    int i;
    int matched = 0;
    double total = 0.0;
    double value = 0.0;

    if (out_record_count == NULL || out_total_value == NULL) {
        return CALC_ERR_ARGUMENT;
    }
    *out_record_count = 0;
    *out_total_value = 0.0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0)) {
        return CALC_ERR_ARGUMENT;
    }
    if (vessel_id == NULL || keyword_is_blank(vessel_id) != 0) {
        return CALC_ERR_ARGUMENT;
    }
    for (i = 0; i < count; i++) {
        if (vessel_matches(records[i].vessel_id, vessel_id) == 0) {
            continue;
        }
        if (calculate_value(&records[i], &value) != CALC_OK) {
            return CALC_ERR_ARGUMENT;
        }
        total += value;
        matched++;
    }
    if (matched == 0) {
        return CALC_ERR_NO_RECORD;
    }
    *out_record_count = matched;
    *out_total_value = total;
    return CALC_OK;
}
