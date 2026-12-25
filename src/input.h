#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>
#include "record.h"

/*
 * input.h — 控制台输入、输入校验与中文结果提示接口
 *
 * 输入层统一处理空行、超长行和非法数字，避免把不完整的字符串交给
 * 业务模块。大部分函数在读到文件结束符时返回 INPUT_EOF，调用方应将其
 * 视为“用户输入结束/操作取消”，而不是普通验证错误。
 */

/* 一次输入操作的结果。 */
typedef enum {
    INPUT_OK = 0,     /* 已取得合法输入 */
    INPUT_EOF = 1,    /* 输入流结束，用户没有提供值 */
    INPUT_ERROR = 2   /* 调用参数有误等内部错误 */
} INPUTSTATUS;

/*
 * 读取一个位于 [min_val, max_val] 内的十进制整数。
 * 空串、带多余字符、溢出和越界输入会提示后重新读取；只有 EOF 才中止。
 * 成功时把整数写入 *out 并返回 INPUT_OK。
 */
INPUTSTATUS input_read_menu(const char *prompt, int min_val, int max_val, int *out);

/*
 * 读取记录编号（范围为 1 到 INT_MAX），实现复用 input_read_menu。
 */
INPUTSTATUS input_read_record_id(const char *prompt, int *out);

/*
 * 依次读取 R、G、B 三个 0–255 的整数。
 * 任一通道读到 EOF 即返回 INPUT_EOF；指针为空返回 INPUT_ERROR。
 */
INPUTSTATUS input_read_rgb(int *r, int *g, int *b);

/*
 * 读取非空文本，去掉首尾空白后写入 buf。
 * 参数 buf_size 包含结尾 '\0'，因此可输入的字符数上限为 buf_size - 1。
 * 空串、全空白或超长输入会提示重试；成功返回 INPUT_OK。
 * 超长判断基于完整的一行，写入前还会再次检查目标缓冲区容量。
 */
INPUTSTATUS input_read_text(const char *prompt, char *buf, size_t buf_size);

/*
 * 按固定顺序读取一条完整渔获记录：渔船、品种、海域、重量、单价、日期。
 * 全部字段读取后再调用 record_validate() 做一次统一校验；校验失败时
 * 从渔船编号开始重新输入。
 * 参数 rec 必须非空；中途遇到 EOF 时已输入的部分字段可能保留在 rec 中，
 * 调用方应丢弃该记录，而不是把半成品写入数组。
 */
INPUTSTATUS input_read_catch_record(CatchRecord *rec);

/*
 * 把记录模块的 ResultCode 转成适合界面显示的中文短语。
 * 不会被修改或释放；未知结果码返回“未知错误”。
 */
const char *input_result_message(ResultCode rc);

#endif
