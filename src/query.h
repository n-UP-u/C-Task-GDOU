#ifndef QUERY_H
#define QUERY_H

#include "record.h"

/*
 * query.h — 查询、筛选、排序和货值统计接口
 *
 * 这些函数只读取原记录数组，查询与排序结果通过“指向原记录的指针”
 * 返回，不复制、不重排原数组。这样界面层可以展示任意视图，而磁盘
 * 保存的数据顺序保持不变。
 */

/* 查询/筛选/排序操作的统一结果码。 */
typedef enum {
    FIND_OK = 0,              /* 找到结果并成功写入输出参数 */
    FIND_ERR_INVALID = 1,     /* 参数、字段、关键字或容量设置非法 */
    FIND_ERR_NOT_FOUND = 2,   /* 按编号查找时未找到 */
    FIND_ERR_NO_MATCH = 3,    /* 筛选或统计时没有任何匹配项 */
    FIND_ERR_NO_CAPACITY = 4  /* 输出数组容量不足以容纳全部结果 */
} FindResult;

/* 可用于筛选的文本字段。 */
typedef enum {
    FIND_FIELD_SPECIES = 1,  /* 按品种 */
    FIND_FIELD_SEA_AREA = 2  /* 按海域 */
} FindField;

/* 统计类函数的结果码。 */
typedef enum {
    CALC_OK = 0,              /* 计算成功 */
    CALC_ERR_ARGUMENT = 1,    /* 参数无效或数组内容越界 */
    CALC_ERR_NO_RECORD = 2    /* 没有匹配的渔船记录 */
} CalcResult;

/* 排序主字段，编号与表格列的选择顺序保持一致。 */
typedef enum {
    SORT_FIELD_ID = 1,
    SORT_FIELD_VESSEL = 2,
    SORT_FIELD_SPECIES = 3,
    SORT_FIELD_AREA = 4,
    SORT_FIELD_WEIGHT = 5,
    SORT_FIELD_PRICE = 6,
    SORT_FIELD_DATE = 7,
    SORT_FIELD_VALUE = 8
} SortField;

/* 排序方向，数值与菜单中的 1/2 选项一致。 */
typedef enum {
    SORT_ASCENDING = 1,  /* 主字段升序 */
    SORT_DESCENDING = 2  /* 主字段降序 */
} SortOrder;

/*
 * 按记录编号顺序查找，不修改 records。
 * 参数 out_record：成功时写入指向原数组元素的指针；失败时先置为 NULL。
 * 返回：找到为 FIND_OK；未找到为 FIND_ERR_NOT_FOUND；参数非法为
 *       FIND_ERR_INVALID。
 */
FindResult find_by_id(const CatchRecord records[], int count, int id,
                      const CatchRecord **out_record);

/*
 * 按品种或海域精确筛选（比较前去掉字符串首尾空白）。
 * 参数 keyword：非空关键字；matches：接收匹配项指针的数组；
 *      capacity：matches 可容纳的指针数量；out_match_count：匹配条数。
 * 返回：成功为 FIND_OK；无匹配为 FIND_ERR_NO_MATCH；容量不足为
 *       FIND_ERR_NO_CAPACITY；空关键字、非法字段等为 FIND_ERR_INVALID。
 * 匹配项保持原数组中的相对顺序；任何失败都不会留下半成品结果。
 */
FindResult find_filter(const CatchRecord records[], int count, FindField field,
                       const char *keyword, const CatchRecord *matches[],
                       int capacity, int *out_match_count);

/*
 * 按指定字段和方向排序，主字段相同时按记录编号升序。
 * 参数 sorted：接收排序后指针的数组，其容量由 capacity 指定；
 *      out_sorted_count：接收结果条数。
 * 返回：成功为 FIND_OK；容量不足为 FIND_ERR_NO_CAPACITY；参数越界或
 *       枚举值非法为 FIND_ERR_INVALID。使用选择排序，O(n²) 时间、O(1)
 *       额外空间，只交换指针，不修改原记录，也不依赖 qsort 全局状态。
 *       数值字段按 double 比较，文本字段按 strcmp 的字节序比较。
 */
FindResult find_sort(const CatchRecord records[], int count,
                     SortField field, SortOrder order,
                     const CatchRecord *sorted[],
                     int capacity, int *out_sorted_count);

/*
 * 保留的便捷接口：按单条货值降序排序，货值相同时按编号升序。
 * 等价于 find_sort(..., SORT_FIELD_VALUE, SORT_DESCENDING, ...)。
 */
FindResult find_sort_by_value(const CatchRecord records[], int count,
                              const CatchRecord *sorted[],
                              int capacity, int *out_sorted_count);

/*
 * 计算一条记录的货值：重量 × 单价。
 * 参数 out_value：接收计算结果；参数为空返回 CALC_ERR_ARGUMENT。
 * 返回：成功为 CALC_OK。
 */
CalcResult calculate_value(const CatchRecord *record, double *out_value);

/*
 * 按渔船编号统计记录条数和总价值。
 * 参数 vessel_id：待统计的渔船编号，去除首尾空白后精确匹配；
 *      out_record_count、out_total_value：输出条数与货值总和。
 * 返回：成功为 CALC_OK；无匹配为 CALC_ERR_NO_RECORD；参数非法为
 *       CALC_ERR_ARGUMENT。失败时两个输出参数均保持为 0。
 */
CalcResult calculate_vessel_total(const CatchRecord records[], int count,
                                  const char *vessel_id,
                                  int *out_record_count, double *out_total_value);

#endif
