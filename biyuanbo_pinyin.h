#ifndef BIYUANBO_PINYIN_H
#define BIYUANBO_PINYIN_H

/* 二进制词典中的定长记录：全部字段为小端 uint32 */
typedef struct _pinyin_rec {
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
} pinyin_rec;

typedef struct _pinyin_db {
    unsigned char *data;
    size_t size;
    const char *pool;
    uint32_t pool_size;
    const pinyin_rec *words;
    const pinyin_rec *chars;
    const pinyin_rec *surnames;
    const pinyin_rec *custom;
    const pinyin_rec *poly_chars;
    const pinyin_rec *poly_rules;
    const pinyin_rec *s2t;
    const pinyin_rec *t2s;
    uint32_t n_words;
    uint32_t n_chars;
    uint32_t n_surnames;
    uint32_t n_custom;
    uint32_t n_poly_chars;
    uint32_t n_poly_rules;
    uint32_t n_s2t;
    uint32_t n_t2s;
    uint32_t max_word_bytes;
    uint32_t max_custom_bytes;
    int loaded;
    int owned;          /* 1: data 由 malloc 分配；0: 指向内嵌只读数组 */
    char *path;
} pinyin_db;

/* ISBN 二进制数据中的定长记录：全部字段为小端 uint32 */
typedef struct _isbn_rec {
    uint32_t a;
    uint32_t b;
    uint32_t c;
} isbn_rec;

typedef struct _isbn_group_rec {
    uint32_t ean_off;
    uint32_t ident_off;
    uint32_t name_en_off;
    uint32_t name_zh_off;
    uint32_t rule_start;
    uint32_t rule_count;
} isbn_group_rec;

typedef struct _isbn_db {
    unsigned char *data;
    size_t size;
    const char *pool;
    uint32_t pool_size;
    const isbn_group_rec *groups;
    const isbn_rec *rules;
    uint32_t n_groups;
    uint32_t n_rules;
    uint32_t n_names;
    uint32_t group_count;
    uint32_t valid_isbn_count;
    uint32_t max_rule_len;
    int loaded;
    int owned;
    char *path;
} isbn_db;

void biyuanbo_pinyin_minit(void);
void biyuanbo_pinyin_mshutdown(void);
void biyuanbo_pinyin_minfo(void);

#endif /* BIYUANBO_PINYIN_H */
