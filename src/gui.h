#ifndef GUI_H
#define GUI_H

#include "config.h"

/*
 * gui.h — 终端显示层接口
 *
 * 所有面向用户的菜单、提示和表格文字都集中在本模块输出，main.c 只
 * 负责组织业务数据。颜色输出在支持 ANSI 转义序列的终端生效；编码等
 * 初始化细节由 gui_init_console() 处理。
 */

/* 主菜单编号，与 gui_show_menu() 的显示顺序一一对应。 */
#define MENU_EXIT 0
#define MENU_ADD 1
#define MENU_RECORD_MANAGE 2 /* 显示所有信息：查询/修改/删除/排序 */
#define MENU_STAT 3
#define MENU_SAVE 4
#define MENU_IMPORT_CSV 5
#define MENU_SETTINGS 6

/* 设置子菜单编号。 */
#define SET_EXIT 0
#define SET_CHANGE_COLOR 1
#define SET_RESET_COLOR 2
#define SET_ACKNOWLEDGEMENTS 3
#define SET_AUTO_SAVE 4

/* “记录管理”子菜单编号。 */
#define REC_EXIT 0
#define REC_SHOW_ALL 1
#define REC_QUERY_BOAT 2
#define REC_QUERY_ID 3
#define REC_FILTER 4
#define REC_SORT 5
#define REC_MODIFY 6
#define REC_DELETE 7

/*
 * 初始化终端：Windows 下切换 UTF-8 输入输出代码页并尝试启用 ANSI；
 * 其他平台没有额外操作。应在输出任何中文或颜色序列前调用。
 */
void gui_init_console(void);

/*
 * 设置或清除界面主题色。
 * 参数 color：RGB 分量均在 0–255 时启用；NULL 或非法值等价于恢复默认。
 * 主题色仅用于菜单边框和标题等突出内容，成功/失败提示仍分别为绿/红色。
 */
void gui_set_color(const RGBColor *color);
void gui_reset_color(void);

/*
 * 输出输入提示并立即 fflush，确保提示显示在等待输入之前。
 * 提示使用黄色；prompt 为 NULL 时只输出空串。
 */
void gui_prompt(const char *prompt);

/* 输出一行黄色警告；msg 为 NULL 时输出空行。 */
void gui_show_warning(const char *msg);

/* 按 printf 格式输出黄色文本并换行；format 为 NULL 时只输出换行。 */
void gui_show_warningf(const char *format, ...);

/* 输出主菜单、设置菜单和记录管理菜单。 */
void gui_show_menu(void);
void gui_show_settings_menu(int auto_save_enabled);
void gui_show_acknowledgements(void);
void gui_show_record_menu(void);

/*
 * 输出带标题的多行结果（第一条通常为表头、第二条为分隔线）。
 * lines 中的字符串在调用期间必须有效；空数组按“无匹配”显示。
 * 单条失败提示会等待按键，表格和成功提示不会阻塞。
 */
void gui_show_result(const char *title, const char *const lines[], int n);

/* 输出渔船统计结果；text 为空或 NULL 时按“无匹配”处理。 */
void gui_show_stats(const char *text);

/* 输出绿色 CSV 导入摘要，path 必须在调用期间有效。 */
void gui_show_import_result(const char *path, int imported);

/*
 * 输出绿色成功信息或红色失败信息。
 * gui_show_failure() 在输出后调用 wait_for_key()，避免错误一闪而过；
 * 其余提示函数不暂停程序的执行，也不改变业务状态。
 */
void gui_show_success(const char *msg);
void gui_show_failure(const char *msg);

/* 输出两类常见的黄色提示：“当前库为空”和“没有找到匹配的记录”。 */
void gui_show_empty(void);
void gui_show_no_match(void);

#endif
