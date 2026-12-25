#ifndef STORAGE_H
#define STORAGE_H

#include "record.h"

/*
 * storage.h — 渔获数据的 CSV 持久化接口
 *
 * 磁盘文件只保存 7 个字段；货值可以由重量和单价重新计算，因此不写入
 * 文件。这个模块负责格式检查和逐行校验，保证读入内存的记录已经通过
 * 与手工录入相同的 record_validate() 校验。
 */

#define COL_COUNT 7              /* 每行 CSV 数据的列数 */
#define STORAGE_FILE "catches.csv" /* 默认数据文件名，位于 data/ 目录下 */

/*
 * CSV 列顺序及中文对应：
 * data_id(数据编号), boat_id(渔船编号), species(品种), sea_area(海域),
 * weight(重量), price(单价), date(捕捞日期，YYYY-MM-DD)
 * 表头固定为英文字段名，便于跨平台用文本编辑器或其他程序处理。
 */

#define STORAGE_OK 0             /* 读取或保存成功 */
#define ERR_FILE_NOT_EXIST 1     /* 文件不存在（保留的错误码） */
#define ERR_HEADER_MISMATCH 2    /* 表头不是约定格式 */
#define ERR_COL_COUNT 3          /* 列数、字段格式或字段校验失败 */
#define ERR_OPEN_SAVE 4          /* 无法创建保存所需的文件 */
#define ERR_WRITE 5              /* 写入、刷新、关闭或替换文件失败 */
#define ERR_BAD_ARG 6            /* 传入的指针或计数参数非法 */
#define ERR_TOO_MANY 7           /* 数据行超过 MAX_RECORDS */
#define ERR_READ 8               /* 读取文件时发生 I/O 错误 */

/*
 * 从 CSV 文件读取全部记录。
 * 参数 path：文件路径；传入 NULL 时使用可执行文件旁 data/catches.csv。
 *      records：接收记录的数组，必须至少有 MAX_RECORDS 个元素；
 *      out_cnt：接收成功读取的条数；err_line：出错时接收行号（表头为第 1 行）。
 * 返回：成功返回 STORAGE_OK；文件不存在也按“空库”返回成功并把条数置 0；
 *       其余错误返回相应 ERR_*。中途失败时，前序已解析的记录和 *out_cnt
 *       可能已写入，调用方必须整体丢弃本次结果，不能继续使用这些部分数据。
 * 注意：此函数不检查记录编号是否重复，调用方依赖文件内容合法且唯一。
 */
int storage_load(const char *path, CatchRecord *records, int *out_cnt, int *err_line);

/*
 * 把全部记录保存为 CSV。
 * 参数 path：目标路径；传入 NULL 时使用默认数据文件；
 *      records：待保存数组；cnt：条数。
 * 返回：成功返回 STORAGE_OK；参数非法、数据过多或 I/O 失败返回相应 ERR_*。
 * 写入先落到同目录的 .tmp 临时文件，全部成功后再替换目标文件；写入
 * 步骤失败会删除临时文件，不会把半写入内容当成正式数据。替换阶段先
 * remove 旧文件再 rename，rename 失败时旧文件已被删除，调用方应提示重试。
 * 浮点数以 %.2f 写出，重新读取时会按两位小数保存。
 */
int storage_save(const char *path, const CatchRecord *records, int cnt);

#endif
