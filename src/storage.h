#ifndef STORAGE_H
#define STORAGE_H

#include "record.h"

#define COL_COUNT 7
#define STORAGE_FILE "data/catches.csv"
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
