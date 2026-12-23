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