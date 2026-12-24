#include "storage.h"
#include "config.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
/*
 * CSV 列顺序及中文对应：
 * data_id,boat_id,species,sea_area,weight,price,date
 * 数据编号,渔船编号,品种,海域,重量(吨),单价(元/吨),捕捞日期
 * 例如：1,B01,带鱼,东海,100.00,25.50,2026-12-20
 */
static const char *expected_header =
    "data_id,boat_id,species,sea_area,weight,price,date";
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
int storage_load(const char *path, CatchRecord *records, int *out_cnt, int *err_line)
{
    FILE *fp;
    char default_path[RUNTIME_PATH_MAX];
    char buf[512];
    int line_now = 2;
    if (out_cnt == NULL || err_line == NULL)
        return ERR_BAD_ARG;
    *out_cnt = 0;
    *err_line = 0;
    if (records == NULL)
        return ERR_BAD_ARG;
    if (path == NULL)
    {
        if (!runtime_data_path(STORAGE_FILE, default_path, sizeof(default_path)))
            return ERR_READ;
        path = default_path;
    }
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
    if (strcmp(buf, expected_header) != 0)
    {
        fclose(fp);
        *err_line = 1;
        return ERR_HEADER_MISMATCH;
    }
    while (fgets(buf, sizeof(buf), fp) != NULL)
    {
        int data_id;
        char boat_id[MAX_ID_LEN];
        char species[MAX_SPECIES_LEN];
        char area[MAX_AREA_LEN];
        double weight;
        double price;
        char date[MAX_DATE_LEN];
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
        fields = sscanf(buf, "%d,%19[^,],%19[^,],%49[^,],%lf,%lf,%10[^,] %c",
                        &data_id, boat_id, species, area,
                        &weight, &price, date, &extra);
        trim_whitespace(boat_id);
        trim_whitespace(species);
        trim_whitespace(area);
        trim_whitespace(date);
        if (fields != COL_COUNT || data_id <= 0)
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }
        records[*out_cnt].id = data_id;
        strcpy(records[*out_cnt].vessel_id, boat_id);
        strcpy(records[*out_cnt].species, species);
        strcpy(records[*out_cnt].sea_area, area);
        records[*out_cnt].weight_kg = weight;
        records[*out_cnt].unit_price = price;
        strcpy(records[*out_cnt].catch_date, date);
        if (record_validate(&records[*out_cnt]) != RESULT_OK)
        {
            *err_line = line_now;
            fclose(fp);
            return ERR_COL_COUNT;
        }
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
    char default_path[RUNTIME_PATH_MAX];
    char tmp_path[RUNTIME_PATH_MAX + 8];
    int written;
    if (records == NULL || cnt < 0)
        return ERR_BAD_ARG;
    if (cnt > MAX_RECORD)
        return ERR_TOO_MANY;
    if (path == NULL)
    {
        if (!runtime_data_path(STORAGE_FILE, default_path, sizeof(default_path)))
            return ERR_OPEN_SAVE;
        path = default_path;
    }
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
                    records[i].id,
                    records[i].vessel_id,
                    records[i].species,
                    records[i].sea_area,
                    records[i].weight_kg,
                    records[i].unit_price,
                    records[i].catch_date) < 0)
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
