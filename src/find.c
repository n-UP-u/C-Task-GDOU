#include "find.h"
#include "calculate.h"

#include <ctype.h>
#include <string.h>

/* 去掉首尾空白后比较两个字符串；只读，不修改入参。 */
static int text_equals_trimmed(const char *text, const char *keyword)
{
    const char *text_begin = text;
    const char *text_end;
    const char *key_begin = keyword;
    const char *key_end;

    while (*text_begin != '\0' && isspace((unsigned char)*text_begin) != 0)
        text_begin++;
    while (*key_begin != '\0' && isspace((unsigned char)*key_begin) != 0)
        key_begin++;
    text_end = text_begin + strlen(text_begin);
    key_end = key_begin + strlen(key_begin);
    while (text_end > text_begin && isspace((unsigned char)text_end[-1]) != 0)
        text_end--;
    while (key_end > key_begin && isspace((unsigned char)key_end[-1]) != 0)
        key_end--;
    if (text_end - text_begin != key_end - key_begin)
        return 0;
    return memcmp(text_begin, key_begin, (size_t)(text_end - text_begin)) == 0;
}

/* 关键字全为空白时返回 1。 */
static int keyword_is_blank(const char *keyword)
{
    while (*keyword != '\0')
    {
        if (isspace((unsigned char)*keyword) == 0)
            return 0;
        keyword++;
    }
    return 1;
}

FindResult find_by_id(const CatchRecord records[], int count, int id,
                      const CatchRecord **out_record)
{
    if (out_record == NULL)
        return FIND_ERR_INVALID;
    *out_record = NULL;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0))
        return FIND_ERR_INVALID;
    for (int i = 0; i < count; i++)
    {
        if (records[i].id == id)
        {
            *out_record = &records[i];
            return FIND_OK;
        }
    }
    return FIND_ERR_NOT_FOUND;
}

FindResult find_filter(const CatchRecord records[], int count, FindField field,
                       const char *keyword, const CatchRecord *matches[],
                       int capacity, int *out_match_count)
{
    int found = 0;

    if (out_match_count == NULL)
        return FIND_ERR_INVALID;
    *out_match_count = 0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0))
        return FIND_ERR_INVALID;
    if (field != FIND_FIELD_SPECIES && field != FIND_FIELD_SEA_AREA)
        return FIND_ERR_INVALID;
    if (keyword == NULL || keyword_is_blank(keyword) != 0)
        return FIND_ERR_INVALID;
    if (capacity < 0 || (matches == NULL && capacity > 0))
        return FIND_ERR_INVALID;
    for (int i = 0; i < count; i++)
    {
        const char *text = field == FIND_FIELD_SPECIES
                               ? records[i].species
                               : records[i].sea_area;
        if (text_equals_trimmed(text, keyword) == 0)
            continue;
        if (found >= capacity)
        {
            *out_match_count = 0;
            return FIND_ERR_NO_CAPACITY;
        }
        matches[found++] = &records[i];
    }
    *out_match_count = found;
    return found == 0 ? FIND_ERR_NO_MATCH : FIND_OK;
}

/* left 应排在 right 前面：货值大者在前，相同按 id 小者在前。 */
static int comes_before(const CatchRecord *left, const CatchRecord *right)
{
    double left_value = 0.0;
    double right_value = 0.0;

    if (calculate_value(left, &left_value) != CALC_OK ||
        calculate_value(right, &right_value) != CALC_OK)
        return 0;
    if (left_value != right_value)
        return left_value > right_value;
    return left->id < right->id;
}

FindResult find_sort_by_value(const CatchRecord records[], int count,
                              const CatchRecord *sorted[],
                              int capacity, int *out_sorted_count)
{
    if (out_sorted_count == NULL)
        return FIND_ERR_INVALID;
    *out_sorted_count = 0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0))
        return FIND_ERR_INVALID;
    if (capacity < 0 || (sorted == NULL && count > 0))
        return FIND_ERR_INVALID;
    if (capacity < count)
        return FIND_ERR_NO_CAPACITY;
    for (int i = 0; i < count; i++)
        sorted[i] = &records[i];
    for (int i = 0; i < count - 1; i++)
    {
        int best = i;
        for (int j = i + 1; j < count; j++)
            if (comes_before(sorted[j], sorted[best]) != 0)
                best = j;
        if (best != i)
        {
            const CatchRecord *temp = sorted[i];
            sorted[i] = sorted[best];
            sorted[best] = temp;
        }
    }
    *out_sorted_count = count;
    return FIND_OK;
}
