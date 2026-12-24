#include "storage.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
/*
 * CSV 格式：
 * data_id,boat_id,species,sea_area,weight,price,date
 * 1,B01,带鱼,东海,100.00,25.50,2026-12-20
 */
static const char *expected_header =
    "data_id,boat_id,species,sea_area,weight,price,date";
static const char *expected_header_cn =
    "数据编号,渔船编号,品种,海域,重量,单价,日期";
static void trim_whitespace(char *s)
{
    int i = 0;
    int j = 0;
    while (s[i] != '\0' && isspace((unsigned char)s[i]))
        i++;
    while (s[i] != '\0')
        s[j++] = s[i++];
    s[j] = '\0';
    while (j > 0 && isspace((unsigned char)s[j - 1]))
        s[--j] = '\0';
}
static int valid_date(const char *s)
{
    int year;
    int month;
    int day;
    int i;
    if (strlen(s) != 10)
        return 0;
    for (i = 0; i < 10; i++)
    {
        if (i == 4 || i == 7)
        {
            if (s[i] != '-')
                return 0;
        }
        else if (!isdigit((unsigned char)s[i]))
        {
            return 0;
        }
    }
    year = (s[0] - '0') * 1000 + (s[1] - '0') * 100 +
           (s[2] - '0') * 10 + (s[3] - '0');
    month = (s[5] - '0') * 10 + (s[6] - '0');
    day = (s[8] - '0') * 10 + (s[9] - '0');
    if (year < 1900 || year > 2100)
        return 0;
    if (month < 1 || month > 12)
        return 0;
    if (day < 1 || day > 31)
        return 0;
    return 1;
}
int storage_load(const char *path, CatchRecord *records, int *out_cnt, int *err_line)
{
    FILE *fp;
    char buf[512];
    int line_now = 2;
    if (out_cnt == NULL || err_line == NULL)
        return ERR_BAD_ARG;
    *out_cnt = 0;
    *err_line = 0;
    if (records == NULL)
        return ERR_BAD_ARG;
    if (path == NULL)
        path = STORAGE_FILE;
    fp = fopen(path, "r");
    if (fp == NULL)
        return STORAGE_OK;
    if (fgets(buf, sizeof(buf), fp) == NULL)
    {
        int read_error = ferror(fp);
        fclose(fp);
        *err_line = 1;
        return read_error ? ERR_READ : ERR_HEADER_MISMATCH;
    }
    if (strchr(buf, '\n') == NULL && !feof(fp))
    {
        fclose(fp);
        *err_line = 1;
        return ERR_HEADER_MISMATCH;
    }
    trim_whitespace(buf);
    if (strcmp(buf, expected_header) != 0 &&
        strcmp(buf, expected_header_cn) != 0)
    {
        fclose(fp);
        *err_line = 1;
        return ERR_HEADER_MISMATCH;
    }
    while (fgets(buf, sizeof(buf), fp) != NULL)
    {
        int data_id;
        char boat_id[32];
        char species[32];
        char sea_area[32];
        double weight;
        double price;
        char date[11];
        char extra;
        int fields;
        if (strchr(buf, '\n') == NULL && !feof(fp))
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }
        trim_whitespace(buf);
        if (buf[0] == '\0')
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }
        if (*out_cnt >= MAX_RECORD)
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_TOO_MANY;
        }
        fields = sscanf(buf, "%d,%31[^,],%31[^,],%31[^,],%lf,%lf,%10[^,] %c",
                        &data_id, boat_id, species, sea_area,
                        &weight, &price, date, &extra);
        trim_whitespace(boat_id);
        trim_whitespace(species);
        trim_whitespace(sea_area);
        trim_whitespace(date);
        if (fields != COL_COUNT ||
            boat_id[0] == '\0' ||
            species[0] == '\0' ||
            sea_area[0] == '\0' ||
            !valid_date(date))
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }
        records[*out_cnt].data_id = data_id;
        strcpy(records[*out_cnt].boat_id, boat_id);
        strcpy(records[*out_cnt].species, species);
        strcpy(records[*out_cnt].sea_area, sea_area);
        records[*out_cnt].weight = weight;
        records[*out_cnt].price = price;
        strcpy(records[*out_cnt].date, date);
        (*out_cnt)++;
        line_now++;
    }
    if (ferror(fp))
    {
        *err_line = line_now;
        fclose(fp);
        return ERR_READ;
    }
    fclose(fp);
    return STORAGE_OK;
}
int storage_save(const char *path, const CatchRecord *records, int cnt)
{
    FILE *fp;
    char tmp_path[1024];
    int written;
    if (records == NULL || cnt < 0)
        return ERR_BAD_ARG;
    if (cnt > MAX_RECORD)
        return ERR_TOO_MANY;
    if (path == NULL)
        path = STORAGE_FILE;
    written = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    if (written < 0 || (size_t)written >= sizeof(tmp_path))
        return ERR_OPEN_SAVE;
    fp = fopen(tmp_path, "w");
    if (fp == NULL)
        return ERR_OPEN_SAVE;
    if (fprintf(fp, "%s\n", expected_header) < 0)
    {
        fclose(fp);
        remove(tmp_path);
        return ERR_WRITE;
    }
    for (int i = 0; i < cnt; i++)
    {
        if (fprintf(fp, "%d,%s,%s,%s,%.2f,%.2f,%s\n",
                    records[i].data_id,
                    records[i].boat_id,
                    records[i].species,
                    records[i].sea_area,
                    records[i].weight,
                    records[i].price,
                    records[i].date) < 0)
        {
            fclose(fp);
            remove(tmp_path);
            return ERR_WRITE;
        }
    }
    if (fflush(fp) != 0)
    {
        fclose(fp);
        remove(tmp_path);
        return ERR_WRITE;
    }
    if (fclose(fp) != 0)
    {
        remove(tmp_path);
        return ERR_WRITE;
    }
    remove(path);
    if (rename(tmp_path, path) != 0)
    {
        remove(tmp_path);
        return ERR_WRITE;
    }
    return STORAGE_OK;
}