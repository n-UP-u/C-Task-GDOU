#ifndef STORAGE_H
#define STORAGE_H

#include "record.h"

#define COL_COUNT 7
#define STORAGE_FILE "catches.csv"
/*
 * CSV 列顺序及中文对应：
 * data_id(数据编号), boat_id(渔船编号), species(品种), sea_area(海域),
 * weight(重量，吨), price(单价，元/吨), date(捕捞日期，YYYY-MM-DD)
 */
#define STORAGE_OK 0
#define ERR_FILE_NOT_EXIST 1
#define ERR_HEADER_MISMATCH 2
#define ERR_COL_COUNT 3
#define ERR_OPEN_SAVE 4
#define ERR_WRITE 5
#define ERR_BAD_ARG 6
#define ERR_TOO_MANY 7
#define ERR_READ 8
int storage_load(const char *path, CatchRecord *records, int *out_cnt, int *err_line);
int storage_save(const char *path, const CatchRecord *records, int cnt);
#endif
