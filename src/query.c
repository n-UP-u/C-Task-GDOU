#include "query.h"

#include <ctype.h>
#include <string.h>

/* 去掉首尾空白后比较两个字符串，不修改入参。 */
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

    return text_end - text_begin == key_end - key_begin &&
           memcmp(text_begin, key_begin, (size_t)(text_end - text_begin)) == 0;
}

/* 关键字为空或只含空白时返回 1，否则返回 0。 */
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

CalcResult calculate_value(const CatchRecord *record, double *out_value)
{
    if (record == NULL || out_value == NULL)
        return CALC_ERR_ARGUMENT;

    *out_value = record->weight_kg * record->unit_price;
    return CALC_OK;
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
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0) ||
        (field != FIND_FIELD_SPECIES && field != FIND_FIELD_SEA_AREA) ||
        keyword == NULL || keyword_is_blank(keyword) != 0 ||
        capacity < 0 || (matches == NULL && capacity > 0))
    {
        return FIND_ERR_INVALID;
    }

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

static int compare_field(const CatchRecord *left, const CatchRecord *right,
                         SortField field)
{
    switch (field)
    {
    case SORT_FIELD_ID:
        return (left->id > right->id) - (left->id < right->id);
    case SORT_FIELD_VESSEL:
        return strcmp(left->vessel_id, right->vessel_id);
    case SORT_FIELD_SPECIES:
        return strcmp(left->species, right->species);
    case SORT_FIELD_AREA:
        return strcmp(left->sea_area, right->sea_area);
    case SORT_FIELD_WEIGHT:
        return (left->weight_kg > right->weight_kg) -
               (left->weight_kg < right->weight_kg);
    case SORT_FIELD_PRICE:
        return (left->unit_price > right->unit_price) -
               (left->unit_price < right->unit_price);
    case SORT_FIELD_DATE:
        return strcmp(left->catch_date, right->catch_date);
    case SORT_FIELD_VALUE:
    {
        double left_value = left->weight_kg * left->unit_price;
        double right_value = right->weight_kg * right->unit_price;
        return (left_value > right_value) - (left_value < right_value);
    }
    }
    return 0;
}

/* left 是否应排在 right 前面；主字段相同则按编号升序。 */
static int comes_before(const CatchRecord *left, const CatchRecord *right,
                        SortField field, SortOrder order)
{
    int cmp = compare_field(left, right, field);

    if (cmp == 0)
        return left->id < right->id;
    return order == SORT_ASCENDING ? cmp < 0 : cmp > 0;
}

FindResult find_sort(const CatchRecord records[], int count,
                     SortField field, SortOrder order,
                     const CatchRecord *sorted[],
                     int capacity, int *out_sorted_count)
{
    if (out_sorted_count == NULL)
        return FIND_ERR_INVALID;
    *out_sorted_count = 0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0) ||
        capacity < 0 || (sorted == NULL && count > 0) ||
        field < SORT_FIELD_ID || field > SORT_FIELD_VALUE ||
        (order != SORT_ASCENDING && order != SORT_DESCENDING))
    {
        return FIND_ERR_INVALID;
    }
    if (capacity < count)
        return FIND_ERR_NO_CAPACITY;

    for (int i = 0; i < count; i++)
        sorted[i] = &records[i];
    for (int i = 0; i < count - 1; i++)
    {
        int best = i;
        for (int j = i + 1; j < count; j++)
        {
            if (comes_before(sorted[j], sorted[best], field, order) != 0)
                best = j;
        }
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

FindResult find_sort_by_value(const CatchRecord records[], int count,
                              const CatchRecord *sorted[],
                              int capacity, int *out_sorted_count)
{
    return find_sort(records, count, SORT_FIELD_VALUE, SORT_DESCENDING,
                     sorted, capacity, out_sorted_count);
}

CalcResult calculate_vessel_total(const CatchRecord records[], int count,
                                  const char *vessel_id,
                                  int *out_record_count, double *out_total_value)
{
    int matched = 0;
    double total = 0.0;

    if (out_record_count == NULL || out_total_value == NULL)
        return CALC_ERR_ARGUMENT;
    *out_record_count = 0;
    *out_total_value = 0.0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0) ||
        vessel_id == NULL || keyword_is_blank(vessel_id) != 0)
    {
        return CALC_ERR_ARGUMENT;
    }

    for (int i = 0; i < count; i++)
    {
        if (text_equals_trimmed(records[i].vessel_id, vessel_id) == 0)
            continue;
        total += records[i].weight_kg * records[i].unit_price;
        matched++;
    }
    if (matched == 0)
        return CALC_ERR_NO_RECORD;

    *out_record_count = matched;
    *out_total_value = total;
    return CALC_OK;
}
