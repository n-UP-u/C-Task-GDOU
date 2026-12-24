#ifndef FIND_H
#define FIND_H

#include "record.h"
//模块对外返回
typedef enum{
    FIND_OK=0,       //成功
    FIND_ERR_INVALID=1,//空指针
    FIND_ERR_NOT_FOUND=2,//编号无匹配
    FIND_ERR_NO_MATCH=3,//筛选无匹配
    FIND_ERR_NO_CAPACITY=4//数组容量不足
}FindResult;

//筛选字段
typedef enum{
    FIND_FIELD_SPECIES=1,//品种
    FIND_FIELD_SEA_AREA=2,//海域
}FindField;

//按编号顺序查找，不改records、文件
FindResult find_by_id(const CatchRecord records[],int count,int id,
                      const CatchRecord **out_record);

//按field筛选:
//只读指针按原顺序写入 matches[0..*out_match_count-1]
//不改文件
FindResult find_filter(const CatchRecord records[],int count,FindField field,
                       const char *keyword,const CatchRecord *matches[],
                       int capacity,int *out_match_count);

//按照单条价值，高到低，相同时id小到大
//*out_sorted_count 返回条数
FindResult find_sort_by_value(const CatchRecord records[],int count,
                              const CatchRecord *sorted[],
                              int capacity,int *out_sorted_count);
#endif
