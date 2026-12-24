#ifndef RECORD_H
#define RECORD_H
#define MAX_RECORDS 10000  // 最大记录数
#define MAX_RECORD MAX_RECORDS /* 兼容旧接口 */
#define MAX_ID_LEN 20	   // 渔船编号最大长度
#define MAX_SPECIES_LEN 20 // 品种最大长度
#define MAX_AREA_LEN 50	   // 海域最大长度
#define MAX_DATE_LEN 11	   // 日期长度"YYYY-MM-DD"
/*渔获结构体*/
typedef struct
{
	int id;
	char vessel_id[MAX_ID_LEN];
	char species[MAX_SPECIES_LEN];
	char sea_area[MAX_AREA_LEN];
	double weight_kg;
	double unit_price;
	char catch_date[MAX_DATE_LEN];
} CatchRecord;
/*定义统一的结果码（输出要求：成功或失败的结果码）*/
typedef enum
{
	RESULT_OK = 0,
	RESULT_ERR_FULL,	  // 数组满了
	RESULT_ERR_NOT_FOUND, // 找不到编号
	RESULT_ERR_INVALID,	  // 校验不通过
	RESULT_ERR_ARG		  // 参数错误(如空指针)
} ResultCode;
/*2. 合法性校验函数声明*/
ResultCode record_validate(const CatchRecord *rec);
/* 校验日期是否为合法的 YYYY-MM-DD。 */
int record_is_valid_date(const char *date);
/*3. 增删改查函数声明*/
ResultCode record_add(CatchRecord records[], int *count, CatchRecord new_rec, int *out_new_id);
ResultCode record_delete(CatchRecord records[], int *count, int id);
ResultCode record_modify(CatchRecord records[], int count, int id, CatchRecord modified_rec);
int record_find_by_id(const CatchRecord records[], int count, int id);
#endif
