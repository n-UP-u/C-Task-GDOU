/*
 * demo_main.c —— 只用来测试 gui.h / gui.c 的界面效果
 * 不读写文件，也不保存真实记录，实际项目请使用你们自己的 main.c。
 * 编译：gcc -std=c11 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 demo_main.c gui.c -o output\demo_main.exe
 */
#include <stdio.h>
#include <string.h>
#include "gui.h"

static const char *sample_lines[] = {
    "1,B01,带鱼,东海,100.00,25.50,2026-12-20",
    "2,B02,鲈鱼,南海,80.50,30.00,2026-12-19"};

static void run_record_menu(void)
{
    int choice;
    while (1)
    {
        gui_show_record_menu();
        choice = gui_read_record_choice();
        if (choice < 0 || choice == REC_EXIT)
        {
            break;
        }
        switch (choice)
        {
        case REC_SHOW_ALL:
            gui_show_records(sample_lines, 2);
            break;
        case REC_QUERY_BOAT:
        {
            char boat[20];
            if (gui_input_boat(boat, sizeof(boat)))
            {
                if (strcmp(boat, "B01") == 0)
                {
                    gui_show_result("按渔船编号查询结果", &sample_lines[0], 1);
                }
                else if (strcmp(boat, "B02") == 0)
                {
                    gui_show_result("按渔船编号查询结果", &sample_lines[1], 1);
                }
                else
                {
                    gui_show_no_match();
                }
            }
            break;
        }
        case REC_QUERY_ID:
        {
            int id = gui_input_record_id();
            if (id == 1)
            {
                gui_show_result("按记录编号查询结果", &sample_lines[0], 1);
            }
            else if (id == 2)
            {
                gui_show_result("按记录编号查询结果", &sample_lines[1], 1);
            }
            else
            {
                gui_show_no_match();
            }
            break;
        }
        case REC_FILTER:
        {
            int type;
            char keyword[20];
            if (!gui_input_filter(&type, keyword, sizeof(keyword)))
            {
                gui_show_failure("筛选条件无效。");
            }
            else if (type == 1 && strcmp(keyword, "带鱼") == 0)
            {
                gui_show_result("按品种筛选结果", &sample_lines[0], 1);
            }
            else
            {
                gui_show_no_match();
            }
            break;
        }
        case REC_SORT:
            printf("\n排序显示（演示）：\n");
            gui_show_records(sample_lines, 2);
            break;
        case REC_MODIFY:
        {
            char boat[20], species[20], area[20], date[11];
            double weight, price;
            int id = gui_input_record_id();
            if (id <= 0)
            {
                gui_show_failure("记录编号无效。");
            }
            else if (gui_input_record(boat, sizeof(boat),
                                      species, sizeof(species),
                                      area, sizeof(area),
                                      &weight, &price,
                                      date, sizeof(date)))
            {
                gui_show_success("输入成功（演示界面，不修改文件）。");
            }
            else
            {
                gui_show_failure("输入无效。");
            }
            break;
        }
        case REC_DELETE:
        {
            int id = gui_input_record_id();
            if (id <= 0)
            {
                gui_show_failure("记录编号无效。");
            }
            else
            {
                gui_show_success("演示界面：删除操作由主程序处理。");
            }
            break;
        }
        default:
            break;
        }
    }
}

int main(void)
{
    int choice;
    gui_init_console();

    while (1)
    {
        gui_show_menu();
        choice = gui_read_menu_choice();
        if (choice < 0 || choice == MENU_EXIT)
        {
            break;
        }

        switch (choice)
        {
        case MENU_ADD:
        {
            char boat[20], species[20], area[20], date[11];
            double weight, price;
            if (gui_input_record(boat, sizeof(boat),
                                 species, sizeof(species),
                                 area, sizeof(area),
                                 &weight, &price,
                                 date, sizeof(date)))
            {
                gui_show_success("输入成功（演示界面，不写入文件）。");
            }
            else
            {
                gui_show_failure("输入无效。");
            }
            break;
        }
        case MENU_RECORD_MANAGE:
            run_record_menu();
            break;
        case MENU_STAT:
        {
            char boat[20];
            if (gui_input_boat(boat, sizeof(boat)))
            {
                if (strcmp(boat, "B01") == 0)
                {
                    gui_show_stats("记录数：1\n总重量：100.00\n总金额：2550.00\n平均单价：25.50");
                }
                else
                {
                    gui_show_no_match();
                }
            }
            break;
        }
        case MENU_SAVE:
        {
            char path[260];
            if (!gui_input_save_path(path, sizeof(path)))
            {
                gui_show_failure("未输入保存路径。");
            }
            else
            {
                printf("已取得保存路径：%s\n", path);
                gui_show_success("路径已返回主程序，实际保存由文件模块完成。");
            }
            break;
        }
        case MENU_IMPORT_CSV:
        {
            char path[260];
            if (!gui_input_csv_path(path, sizeof(path)))
            {
                gui_show_failure("未输入 CSV 路径。");
            }
            else
            {
                printf("已取得 CSV 路径：%s\n", path);
                gui_show_success("路径已返回主程序，实际导入由文件模块完成。");
            }
            break;
        }
        default:
            break;
        }
    }
    printf("已退出。\n");
    return 0;
}
