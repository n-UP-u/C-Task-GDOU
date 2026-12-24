#ifndef QUERY_H
#define QUERY_H

#include "record.h"

typedef enum {
    FIND_OK = 0,
    FIND_ERR_INVALID = 1,
    FIND_ERR_NOT_FOUND = 2,
    FIND_ERR_NO_MATCH = 3,
    FIND_ERR_NO_CAPACITY = 4
} FindResult;

typedef enum {
    FIND_FIELD_SPECIES = 1,  /* 品种 */
    FIND_FIELD_SEA_AREA = 2  /* 海域 */
} FindField;

typedef enum {
    CALC_OK = 0,
    CALC_ERR_ARGUMENT = 1,
    CALC_ERR_NO_RECORD = 2
} CalcResult;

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

typedef enum {
    SORT_ASCENDING = 1,
    SORT_DESCENDING = 2
} SortOrder;

/* 按记录编号顺序查找，不修改 records。 */
FindResult find_by_id(const CatchRecord records[], int count, int id,
                      const CatchRecord **out_record);

/* 按品种或海域筛选，匹配项按原顺序返回。 */
FindResult find_filter(const CatchRecord records[], int count, FindField field,
                       const char *keyword, const CatchRecord *matches[],
                       int capacity, int *out_match_count);

/* 按指定字段和方向排序，主字段相同时按记录编号升序。 */
FindResult find_sort(const CatchRecord records[], int count,
                     SortField field, SortOrder order,
                     const CatchRecord *sorted[],
                     int capacity, int *out_sorted_count);

/* 保留原接口：按单条货值降序排序，货值相同时按记录编号升序。 */
FindResult find_sort_by_value(const CatchRecord records[], int count,
                              const CatchRecord *sorted[],
                              int capacity, int *out_sorted_count);

/* 计算一条记录的货值：重量 × 单价。 */
CalcResult calculate_value(const CatchRecord *record, double *out_value);

/* 按渔船编号统计记录条数和总价值。 */
CalcResult calculate_vessel_total(const CatchRecord records[], int count,
                                  const char *vessel_id,
                                  int *out_record_count, double *out_total_value);

#endif
