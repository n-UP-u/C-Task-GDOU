#ifndef RECORD_H
#define RECORD_H

/*
 * record.h — 渔获记录的数据模型、结果码与记录级操作接口
 *
 * 本模块只关心“一条记录是否合法”以及“记录数组本身如何增删改查”，
 * 不负责控制台输入输出和 CSV 文件格式。界面层与存储层共用这里的
 * CatchRecord 和 record_validate()，从而保证各入口采用同一套校验规则。
 */

#define MAX_RECORDS 10000       /* 内存中允许保存的最大记录条数 */
#define MAX_RECORD MAX_RECORDS  /* 兼容旧接口的别名 */
#define MAX_ID_LEN 20           /* 渔船编号缓冲区大小：最多 19 字节 + '\0' */
#define MAX_SPECIES_LEN 20      /* 品种名称缓冲区大小：最多 19 字节 + '\0' */
#define MAX_AREA_LEN 50         /* 海域名称缓冲区大小：最多 49 字节 + '\0' */
#define MAX_DATE_LEN 11         /* "YYYY-MM-DD" 共 10 个字符，另留结束符 */

/*
 * 一条渔获记录。
 *
 * id 由程序维护，不要求用户输入；其余字段在写入前都必须通过
 * record_validate()。重量和单价保存为 double，货值不单独存储，
 * 而是每次按“重量 × 单价”计算，避免冗余字段与原始数据不一致。
 */
typedef struct
{
    int id;                         /* 记录编号，从 1 开始递增 */
    char vessel_id[MAX_ID_LEN];     /* 渔船编号，例如 B01 */
    char species[MAX_SPECIES_LEN];  /* 渔获品种，例如 带鱼 */
    char sea_area[MAX_AREA_LEN];    /* 捕捞海域，例如 东海 */
    double weight_kg;               /* 重量，必须为大于 0 的有限数 */
    double unit_price;              /* 单价，必须为大于 0 的有限数 */
    char catch_date[MAX_DATE_LEN];  /* 捕捞日期，格式为 YYYY-MM-DD */
} CatchRecord;

/*
 * 记录级操作的统一结果码。
 * 约定：RESULT_OK 为 0，其余值为不同的失败原因，调用方可直接判断。
 */
typedef enum
{
    RESULT_OK = 0,          /* 操作成功 */
    RESULT_ERR_FULL,        /* 记录数组已达到 MAX_RECORDS 上限 */
    RESULT_ERR_NOT_FOUND,   /* 在数组中找不到指定编号 */
    RESULT_ERR_INVALID,     /* 字段不满足业务校验规则 */
    RESULT_ERR_ARG         /* 调用参数无效，例如传入空指针 */
} ResultCode;

/*
 * 校验一条记录的内容。
 * 参数 rec：待校验记录；字段长度、数值范围和日期格式都会检查。
 * 返回：RESULT_OK 表示合法；rec 为空返回 RESULT_ERR_ARG；
 *       任一业务字段不合法返回 RESULT_ERR_INVALID。
 * record_id 不参与校验，由增改函数负责维护。
 */
ResultCode record_validate(const CatchRecord *rec);

/*
 * 判断日期是否为合法的 YYYY-MM-DD。
 * 参数 date：以 '\0' 结尾的日期字符串。
 * 返回：合法返回 1，否则返回 0。
 * 检查包含长度、数字、年份范围、月份天数和闰年规则。
 */
int record_is_valid_date(const char *date);

/*
 * 校验并追加一条新记录。
 * 参数 records：记录数组；count：当前条数的地址；
 *      new_rec：待加入记录，其 id 字段会被自动分配的编号覆盖；
 *      out_new_id：用于接收新编号，不能为空。
 * 返回：成功返回 RESULT_OK；数组已满返回 RESULT_ERR_FULL；
 *       校验失败返回 RESULT_ERR_INVALID；必要指针为空返回 RESULT_ERR_ARG。
 * 失败时不会修改数组、条数或 out_new_id。
 */
ResultCode record_add(CatchRecord records[], int *count, CatchRecord new_rec,
                      int *out_new_id);

/*
 * 按编号删除一条记录。
 * 参数 records：记录数组；count：当前条数的地址；id：待删除记录编号。
 * 返回：成功返回 RESULT_OK；找不到返回 RESULT_ERR_NOT_FOUND；参数非法
 *       返回 RESULT_ERR_ARG。成功后数组保持连续，并清空末尾的旧槽位。
 */
ResultCode record_delete(CatchRecord records[], int *count, int id);

/*
 * 用新内容整体替换指定编号的记录，编号保持不变。
 * 参数 records：记录数组；count：当前条数；id：待修改记录编号；
 *      modified_rec：新的字段内容（其中 id 会被 id 参数覆盖）。
 * 返回：成功返回 RESULT_OK；找不到返回 RESULT_ERR_NOT_FOUND；
 *       校验失败返回 RESULT_ERR_INVALID；参数非法返回 RESULT_ERR_ARG。
 * 旧记录先经过校验再覆盖，因此校验失败不会破坏原记录。
 */
ResultCode record_modify(CatchRecord records[], int count, int id,
                         CatchRecord modified_rec);

/*
 * 按记录编号线性查找。
 * 参数 records：记录数组；count：当前条数；id：目标编号。
 * 返回：找到时返回下标（从 0 开始）；参数非法或未找到返回 -1。
 * 下标不是记录编号，调用方不应把两者混用。
 */
int record_find_by_id(const CatchRecord records[], int count, int id);

#endif
