/*
 * calculate.h - P6 单条货值与单船渔获总价值接口。
 */
#ifndef CALCULATE_H
#define CALCULATE_H

#include "record.h"

/* 模块对外返回码，0 表示成功。 */
typedef enum {
    CALC_OK = 0,              /* 计算成功 */
    CALC_ERR_ARGUMENT = 1,    /* 空指针、非法数量或空渔船编号 */
    CALC_ERR_NO_RECORD = 2    /* 没有该渔船的记录 */
} CalcResult;

/*
 * 计算一条记录的货值：weight_kg * unit_price，不提前四舍五入。
 * 成功时 *out_value 为货值并返回 CALC_OK。
 * 不修改 record，不写文件。
 */
CalcResult calculate_value(const CatchRecord *record, double *out_value);

/*
 * 按渔船编号汇总：vessel_id 去掉首尾空白后与记录精确匹配，区分大小写，
 * 不支持通配符。成功时 *out_record_count 为匹配条数，*out_total_value
 * 为所有匹配记录原始货值之和（不提前四舍五入）。
 * 没有该渔船记录时返回 CALC_ERR_NO_RECORD，同时两个输出都置 0，
 * 调用方应显示“无该渔船记录”而不是 0 元。
 * 不修改 records，不写文件。
 */
CalcResult calculate_vessel_total(const CatchRecord records[], int count,
                                  const char *vessel_id,
                                  int *out_record_count, double *out_total_value);

#endif
