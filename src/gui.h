#ifndef GUI_H
#define GUI_H

#include "config.h"

/* 主菜单编号 */
#define MENU_EXIT 0
#define MENU_ADD 1
#define MENU_RECORD_MANAGE 2 /* 显示所有信息：查询/修改/删除/排序 */
#define MENU_STAT 3
#define MENU_SAVE 4
#define MENU_IMPORT_CSV 5
#define MENU_SETTINGS 6

/* 设置子菜单编号 */
#define SET_EXIT 0
#define SET_CHANGE_COLOR 1
#define SET_RESET_COLOR 2
#define SET_ACKNOWLEDGEMENTS 3
#define SET_AUTO_SAVE 4

/* “显示所有信息”子菜单编号 */
#define REC_EXIT 0
#define REC_SHOW_ALL 1
#define REC_QUERY_BOAT 2
#define REC_QUERY_ID 3
#define REC_FILTER 4
#define REC_SORT 5
#define REC_MODIFY 6
#define REC_DELETE 7

/* Windows 控制台切换为 UTF-8；其他平台为空操作 */
void gui_init_console(void);

/* 设置/清除界面主题色。 */
void gui_set_color(const RGBColor *color);
void gui_reset_color(void);

/* 输出黄色输入提示并刷新，或输出一行黄色提示。 */
void gui_prompt(const char *prompt);
void gui_show_warning(const char *msg);
void gui_show_warningf(const char *format, ...);

void gui_show_menu(void);

void gui_show_settings_menu(int auto_save_enabled);
void gui_show_acknowledgements(void);

void gui_show_record_menu(void);

void gui_show_result(const char *title, const char *const lines[], int n);
void gui_show_stats(const char *text);
void gui_show_import_result(const char *path, int imported);

void gui_show_success(const char *msg);
void gui_show_failure(const char *msg);
void gui_show_empty(void);
void gui_show_no_match(void);

#endif
