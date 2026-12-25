/*
 * query.c — 查询、筛选、排序和统计功能的实现
 *
 * 所有结果都以指向原记录数组元素的指针返回。调用方只负责展示这些
 * 指针，不应通过它们修改记录；原数组的元素顺序也不会在此改变。
 */

#include "query.h"

#include <ctype.h>
#include <string.h>

/*
 * 去掉 text 和 keyword 各自的首尾 ASCII 空白后，判断二者是否完全相同。
 * 不修改入参，区分大小写，也不压缩中间空白。返回 1 表示相等，0 表示不等。
 * 空字符串之间视为相等（“关键字是否为空”由调用方另行检查）。
 */
static int text_equals_trimmed(const char *text, const char *keyword)
{
    const char *text_begin = text;
    const char *text_end;
    const char *key_begin = keyword;
    const char *key_end;

    /* 找到两个字符串第一个非空白字符的位置。 */
    while (*text_begin != '\0' && isspace((unsigned char)*text_begin) != 0)
        text_begin++;
    while (*key_begin != '\0' && isspace((unsigned char)*key_begin) != 0)
        key_begin++;

    /* 从字符串末尾向前收缩，跳过尾部空白。 */
    text_end = text_begin + strlen(text_begin);
    key_end = key_begin + strlen(key_begin);
    while (text_end > text_begin && isspace((unsigned char)text_end[-1]) != 0)
        text_end--;
    while (key_end > key_begin && isspace((unsigned char)key_end[-1]) != 0)
        key_end--;

    /* 长度不同直接判不等；长度相同再比较中间的实际内容。 */
    return text_end - text_begin == key_end - key_begin &&
           memcmp(text_begin, key_begin, (size_t)(text_end - text_begin)) == 0;
}

/*
 * 判断 keyword 是否为空或仅由 ASCII 空白字符组成。
 * 返回 1 表示为空，0 表示至少包含一个非空白字符。调用方负责保证指针非空。
 */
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

/*
 * 计算单条货值 = 重量 × 单价。
 * 不修改 record，结果通过 out_value 返回。空指针属于参数错误。
 */
CalcResult calculate_value(const CatchRecord *record, double *out_value)
{
    if (record == NULL || out_value == NULL)
        return CALC_ERR_ARGUMENT;

    *out_value = record->weight_kg * record->unit_price;
    return CALC_OK;
}

/*
 * 按记录编号顺序查找。
 * 先把输出指针置空，保证失败时调用方不会拿到旧地址；再检查数组和
 * 计数是否在合法范围。找到后返回指向原数组元素的只读指针。
 */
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

/*
 * 按品种或海域精确筛选。
 *
 * 逐条读取指定字段，与去首尾空白后的 keyword 比较；匹配项的指针按
 * 原顺序写入 matches。found 始终对应当前已写入的项数，若中途发现
 * 容量不足，会清零输出计数并返回 FIND_ERR_NO_CAPACITY，不报告半套结果。
 */
FindResult find_filter(const CatchRecord records[], int count, FindField field,
                       const char *keyword, const CatchRecord *matches[],
                       int capacity, int *out_match_count)
{
    int found = 0;

    if (out_match_count == NULL)
        return FIND_ERR_INVALID;
    *out_match_count = 0;

    /* 统一检查数组、枚举、关键字与输出容量，避免越界访问。 */
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0) ||
        (field != FIND_FIELD_SPECIES && field != FIND_FIELD_SEA_AREA) ||
        keyword == NULL || keyword_is_blank(keyword) != 0 ||
        capacity < 0 || (matches == NULL && capacity > 0))
    {
        return FIND_ERR_INVALID;
    }

    for (int i = 0; i < count; i++)
    {
        /* 根据筛选字段选择品种或海域，二者都是字符串。 */
        const char *text = field == FIND_FIELD_SPECIES
                               ? records[i].species
                               : records[i].sea_area;
        if (text_equals_trimmed(text, keyword) == 0)
            continue;

        /* 在写入指针之前检查容量，匹配数不足时返回明确错误。 */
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

/*
 * 比较两条记录在指定排序字段上的大小。
 * 返回负数表示 left 小于 right，0 表示相等，正数表示大于。
 * 字符串使用 strcmp（字节序），数值使用显式大小比较；显式比较可避免
 * 直接相减导致的整数溢出，也适用于 double。
 */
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
        /* 日期已统一为 YYYY-MM-DD，字典序等同于时间先后。 */
        return strcmp(left->catch_date, right->catch_date);
    case SORT_FIELD_VALUE:
    {
        /* 货值不在记录中存储，比较时由两个字段即时计算。 */
        double left_value = left->weight_kg * left->unit_price;
        double right_value = right->weight_kg * right->unit_price;
        return (left_value > right_value) - (left_value < right_value);
    }
    }
    return 0;
}

/*
 * 判断 left 是否应排在 right 前面。
 * 主字段不相等时由 order 决定升序或降序；主字段相等时无论升序还是
 * 降序，都按编号升序排列。这样排序规则唯一，不会出现等值项顺序不定。
 */
static int comes_before(const CatchRecord *left, const CatchRecord *right,
                        SortField field, SortOrder order)
{
    int cmp = compare_field(left, right, field);

    if (cmp == 0)
        return left->id < right->id;
    return order == SORT_ASCENDING ? cmp < 0 : cmp > 0;
}

/*
 * 按指定字段和方向排序，返回指向原记录的指针视图。
 *
 * 实现：先把每个元素的地址放入 sorted，然后做选择排序。每轮从未排
 * 部分选出应排在最前面的元素并与当前位置交换。主字段相同时由编号
 * 给出先后，正常数据中编号唯一，所以顺序确定；若外部文件存在重复编号，
 * 两者完全等价，选择排序不保证它们的相对次序。时间是 O(n²)，不需要
 * 额外动态内存。
 * 入口会检查所有参数，capacity 至少为 count；失败时不留下部分结果。
 */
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

    /* 初始化指针数组；之后只移动指针，不复制或移动原记录。 */
    for (int i = 0; i < count; i++)
        sorted[i] = &records[i];

    /* 选择排序：第 i 轮在 [i, count) 中选出应放在 i 位置的最小项。 */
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

/*
 * 旧接口适配：按单条货值降序显示，复用统一的 find_sort 实现。
 * 相同货值仍按编号升序，这是 comes_before() 的统一约定。
 */
FindResult find_sort_by_value(const CatchRecord records[], int count,
                              const CatchRecord *sorted[],
                              int capacity, int *out_sorted_count)
{
    return find_sort(records, count, SORT_FIELD_VALUE, SORT_DESCENDING,
                     sorted, capacity, out_sorted_count);
}

/*
 * 按渔船编号统计记录条数和总货值。
 * 先校验参数并清零输出，随后遍历全部记录，只累加编号（去首尾空白后）
 * 精确匹配的项。vessel_id 为空白字符串也算参数错误。无匹配返回
 * CALC_ERR_NO_RECORD，此时输出仍为 0；有匹配则写入累计值并返回成功。
 */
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
