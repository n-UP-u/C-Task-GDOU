/*
 * main.c — 应用入口、菜单调度、终端表格排版和业务流程编排
 *
 * 程序分层：
 *   input.c    读取并初步验证键盘输入；
 *   record.c   记录级统一校验及数组增删改；
 *   query.c    查询、筛选、排序和统计（只读原记录数组）；
 *   storage.c  CSV 读写；
 *   config.c   运行目录、主题与自动保存配置；
 *   gui.c      终端颜色、菜单和统一输出。
 *
 * 本文件维护唯一的全局记录数组 records[] 及其条数，把用户菜单选择
 * 组织成完整流程。所有成功修改内存的操作最终都经过 commit() 决定是否
 * 自动写盘；数据文件固定保存在可执行文件旁的 data/ 目录。
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "gui.h"
#include "input.h"
#include "query.h"
#include "record.h"
#include "storage.h"

#define SHOW_LINE_SIZE 384      /* 一行完整表格文本的最大字节数（含 '\0'） */
#define TABLE_COLUMN_COUNT 8    /* 编号、渔船、品种、海域、重量、单价、日期、货值 */
#define TABLE_CELL_SIZE 64      /* 单元格文本缓冲区，足够容纳最长字段和数值 */

/* 表头与列顺序固定；排序菜单也用这张表生成 1–8 的字段名称。 */
static const char *const table_headings[TABLE_COLUMN_COUNT] = {
    "编号", "渔船编号", "品种", "海域",
    "重量(吨)", "单价(元/吨)", "捕捞日期", "货值(元)"};
/* 与表头一一对应：1 表示数字列右对齐，0 表示文本列左对齐。 */
static const int table_right_aligned[TABLE_COLUMN_COUNT] = {
    1, 0, 0, 0, 1, 1, 0, 1};

/* 内存中的全部记录，有效范围为 records[0..record_count-1]。 */
static CatchRecord records[MAX_RECORDS];
static int record_count = 0;
/* 1 表示内存中有尚未成功写入默认数据文件的修改。 */
static int dirty = 0;
/* 是否在每次增删改后自动保存；启动时由 data/config.txt 覆盖默认值 1。 */
static int auto_save_enabled = 1;
/* 默认数据文件与主题文件的完整路径，启动时按可执行文件位置计算。 */
static char data_path[RUNTIME_PATH_MAX];
static char theme_path[RUNTIME_PATH_MAX];

/*
 * 把存储错误码转换为面向用户的中文说明。
 * 返回值是字符串常量，只用于拼接提示，调用方不应修改或释放。
 */
static const char *storage_error_text(int code)
{
    switch (code)
    {
    case STORAGE_OK:
        return "成功";
    case ERR_FILE_NOT_EXIST:
        return "文件不存在";
    case ERR_HEADER_MISMATCH:
        return "表头不匹配";
    case ERR_COL_COUNT:
        return "列数或字段格式错误";
    case ERR_OPEN_SAVE:
        return "无法打开保存文件";
    case ERR_WRITE:
        return "写入文件失败";
    case ERR_BAD_ARG:
        return "参数无效";
    case ERR_TOO_MANY:
        return "记录数超过上限";
    case ERR_READ:
        return "读取文件失败";
    default:
        return "未知错误";
    }
}

/*
 * 把当前内存记录完整保存到 path，并统一重置脏标记或显示错误。
 * 参数 failure_msg：可选的自定义失败前缀；为 NULL 时使用带文件路径的
 *      默认说明。无论成功失败都会返回 1/0，成功才把 dirty 置为 0，
 *      因此写入失败后仍会提示用户通过“保存数据”重试。
 */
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

/*
 * 一次成功的增、删、改、导入之后的统一提交动作。
 * 先置 dirty=1；自动保存关闭时只提示内存已生效；开启时调用 save_to()
 * 写盘。写入失败不会回滚内存中的修改，而是保留 dirty 并提示重试。
 */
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

/*
 * 估算一个 Unicode 码点占用的终端列数（不依赖 locale）。
 * 返回 0：控制字符、ESC、组合附加符号等不占显示宽度；
 * 返回 2：中文、日文、韩文、全角符号和常见 emoji 等宽字符；
 * 返回 1：其余半角/普通可见字符。
 * 这是用于表格对齐的简化宽度表，不是完整的 Unicode East Asian Width。
 */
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

/*
 * 解码 text 指向的一下个 UTF-8 字符并估算其显示宽度。
 * 参数 bytes：输出该字符占用的字节数，调用方据此推进指针。
 * 对完整 ASCII 和 2–4 字节序列正常解码；遇非法起始字节、缺失/非法
 * 续字节时按 1 字节、宽度 1 处理（吞掉一个坏字节），使排版函数不会
 * 停在原地。这里假定调用方传入以 '\0' 结尾的字符串。
 */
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

/*
 * 计算字符串在终端中占用的总列数。
 * 按 UTF-8 字符逐个调用 next_character_width()，而不是直接使用
 * strlen()，所以中文等宽字符能按两列正确对齐。
 */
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

/*
 * 把字符串 text 追加到 out[*used] 处，并保留结尾 '\0'。
 * 返回 1 表示成功；如果剩余空间不足以容纳 text 和终止符，则返回 0
 * 且不改动 used/out。参数由内部排版函数保证有效。
 */
static int append_text(char *out, size_t out_size, size_t *used, const char *text)
{
    size_t len = strlen(text);

    if (*used + len >= out_size)
        return 0;
    memcpy(out + *used, text, len + 1);
    *used += len;
    return 1;
}

/*
 * 连续追加 count 个字符 ch，用于补齐空格或绘制分隔线。
 * count 为负或容量不足时返回 0，且不改动 out/used；成功时写入新的
 * 终止符、更新已用长度并返回 1。
 */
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

/*
 * 按列宽把一行 8 个单元格拼成表格文本。
 * widths[col] 是该列最大显示宽度；文本列右侧补空格，数字列左侧补空格，
 * 列之间插入 " | "。返回 1 表示完整输出，容量不足返回 0（out 可能已有
 * 部分内容）。各列的 width 均不小于对应单元格显示宽度。
 */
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

/*
 * 根据列宽生成表格分隔线：每列输出 widths[col] 个 '-'，相邻列之间插入
 * "-+-"。返回 1 表示成功，容量不足返回 0。
 */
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

/*
 * 把一条记录转换成 8 个展示单元格。
 * 数值统一保留两位小数；货值不存储在记录中，由 calculate_value() 按
 * 重量 × 单价即时计算后放在最后一列。record 与 cells 由调用方保证有效。
 */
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

/*
 * 计算各列宽度并显示一个包含表头、分隔线和 n 条记录的表格。
 *
 * 列宽取“表头显示宽度”和“所有单元格显示宽度”的最大值，因此数字列可
 * 右对齐，中文列仍能保持边框整齐。最多 10000 行的输出缓冲区使用
 * static 存储，避免在栈上分配数 MB 空间；包含该缓冲区的 lines[] 仅
 * 在本次 gui_show_result() 调用期间有效，所以本函数不适合递归/多线程
 * 同时调用。n 应满足 0 <= n <= MAX_RECORDS。
 */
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

/* 将单条记录包装成一项表格后显示，查询编号和修改/删除确认时复用。 */
static void show_one(const CatchRecord *rec, const char *title)
{
    const CatchRecord *items[1] = {rec};
    show_table(items, 1, title);
}

/*
 * 显示全部有效记录。空库给出“当前库为空”；非空时按当前数组顺序建立
 * 指针列表，不改变原数组，也不对显示内容排序。
 */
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

/*
 * “录入渔获信息”流程。
 * 先读取到独立的局部记录，成功后再交给 record_add() 校验并分配编号；
 * 输入取消或业务校验失败都不会影响现有数组。成功后经过 commit() 尝试
 * 自动保存，并报告新编号。
 */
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

/*
 * 按渔船编号查询。
 * 用户输入经过去首尾空白处理，与记录中的 vessel_id 做区分大小写的
 * 精确字符串比较；所有匹配项按原数组顺序显示。
 */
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

/*
 * 按记录编号查询。find_by_id() 返回只读指针；未找到时用黄色提示显示
 * 具体编号。输入取消（EOF）则静默返回。
 */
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

/*
 * 按品种或海域筛选。
 * 先选择字段，再输入关键字，由 find_filter() 完成去首尾空白后的精确
 * 匹配并返回指针视图。区分“无匹配”与参数/容量错误并给出不同提示。
 */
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

/*
 * 排序显示。
 * 空库直接提示；否则用同一张表头作为字段菜单，读取 1–8 的主字段和
 * 升/降序，再调用 find_sort()。排序只生成指向原记录的指针数组，不改
 * 变 records[] 的存储顺序；相等主字段按编号升序由查询模块保证。
 */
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

/*
 * 按渔船编号统计。
 * calculate_vessel_total() 同时返回匹配条数和货值合计；本函数只负责
 * 读取渔船编号和格式化显示，区分无匹配与其他参数错误。
 */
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

/*
 * 修改记录。
 * 先按编号定位并显示旧记录，然后重新读取整条记录（防止部分字段修改
 * 导致新旧混合）。取消或 record_modify() 校验失败时原记录保持不变；
 * 编号由原 id 固定，不能被输入覆盖。
 */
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

/*
 * 删除记录。
 * 定位并显示待删除内容后必须再次确认：仅首字符为 y/Y 才真正删除，其余
 * 内容或输入取消都保留记录。删除成功后数组左移并由 commit() 尝试保存。
 */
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

/*
 * 记录管理子菜单循环。
 * 每次显示 REC_* 菜单并读取 0–7；0 返回，输入 EOF 也结束循环。各分支
 * 分别调用查询、筛选、排序、修改或删除处理函数。
 */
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
        case REC_SHOW_ALL:
            show_all_records();
            break;
        case REC_QUERY_BOAT:
            query_by_boat();
            break;
        case REC_QUERY_ID:
            query_by_id();
            break;
        case REC_FILTER:
            filter_records();
            break;
        case REC_SORT:
            sort_and_show();
            break;
        case REC_MODIFY:
            modify_record();
            break;
        case REC_DELETE:
            delete_record();
            break;
        default:
            break;
        }
    }
}

/*
 * 去掉路径最外层成对的单引号或双引号。
 * 某些终端把拖入的文件路径包成 'path' 或 "path"，fopen 不认识这些
 * 引号。仅当首尾引号相同且长度至少为 2 时才去掉；不处理不成对引号，
 * 也不改变路径中的其他字符。原地修改后长度减少 2。
 */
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

/*
 * 从用户指定的 CSV 导入全部记录。
 *
 * 先把内容读入 static 临时数组 imported[]；只有 storage_load() 完整
 * 成功后才一次性 memcpy 到 records[]，因此文件缺失、表头错误或中间
 * 某行非法都不会破坏当前内存数据。导入是“替换”而不是追加。
 * 成功替换后 dirty=1；自动保存关闭时提示手动保存，开启时尝试写默认
 * 数据文件。目标保存失败不回滚新导入的内存数据，仍可手工重试保存。
 */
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

/*
 * 交互设置主题色。
 * 先显示当前已加载颜色（或默认色），再读取 R/G/B。只有 color_save()
 * 成功写盘后才更新 GUI 内存颜色，避免屏幕显示与配置不一致；EOF 视为
 * 取消，不改变原有颜色。
 */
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

/*
 * 恢复默认终端颜色：删除主题配置文件。
 * 若文件本来就不存在（ENOENT）也视为成功；其他删除失败则不改变当前
 * 内存颜色并提示检查权限。成功后关闭主题色，使用终端默认前景色。
 */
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

/*
 * 切换自动保存开关。
 * 先持久化新状态到 config.txt，保存失败则保持原状态不变；写盘成功才
 * 更新 auto_save_enabled。关闭时只提示未保存修改仍在内存；重新开启时
 * 如果之前有脏数据，立即尝试保存，失败则保持开启和 dirty，提醒重试。
 */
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

/*
 * 设置子菜单循环（0–4）：改色、恢复默认、致谢、切换自动保存。
 * SET_EXIT 用 return 直接返回；EOF 使循环结束；其他选项完成后继续显示
 * 菜单，以便用户连续调整。
 */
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

/*
 * 统一处理退出或输入结束，并决定是否继续主循环。
 *
 * 返回值约定：
 *   -1：退出且发生不可恢复的输入/保存错误，调用方应以状态 1 结束；
 *    0：取消退出（例如保存失败或用户输入其他内容），继续运行；
 *    1：可以正常退出主循环。
 *
 * 流程：
 *   1. st != INPUT_OK（EOF/错误）时必定退出：若自动保存开启且有脏数据，
 *      先尝试保存；若自动保存关闭且仍有脏数据，报告未保存并返回 -1。
 *   2. 正常选择退出且无脏数据，直接允许退出；自动保存开启时有脏数据
 *      则尝试保存，失败则留在程序内。
 *   3. 自动保存关闭且有脏数据时，询问 y 保存并退出、n 放弃并退出、
 *      其他内容取消退出；读到 EOF 则报告未保存并以错误结束。
 *   4. 保存失败时，y 分支返回 0 让用户继续处理；普通退出分支同理。
 */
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

/*
 * 程序入口和主菜单循环。
 *
 * 启动顺序：初始化控制台 → 确定可执行文件旁的数据/主题路径 → 读取
 * 自动保存设置 → 尝试加载主题 → 读取数据文件。数据文件格式错误时
 * 立即显示原因并退出，避免后续保存覆盖原文件；不存在则按空库启动。
 * 主循环把菜单选择分派给各流程；只有用户选择退出或输入结束时才离开。
 */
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
        case MENU_ADD:
            add_record();
            break;
        case MENU_RECORD_MANAGE:
            run_record_menu();
            break;
        case MENU_STAT:
            show_boat_stats();
            break;
        case MENU_SAVE:
            if (save_to(data_path, NULL))
                gui_show_success("保存成功。");
            break;
        case MENU_IMPORT_CSV:
            import_csv();
            break;
        case MENU_SETTINGS:
            run_settings_menu();
            break;
        default:
            break;
        }
    }
    gui_show_success("已退出。");
    return 0;
}
