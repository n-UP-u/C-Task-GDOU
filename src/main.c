#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "gui.h"
#include "input.h"
#include "query.h"
#include "record.h"
#include "storage.h"

#define SHOW_LINE_SIZE 384

static CatchRecord records[MAX_RECORDS];
static int record_count = 0;
static int dirty = 0;
static int auto_save_enabled = 1;
static char data_path[RUNTIME_PATH_MAX];
static char theme_path[RUNTIME_PATH_MAX];

static const char *storage_error_text(int code)
{
    switch (code)
    {
    case STORAGE_OK: return "成功";
    case ERR_FILE_NOT_EXIST: return "文件不存在";
    case ERR_HEADER_MISMATCH: return "表头不匹配";
    case ERR_COL_COUNT: return "列数或字段格式错误";
    case ERR_OPEN_SAVE: return "无法打开保存文件";
    case ERR_WRITE: return "写入文件失败";
    case ERR_BAD_ARG: return "参数无效";
    case ERR_TOO_MANY: return "记录数超过上限";
    case ERR_READ: return "读取文件失败";
    default: return "未知错误";
    }
}

static int save_to(const char *path)
{
    int rc = storage_save(path, records, record_count);
    if (rc == STORAGE_OK)
    {
        dirty = 0;
        return 1;
    }
    char msg[1400];
    snprintf(msg, sizeof(msg), "保存失败：%s（%s）", path, storage_error_text(rc));
    gui_show_failure(msg);
    return 0;
}

static void commit(const char *success_msg)
{
    dirty = 1;
    if (!auto_save_enabled)
    {
        gui_show_success(success_msg);
        printf("自动保存已关闭，修改尚未写入文件；请使用“保存数据”。\n");
        return;
    }
    if (save_to(data_path))
    {
        gui_show_success(success_msg);
        printf("已自动保存。\n");
    }
    else
        gui_show_failure("操作已在内存中生效，但自动保存失败；请使用“保存数据”重试。");
}

static void show_table(const CatchRecord *const items[], int n, const char *title)
{
    static char buffers[MAX_RECORDS][SHOW_LINE_SIZE];
    const char *lines[MAX_RECORDS];

    for (int i = 0; i < n; i++)
    {
        double value = 0.0;
        calculate_value(items[i], &value);
        snprintf(buffers[i], SHOW_LINE_SIZE,
                 "%d | %s | %s | %s | %.2f | %.2f | %s | %.2f",
                 items[i]->id, items[i]->vessel_id, items[i]->species,
                 items[i]->sea_area, items[i]->weight_kg, items[i]->unit_price,
                 items[i]->catch_date, value);
        lines[i] = buffers[i];
    }
    gui_show_result(title, lines, n);
}

static void show_one(const CatchRecord *rec, const char *title)
{
    const CatchRecord *items[1] = {rec};
    show_table(items, 1, title);
}

static void show_all_records(void)
{
    if (record_count == 0)
    {
        gui_show_empty();
        return;
    }
    const CatchRecord *items[MAX_RECORDS];
    for (int i = 0; i < record_count; i++)
        items[i] = &records[i];
    show_table(items, record_count, "全部渔获记录：");
}

static void add_record(void)
{
    CatchRecord rec = {0};
    int new_id = 0;
    if (input_read_catch_record(&rec) != INPUT_OK)
    {
        gui_show_failure("添加已取消。");
        return;
    }
    ResultCode rc = record_add(records, &record_count, rec, &new_id);
    if (rc != RESULT_OK)
    {
        gui_show_failure(input_result_message(rc));
        return;
    }
    char msg[128];
    snprintf(msg, sizeof(msg), "添加成功，记录编号：%d。", new_id);
    commit(msg);
}

static void query_by_boat(void)
{
    char boat[MAX_ID_LEN];
    const CatchRecord *items[MAX_RECORDS];
    int n = 0;

    if (input_read_text("请输入渔船编号: ", boat, sizeof(boat)) != INPUT_OK)
        return;
    for (int i = 0; i < record_count; i++)
        if (strcmp(records[i].vessel_id, boat) == 0)
            items[n++] = &records[i];
    if (n == 0)
    {
        gui_show_no_match();
        return;
    }
    char title[160];
    snprintf(title, sizeof(title), "按渔船编号“%s”查询结果（%d 条）：", boat, n);
    show_table(items, n, title);
}

static void query_by_id(void)
{
    int id;
    const CatchRecord *found = NULL;
    if (input_read_record_id("请输入记录编号: ", &id) != INPUT_OK)
        return;
    if (find_by_id(records, record_count, id, &found) == FIND_OK)
    {
        show_one(found, "按编号查询结果：");
        return;
    }
    char msg[128];
    snprintf(msg, sizeof(msg), "未找到编号为 %d 的记录。", id);
    gui_show_failure(msg);
}

static void filter_records(void)
{
    int type;
    char keyword[MAX_AREA_LEN];
    const CatchRecord *items[MAX_RECORDS];
    int n = 0;

    if (input_read_menu("筛选方式：1. 按品种  2. 按海域\n请选择(1/2): ",
                        1, 2, &type) != INPUT_OK)
        return;
    if (input_read_text("请输入筛选关键字: ", keyword, sizeof(keyword)) != INPUT_OK)
        return;
    FindField field = (type == 1) ? FIND_FIELD_SPECIES : FIND_FIELD_SEA_AREA;
    FindResult fr = find_filter(records, record_count, field, keyword,
                                items, MAX_RECORDS, &n);
    if (fr == FIND_OK)
    {
        char title[256];
        snprintf(title, sizeof(title), "按%s“%s”筛选结果（%d 条）：",
                 type == 1 ? "品种" : "海域", keyword, n);
        show_table(items, n, title);
    }
    else if (fr == FIND_ERR_NO_MATCH)
        gui_show_no_match();
    else
        gui_show_failure("筛选失败：筛选条件无效或结果数量异常。");
}

static void sort_and_show(void)
{
    const CatchRecord *items[MAX_RECORDS];
    int n = 0;
    if (record_count == 0)
    {
        gui_show_empty();
        return;
    }
    if (find_sort_by_value(records, record_count, items, MAX_RECORDS, &n) != FIND_OK)
    {
        gui_show_failure("排序失败。");
        return;
    }
    show_table(items, n, "按单条货值从高到低排序（货值相同按编号升序）：");
}

static void show_boat_stats(void)
{
    char boat[MAX_ID_LEN];
    int n = 0;
    double total = 0.0;

    if (input_read_text("请输入渔船编号: ", boat, sizeof(boat)) != INPUT_OK)
        return;
    CalcResult cr = calculate_vessel_total(records, record_count, boat, &n, &total);
    if (cr == CALC_OK)
    {
        char text[512];
        snprintf(text, sizeof(text), "渔船编号：%s\n记录条数：%d\n总价值：%.2f 元",
                 boat, n, total);
        gui_show_stats(text);
    }
    else if (cr == CALC_ERR_NO_RECORD)
        gui_show_no_match();
    else
        gui_show_failure("统计失败：渔船编号无效或记录数量异常。");
}

static void modify_record(void)
{
    int id;
    const CatchRecord *old = NULL;
    if (input_read_record_id("请输入要修改的记录编号: ", &id) != INPUT_OK)
        return;
    if (find_by_id(records, record_count, id, &old) != FIND_OK)
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "未找到编号为 %d 的记录，无法修改。", id);
        gui_show_failure(msg);
        return;
    }
    show_one(old, "将修改以下记录，请重新输入全部字段：");

    CatchRecord rec = {0};
    if (input_read_catch_record(&rec) != INPUT_OK)
    {
        gui_show_failure("修改已取消，原记录未改动。");
        return;
    }
    ResultCode rc = record_modify(records, record_count, id, rec);
    if (rc != RESULT_OK)
    {
        gui_show_failure(input_result_message(rc));
        return;
    }
    commit("修改成功。");
}

static void delete_record(void)
{
    int id;
    const CatchRecord *old = NULL;
    char answer[16];
    if (input_read_record_id("请输入要删除的记录编号: ", &id) != INPUT_OK)
        return;
    if (find_by_id(records, record_count, id, &old) != FIND_OK)
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "未找到编号为 %d 的记录，无法删除。", id);
        gui_show_failure(msg);
        return;
    }
    show_one(old, "将删除以下记录：");
    if (input_read_text("确认删除？输入 y 确认，其他内容取消: ",
                        answer, sizeof(answer)) != INPUT_OK)
        return;
    if (answer[0] != 'y' && answer[0] != 'Y')
    {
        printf("已取消删除。\n");
        return;
    }
    ResultCode rc = record_delete(records, &record_count, id);
    if (rc != RESULT_OK)
    {
        gui_show_failure(input_result_message(rc));
        return;
    }
    commit("删除成功。");
}

static void run_record_menu(void)
{
    int choice;
    while (1)
    {
        gui_show_record_menu();
        if (input_read_menu("请选择(0-7)：", REC_EXIT, REC_DELETE, &choice) != INPUT_OK)
            break;
        if (choice == REC_EXIT)
            break;
        switch (choice)
        {
        case REC_SHOW_ALL: show_all_records(); break;
        case REC_QUERY_BOAT: query_by_boat(); break;
        case REC_QUERY_ID: query_by_id(); break;
        case REC_FILTER: filter_records(); break;
        case REC_SORT: sort_and_show(); break;
        case REC_MODIFY: modify_record(); break;
        case REC_DELETE: delete_record(); break;
        default: break;
        }
    }
}

static void import_csv(void)
{
    char path[260];
    static CatchRecord imported[MAX_RECORDS];
    int n = 0, err_line = 0;

    if (input_read_text("请输入 CSV 文件路径: ", path, sizeof(path)) != INPUT_OK)
        return;
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
    {
        gui_show_failure("CSV 文件不存在或无法读取，当前数据未改变。");
        return;
    }
    fclose(fp);

    int rc = storage_load(path, imported, &n, &err_line);
    if (rc != STORAGE_OK)
    {
        char msg[512];
        snprintf(msg, sizeof(msg), "CSV 导入失败：第 %d 行出错（%s），当前数据未改变。",
                 err_line, storage_error_text(rc));
        gui_show_failure(msg);
        return;
    }
    memcpy(records, imported, (size_t)n * sizeof(CatchRecord));
    record_count = n;
    dirty = 1;
    gui_show_import_result(path, n);
    if (!auto_save_enabled)
        printf("自动保存已关闭，导入结果尚未写入文件；请使用“保存数据”。\n");
    else if (!save_to(data_path))
        gui_show_failure("导入的数据只在内存中，写入默认数据文件失败；请使用“保存数据”重试。");
}

static void change_theme_color(void)
{
    RGBColor current = {0, 0, 0};
    int r, g, b;

    if (color_load(theme_path, &current) == 0)
        printf("当前主题颜色：R=%d G=%d B=%d\n", current.r, current.g, current.b);
    else
        printf("当前未设置主题颜色（使用终端默认颜色）。\n");

    if (input_read_rgb(&r, &g, &b) != INPUT_OK)
    {
        gui_show_failure("颜色输入已取消。");
        return;
    }

    RGBColor color = {r, g, b};
    if (color_save(theme_path, &color) != 0)
    {
        gui_show_failure("保存主题颜色失败，请检查可执行文件旁的 data 目录是否可写。");
        return;
    }
    gui_set_color(&color);
    gui_show_success("主题颜色已更新。");
}

static void reset_theme_color(void)
{
    errno = 0;
    if (remove(theme_path) != 0 && errno != ENOENT)
    {
        gui_show_failure("删除主题文件失败，无法恢复默认颜色。");
        return;
    }
    gui_reset_color();
    gui_show_success("已恢复默认颜色。");
}

static void toggle_auto_save(void)
{
    int new_state = !auto_save_enabled;
    int was_dirty = dirty;

    if (config_auto_save_save(new_state) != 0)
    {
        gui_show_failure("保存自动保存设置失败，请检查可执行文件旁的 data 目录是否可写。");
        return;
    }
    auto_save_enabled = new_state;
    if (!auto_save_enabled)
    {
        gui_show_success("自动保存已关闭；修改仅在内存中，请使用“保存数据”。");
        return;
    }
    if (was_dirty && !save_to(data_path))
    {
        gui_show_failure("自动保存已开启，但当前未保存数据写入失败；请使用“保存数据”重试。");
        return;
    }
    gui_show_success(was_dirty ? "自动保存已开启，当前数据已保存。" : "自动保存已开启。");
}

static void run_settings_menu(void)
{
    int choice;
    while (1)
    {
        gui_show_settings_menu(auto_save_enabled);
        if (input_read_menu("请选择(0-4)：", SET_EXIT, SET_AUTO_SAVE, &choice) != INPUT_OK)
            break;
        switch (choice)
        {
        case SET_EXIT:
            return;
        case SET_CHANGE_COLOR:
            change_theme_color();
            break;
        case SET_RESET_COLOR:
            reset_theme_color();
            break;
        case SET_ACKNOWLEDGEMENTS:
            gui_show_acknowledgements();
            break;
        case SET_AUTO_SAVE:
            toggle_auto_save();
            break;
        default:
            break;
        }
    }
}

static int handle_exit_request(INPUTSTATUS st, int choice)
{
    char answer[16];

    if (st != INPUT_OK)
    {
        if (dirty && auto_save_enabled)
        {
            if (!save_to(data_path))
                return -1;
        }
        else if (dirty)
        {
            gui_show_failure("输入已结束，未保存的修改未写入文件。");
            return -1;
        }
        return 1;
    }
    if (choice != MENU_EXIT || !dirty)
        return 1;
    if (auto_save_enabled)
        return save_to(data_path) ? 1 : 0;

    st = input_read_text("有未保存的修改。输入 y 保存并退出，n 放弃并退出，其他内容取消退出: ",
                         answer, sizeof(answer));
    if (st == INPUT_EOF)
    {
        gui_show_failure("输入已结束，未保存的修改未写入文件。");
        return -1;
    }
    if (answer[0] == 'y' || answer[0] == 'Y')
    {
        if (!save_to(data_path))
            return 0;
        gui_show_success("保存成功。");
        return 1;
    }
    if (answer[0] == 'n' || answer[0] == 'N')
    {
        printf("已放弃未保存的修改。\n");
        return 1;
    }
    printf("已取消退出。\n");
    return 0;
}

int main(void)
{
    int choice;
    int err_line = 0;

    gui_init_console();
    if (!runtime_data_path(STORAGE_FILE, data_path, sizeof(data_path)) ||
        !runtime_data_path(COLOR_FILE, theme_path, sizeof(theme_path)))
    {
        gui_show_failure("启动失败：无法创建或访问可执行文件旁的 data 目录。");
        return 1;
    }
    auto_save_enabled = config_auto_save_load();
    RGBColor theme;
    if (color_load(theme_path, &theme) == 0)
        gui_set_color(&theme);
    int rc = storage_load(data_path, records, &record_count, &err_line);
    if (rc != STORAGE_OK)
    {
        char msg[1400];
        snprintf(msg, sizeof(msg),
                 "启动失败：数据文件 %s 第 %d 行出错（%s）。为避免覆盖原文件，程序已退出。",
                 data_path, err_line, storage_error_text(rc));
        gui_show_failure(msg);
        return 1;
    }

    while (1)
    {
        gui_show_menu();
        INPUTSTATUS st = input_read_menu("请选择菜单项(0-6)：",
                                         MENU_EXIT, MENU_SETTINGS, &choice);
        if (st != INPUT_OK || choice == MENU_EXIT)
        {
            int exit_result = handle_exit_request(st, choice);
            if (exit_result < 0)
                return 1;
            if (exit_result > 0)
                break;
            continue;
        }
        switch (choice)
        {
        case MENU_ADD: add_record(); break;
        case MENU_RECORD_MANAGE: run_record_menu(); break;
        case MENU_STAT: show_boat_stats(); break;
        case MENU_SAVE:
            if (save_to(data_path))
                gui_show_success("保存成功。");
            break;
        case MENU_IMPORT_CSV: import_csv(); break;
        case MENU_SETTINGS: run_settings_menu(); break;
        default: break;
        }
    }
    printf("已退出。\n");
    return 0;
}
