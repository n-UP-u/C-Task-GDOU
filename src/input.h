#ifndef INPUT_H
#define INPUT_H

#include<stddef.h>
#include "record.h"

/*使用enum枚举，给0，1，2取三个名字*/
typedef enum{
    INPUT_OK = 0,
    INPUT_EOF = 1,
    INPUT_ERROR = 2
}INPUTSTATUS;

/* 菜单选项或整数范围 */
INPUTSTATUS input_read_menu(const char *prompt, int min_val, int max_val, int *out);

/* 记录编号（>=1） */
INPUTSTATUS input_read_record_id(const char *prompt, int *out);

/* 浮点数范围（重量/单价用） */
INPUTSTATUS input_read_double(const char *prompt, double min_val, double max_val, double *out);

/* 正浮点数：>0 且有限，专门给 weight / price 用 */
INPUTSTATUS input_read_positive_double(const char *prompt, double *out);

/* 非空文本，去首尾空白，拒绝超长 */
INPUTSTATUS input_read_text(const char *prompt, char *buf, size_t buf_size);

/* 日期 YYYY-MM-DD */
INPUTSTATUS input_read_date(const char *prompt, char *buf, size_t buf_size);

/* 读取一条完整渔获记录，并调用 B 的 record_validate 统一校验 */
INPUTSTATUS input_read_catch_record(CatchRecord *rec);

/* 把 B 的 ResultCode 转成中文提示（方便 A/D 打印） */
const char *input_result_message(ResultCode rc);

/* 全局神秘数字检测：Windows 下输入 23333333 时运行可执行文件旁的 bat */
void input_handle_secret(const char *line);

#endif      /*防止抄写时编译第二遍，重复编译容易出现错误，endif为保护罩结束标志*/
