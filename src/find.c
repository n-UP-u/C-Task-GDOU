#include "find.h"
#include "calculate.h"

#include <ctype.h>
#include <string.h>

//判断text，keyword去掉空白后是否完全相同
//只读俩个字符串

static int text_equals_trimmed(const char *text, const char *keyword){
    const char *text_begin=text;
    const char *text_end;
    const char *key_begin=keyword;
    const char *key_end;
    //跳空白
    while (*txet_begin != '\0' && isspace((unsigned char)*txet_begin)){
        text_begin++;
    }
    while (*key_begin != '\0' && isspace((unsigned char)*key_begin)){
        key_begin++;
    }
    text_end=text_begin+strlen(text_begin)
    key_end=key_begin+strlen(key_begin)

    while (text_begin<txet_end && isspace((unsigned char)*txet_begin[-1])){
        txet_end--;
        
    }
    while (key_begin<key_end && isspace((unsigned char)*key_begin[-1])){
        key_end--;
        
    }
    if (text_end-txet_begin != key_end-key_begin){
        return 0;
    }
    return memcmp(text_begin,key_begin,(size_t)(text_end-text_begin)) ==0;
}

//检查字符串是否为空，空=1，非空=0
//isspace非空=1
static int keyword_is_blank(const char *keyword){
    while (*keyword!='\0'){
        if (isspace((unsigned char)*keyword)==0){
            return 0;
        }
    }   keyword++;;
}   return 1;




//======================================//

FindResult find_by_id(const CatchRecord records[], int count, int id,
                      const CatchRecord **out_record)
{
    int i;

    if (out_record == NULL) {
        return FIND_ERR_INVALID;
    }
    *out_record = NULL;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0)) {
        return FIND_ERR_INVALID;
    }
    for (i = 0; i < count; i++) {
        if (records[i].id == id) {
            *out_record = &records[i];
            return FIND_OK;
        }
    }
    return FIND_ERR_NOT_FOUND;
}

FindResult find_filter(const CatchRecord records[], int count, FindField field,
                       const char *keyword, const CatchRecord *matches[],
                       int capacity, int *out_match_count)
{
    int i;
    int found = 0;

    if (out_match_count == NULL) {
        return FIND_ERR_INVALID;
    }
    *out_match_count = 0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0)) {
        return FIND_ERR_INVALID;
    }
    if (field != FIND_FIELD_SPECIES && field != FIND_FIELD_SEA_AREA) {
        return FIND_ERR_INVALID;
    }
    if (keyword == NULL || keyword_is_blank(keyword) != 0) {
        return FIND_ERR_INVALID;
    }
    if (capacity < 0 || (matches == NULL && capacity > 0)) {
        return FIND_ERR_INVALID;
    }
    for (i = 0; i < count; i++) {
        const char *text = field == FIND_FIELD_SPECIES
                               ? records[i].species
                               : records[i].sea_area;
        if (text_equals_trimmed(text, keyword) == 0) {
            continue;
        }
        if (found >= capacity) {
            *out_match_count = 0;
            return FIND_ERR_CAPACITY;
        }
        matches[found] = &records[i];
        found++;
    }
    *out_match_count = found;
    if (found == 0) {
        return FIND_ERR_NO_MATCH;
    }
    return FIND_OK;
}

/* 返回非 0 表示 left 应排在 right 前面：货值大者在前，相同按 id 小者在前。 */
static int comes_before(const CatchRecord *left, const CatchRecord *right)
{
    double left_value = 0.0;
    double right_value = 0.0;

    if (calculate_value(left, &left_value) != CALC_OK
            || calculate_value(right, &right_value) != CALC_OK) {
        return 0;
    }
    if (left_value > right_value) {
        return 1;
    }
    if (left_value < right_value) {
        return 0;
    }
    return left->id < right->id;
}

FindResult find_sort_by_value(const CatchRecord records[], int count,
                              const CatchRecord *sorted[],
                              int capacity, int *out_sorted_count)
{
    int i;
    int j;
    int best;
    const CatchRecord *temp;

    if (out_sorted_count == NULL) {
        return FIND_ERR_INVALID;
    }
    *out_sorted_count = 0;
    if (count < 0 || count > MAX_RECORDS || (records == NULL && count > 0)) {
        return FIND_ERR_INVALID;
    }
    if (capacity < 0 || (sorted == NULL && count > 0)) {
        return FIND_ERR_INVALID;
    }
    if (capacity < count) {
        return FIND_ERR_CAPACITY;
    }
    for (i = 0; i < count; i++) {
        sorted[i] = &records[i];
    }
    for (i = 0; i < count - 1; i++) {
        best = i;
        for (j = i + 1; j < count; j++) {
            if (comes_before(sorted[j], sorted[best]) != 0) {
                best = j;
            }
        }
        if (best != i) {
            temp = sorted[i];
            sorted[i] = sorted[best];
            sorted[best] = temp;
        }
    }
    *out_sorted_count = count;
    return FIND_OK;
}


