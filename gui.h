#ifndef GUI_H
#define GUI_H

/* 主菜单编号 */
#define MENU_EXIT          0
#define MENU_ADD           1
#define MENU_RECORD_MANAGE 2   /* 显示所有信息：查询/修改/删除/排序 */
#define MENU_STAT          3
#define MENU_SAVE          4
#define MENU_IMPORT_CSV    5
#define MENU_SETTINGS      6

/* “显示所有信息”子菜单编号 */
#define REC_EXIT           0
#define REC_SHOW_ALL       1
#define REC_QUERY_BOAT     2
#define REC_QUERY_ID       3
#define REC_FILTER         4
#define REC_SORT           5
#define REC_MODIFY         6
#define REC_DELETE         7

/* “设置”子菜单编号 */
#define SET_EXIT           0
#define SET_CHANGE_COLOR   1
#define SET_RESET_COLOR    2

/* Windows 控制台切换为 UTF-8；其他平台为空操作 */
void gui_init_console(void);

/*
 * 设置终端文字颜色（真彩色 RGB）。
 * RGB 由文件模块从配置文件读取，UI 只负责应用。
 * 返回 1 表示设置成功，0 表示 RGB 不在 0~255 范围内。
 */
int  gui_set_text_color(int r, int g, int b);
void gui_reset_text_color(void);

/* 输入一组 RGB 颜色值，成功返回 1，输入无效返回 0 */
int  gui_input_rgb(int *r, int *g, int *b);

void gui_show_menu(void);
int  gui_read_menu_choice(void);

void gui_show_record_menu(void);
int  gui_read_record_choice(void);

void gui_show_settings_menu(void);
int  gui_read_settings_choice(void);

/*
 * 输入一条渔获记录的各字段（不含记录编号）。
 * 返回 1 表示成功，0 表示输入无效或取消。
 */
int gui_input_record(char boat[], int boat_size,
                     char species[], int species_size,
                     char area[], int area_size,
                     double *weight, double *price,
                     char date[], int date_size);

/* 输入查询/修改/删除用的记录编号，失败返回 -1 */
int gui_input_record_id(void);

/* 输入筛选条件：type=1 按品种，type=2 按海域 */
int gui_input_filter(int *type, char keyword[], int size);

/* 输入渔船编号（用于按渔船查询、统计总价值） */
int gui_input_boat(char boat[], int size);

/* 输入 CSV 文件路径，成功返回 1，空路径/取消返回 0 */
int gui_input_csv_path(char path[], int size);

/* 输入保存文件路径，成功返回 1，空路径/取消返回 0 */
int gui_input_save_path(char path[], int size);

/* 显示若干行已经格式化好的记录文本 */
void gui_show_records(const char *const lines[], int n);
void gui_show_result(const char *title, const char *const lines[], int n);
void gui_show_stats(const char *text);
void gui_show_import_result(const char *path, int imported, int skipped);

void gui_show_success(const char *msg);
void gui_show_failure(const char *msg);
void gui_show_empty(void);
void gui_show_no_match(void);
void gui_pause(void);

#endif
