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
#define TABLE_COLUMN_COUNT 8
#define TABLE_CELL_SIZE 64

static const char *const table_headings[TABLE_COLUMN_COUNT] = {
    "编号", "渔船编号", "品种", "海域",
    "重量(吨)", "单价(元/吨)", "捕捞日期", "货值(元)"
};
static const int table_right_aligned[TABLE_COLUMN_COUNT] = {
    1, 0, 0, 0, 1, 1, 0, 1
};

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

static int save_to(const char *path, const char *failure_msg)
{
    int rc = storage_save(path, records, record_count);
    if (rc == STORAGE_OK)
    {
        dirty = 0;
        return 1;
    }
    char msg[1400];
    if (failure_msg != NULL)
        snprintf(msg, sizeof(msg), "%s（%s）", failure_msg,
                 storage_error_text(rc));
    else
        snprintf(msg, sizeof(msg), "保存失败：%s（%s）", path,
                 storage_error_text(rc));
    gui_show_failure(msg);
    return 0;
}

static void commit(const char *success_msg)
{
    dirty = 1;
    if (!auto_save_enabled)
    {
        gui_show_success(success_msg);
        gui_show_warning("自动保存已关闭，修改尚未写入文件；请使用“保存数据”。");
        return;
    }
    if (save_to(data_path,
                "操作已在内存中生效，但自动保存失败；请使用“保存数据”重试。"))
    {
        gui_show_success(success_msg);
        gui_show_success("已自动保存。");
    }
}

static int codepoint_width(unsigned int cp)
{
    if (cp < 32 || (cp >= 0x7F && cp < 0xA0) ||
        (cp >= 0x0300 && cp <= 0x036F))
        return 0;
    if ((cp >= 0x1100 && cp <= 0x115F) ||
        (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F) ||
        (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFE10 && cp <= 0xFE19) ||
        (cp >= 0xFE30 && cp <= 0xFE6F) ||
        (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) ||
        (cp >= 0x1F300 && cp <= 0x1FAFF) ||
        (cp >= 0x20000 && cp <= 0x3FFFD))
        return 2;
    return 1;
}

static int next_character_width(const unsigned char *text, size_t *bytes)
{
    unsigned int cp;
    size_t len;

    if (text[0] < 0x80)
    {
        *bytes = 1;
        return codepoint_width(text[0]);
    }
    if ((text[0] & 0xE0) == 0xC0)
    {
        len = 2;
        cp = text[0] & 0x1F;
    }
    else if ((text[0] & 0xF0) == 0xE0)
    {
        len = 3;
        cp = text[0] & 0x0F;
    }
    else if ((text[0] & 0xF8) == 0xF0)
    {
        len = 4;
        cp = text[0] & 0x07;
    }
    else
    {
        *bytes = 1;
        return 1;
    }

    for (size_t i = 1; i < len; i++)
    {
        if ((text[i] & 0xC0) != 0x80)
        {
            *bytes = 1;
            return 1;
        }
        cp = (cp << 6) | (text[i] & 0x3F);
    }
    *bytes = len;
    return codepoint_width(cp);
}

static int display_width(const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    int width = 0;

    while (*p != '\0')
    {
        size_t bytes = 1;
        width += next_character_width(p, &bytes);
        p += bytes;
    }
    return width;
}

static int append_text(char *out, size_t out_size, size_t *used, const char *text)
{
    size_t len = strlen(text);

    if (*used + len >= out_size)
        return 0;
    memcpy(out + *used, text, len + 1);
    *used += len;
    return 1;
}

static int append_repeated(char *out, size_t out_size, size_t *used,
                           char ch, int count)
{
    if (count < 0 || *used + (size_t)count >= out_size)
        return 0;
    memset(out + *used, ch, (size_t)count);
    *used += (size_t)count;
    out[*used] = '\0';
    return 1;
}

static int format_table_line(char *out, size_t out_size,
                             char cells[][TABLE_CELL_SIZE],
                             const int widths[])
{
    size_t used = 0;

    out[0] = '\0';
    for (int col = 0; col < TABLE_COLUMN_COUNT; col++)
    {
        int padding = widths[col] - display_width(cells[col]);
        if (table_right_aligned[col])
        {
            if (!append_repeated(out, out_size, &used, ' ', padding) ||
                !append_text(out, out_size, &used, cells[col]))
                return 0;
        }
        else if (!append_text(out, out_size, &used, cells[col]) ||
                 !append_repeated(out, out_size, &used, ' ', padding))
        {
            return 0;
        }
        if (col + 1 < TABLE_COLUMN_COUNT &&
            !append_text(out, out_size, &used, " | "))
            return 0;
    }
    return 1;
}

static int format_table_separator(char *out, size_t out_size, const int widths[])
{
    size_t used = 0;

    out[0] = '\0';
    for (int col = 0; col < TABLE_COLUMN_COUNT; col++)
    {
        if (!append_repeated(out, out_size, &used, '-', widths[col]))
            return 0;
        if (col + 1 < TABLE_COLUMN_COUNT &&
            !append_text(out, out_size, &used, "-+-"))
            return 0;
    }
    return 1;
}

static void fill_table_cells(const CatchRecord *record,
                             char cells[][TABLE_CELL_SIZE])
{
    double value = 0.0;

    calculate_value(record, &value);
    snprintf(cells[0], TABLE_CELL_SIZE, "%d", record->id);
    snprintf(cells[1], TABLE_CELL_SIZE, "%s", record->vessel_id);
    snprintf(cells[2], TABLE_CELL_SIZE, "%s", record->species);
    snprintf(cells[3], TABLE_CELL_SIZE, "%s", record->sea_area);
    snprintf(cells[4], TABLE_CELL_SIZE, "%.2f", record->weight_kg);
    snprintf(cells[5], TABLE_CELL_SIZE, "%.2f", record->unit_price);
    snprintf(cells[6], TABLE_CELL_SIZE, "%s", record->catch_date);
    snprintf(cells[7], TABLE_CELL_SIZE, "%.2f", value);
}

static void show_table(const CatchRecord *const items[], int n, const char *title)
{
    static char buffers[MAX_RECORDS][SHOW_LINE_SIZE];
    static char header_line[SHOW_LINE_SIZE];
    static char separator_line[SHOW_LINE_SIZE];
    const char *lines[MAX_RECORDS + 2];
    int widths[TABLE_COLUMN_COUNT];
    char cells[TABLE_COLUMN_COUNT][TABLE_CELL_SIZE];

    for (int col = 0; col < TABLE_COLUMN_COUNT; col++)
        widths[col] = display_width(table_headings[col]);
    for (int i = 0; i < n; i++)
    {
        fill_table_cells(items[i], cells);
        for (int col = 0; col < TABLE_COLUMN_COUNT; col++)
        {
            int width = display_width(cells[col]);
            if (width > widths[col])
                widths[col] = width;
        }
    }

    for (int col = 0; col < TABLE_COLUMN_COUNT; col++)
        snprintf(cells[col], TABLE_CELL_SIZE, "%s", table_headings[col]);
    format_table_line(header_line, sizeof(header_line), cells, widths);
    format_table_separator(separator_line, sizeof(separator_line), widths);
    lines[0] = header_line;
    lines[1] = separator_line;

    for (int i = 0; i < n; i++)
    {
        fill_table_cells(items[i], cells);
        format_table_line(buffers[i], SHOW_LINE_SIZE, cells, widths);
        lines[i + 2] = buffers[i];
    }
    gui_show_result(title, lines, n + 2);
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
        gui_show_warning("添加已取消。");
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
    gui_show_warning(msg);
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
    int field_choice;
    int order_choice;
    int n = 0;

    if (record_count == 0)
    {
        gui_show_empty();
        return;
    }

    gui_show_warningf("\n排序字段：");
    for (int i = 0; i < TABLE_COLUMN_COUNT; i++)
        gui_show_warningf("%d. %s", i + 1, table_headings[i]);
    if (input_read_menu("请选择(1-8)：", SORT_FIELD_ID, SORT_FIELD_VALUE,
                        &field_choice) != INPUT_OK)
        return;

    gui_show_warning("排序方向：\n1. 升序\n2. 降序");
    if (input_read_menu("请选择(1-2)：", SORT_ASCENDING, SORT_DESCENDING,
                        &order_choice) != INPUT_OK)
        return;

    if (find_sort(records, record_count, (SortField)field_choice,
                  (SortOrder)order_choice, items, MAX_RECORDS, &n) != FIND_OK)
    {
        gui_show_failure("排序失败。");
        return;
    }

    char title[160];
    snprintf(title, sizeof(title), "按%s%s排序（主字段相同按记录编号升序）：",
             table_headings[field_choice - 1],
             order_choice == SORT_ASCENDING ? "升序" : "降序");
    show_table(items, n, title);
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
        gui_show_warning(msg);
        return;
    }
    show_one(old, "将修改以下记录，请重新输入全部字段：");

    CatchRecord rec = {0};
    if (input_read_catch_record(&rec) != INPUT_OK)
    {
        gui_show_warning("修改已取消，原记录未改动。");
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
        gui_show_warning(msg);
        return;
    }
    show_one(old, "将删除以下记录：");
    if (input_read_text("确认删除？输入 y 确认，其他内容取消: ",
                        answer, sizeof(answer)) != INPUT_OK)
        return;
    if (answer[0] != 'y' && answer[0] != 'Y')
    {
        gui_show_warning("已取消删除。");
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

/* 终端拖拽路径时可能带成对引号，fopen 不识别这些引号。 */
static void strip_surrounding_quotes(char *path)
{
    size_t len = strlen(path);

    if (len >= 2 &&
        (path[0] == '\'' || path[0] == '"') &&
        path[len - 1] == path[0])
    {
        memmove(path, path + 1, len - 2);
        path[len - 2] = '\0';
    }
}

static void import_csv(void)
{
    char path[260];
    static CatchRecord imported[MAX_RECORDS];
    int n = 0, err_line = 0;

    if (input_read_text("请输入 CSV 文件路径: ", path, sizeof(path)) != INPUT_OK)
        return;
    strip_surrounding_quotes(path);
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
        gui_show_warning("自动保存已关闭，导入结果尚未写入文件；请使用“保存数据”。");
    else
        (void)save_to(data_path,
                      "导入的数据只在内存中，写入默认数据文件失败；请使用“保存数据”重试。");
}

static void change_theme_color(void)
{
    RGBColor current = {0, 0, 0};
    int r, g, b;

    if (color_load(theme_path, &current) == 0)
        gui_show_warningf("当前主题颜色：R=%d G=%d B=%d",
                          current.r, current.g, current.b);
    else
        gui_show_warning("当前未设置主题颜色（使用终端默认颜色）。");

    if (input_read_rgb(&r, &g, &b) != INPUT_OK)
    {
        gui_show_warning("颜色输入已取消。");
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
        gui_show_warning("自动保存已关闭；修改仅在内存中，请使用“保存数据”。");
        return;
    }
    if (was_dirty &&
        !save_to(data_path,
                 "自动保存已开启，但当前未保存数据写入失败；请使用“保存数据”重试。"))
        return;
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
            if (!save_to(data_path, NULL))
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
        return save_to(data_path, NULL) ? 1 : 0;

    st = input_read_text("有未保存的修改。输入 y 保存并退出，n 放弃并退出，其他内容取消退出: ",
                         answer, sizeof(answer));
    if (st == INPUT_EOF)
    {
        gui_show_failure("输入已结束，未保存的修改未写入文件。");
        return -1;
    }
    if (answer[0] == 'y' || answer[0] == 'Y')
    {
        if (!save_to(data_path, NULL))
            return 0;
        gui_show_success("保存成功。");
        return 1;
    }
    if (answer[0] == 'n' || answer[0] == 'N')
    {
        gui_show_warning("已放弃未保存的修改。");
        return 1;
    }
    gui_show_warning("已取消退出。");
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
            if (save_to(data_path, NULL))
                gui_show_success("保存成功。");
            break;
        case MENU_IMPORT_CSV: import_csv(); break;
        case MENU_SETTINGS: run_settings_menu(); break;
        default: break;
        }
    }
    gui_show_success("已退出。");
    return 0;
}
