/*
 * biyuanbo_pinyin.c - biyuanbo 扩展的拼音/简繁与 ISBN 纯 C 实现
 *
 * 融合上游词典与规则（MIT）：
 *   - overtrue/pinyin  : 词语/单字/姓氏词典、多音字与 permalink/abbr/heteronym
 *   - tekintian/pinyin : Unihan 大字库与多音字上下文规则、tkConvert/urlSlug
 *   - hanson/chinese   : 简体 <-> 繁体互转
 *   - nicebooks/isbn   : ISBN-10/13 校验、互转与注册组范围分段
 *
 * 词典以只读字节数组内嵌于 biyuanbo_pinyin_data.c / biyuanbo_isbn_data.c，
 * MINIT 时零 I/O 加载；可通过 INI（biyuanbo.pinyin_data_file /
 * biyuanbo.isbn_data_file）覆盖为外部二进制词典。
 *
 * Copyright (c) 2026  MIT License
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "php_ini.h"
#include "ext/standard/info.h"
#include "ext/spl/spl_exceptions.h"
#include "Zend/zend_exceptions.h"
#include "zend_smart_str.h"

#include "php_biyuanbo.h"
#include "biyuanbo_pinyin.h"
#include "biyuanbo_pinyin_data.h"
#include "biyuanbo_isbn_data.h"

#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

static pinyin_db PINYIN_DB = {0};
static isbn_db ISBN_DB = {0};

/* ========================================================================== */
/* 词典加载                                                                    */
/* ========================================================================== */

static uint32_t u32le(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const char *pool_str(const pinyin_db *db, uint32_t off)
{
    return (off < db->pool_size) ? (db->pool + off) : "";
}

static size_t pool_len(const pinyin_db *db, uint32_t off)
{
    const char *s = pool_str(db, off);
    const char *end = db->pool + db->pool_size;
    const char *p = s;
    while (p < end && *p != '\0') {
        p++;
    }
    return (size_t)(p - s);
}

static int pinyin_db_load_bytes(unsigned char *buf, size_t size, const char *path, int owned)
{
    pinyin_db db;
    size_t off;

    if (!buf || size < 64) {
        if (owned) free(buf);
        return FAILURE;
    }
    if (memcmp(buf, "PYDB", 4) != 0 || u32le(buf + 4) != 1 || u32le(buf + 8) != 64) {
        if (owned) free(buf);
        return FAILURE;
    }

    memset(&db, 0, sizeof(db));
    db.data = buf;
    db.size = size;
    db.n_words       = u32le(buf + 16);
    db.n_chars       = u32le(buf + 20);
    db.n_surnames    = u32le(buf + 24);
    db.n_custom      = u32le(buf + 28);
    db.n_poly_chars  = u32le(buf + 32);
    db.n_poly_rules  = u32le(buf + 36);
    db.n_s2t         = u32le(buf + 40);
    db.n_t2s         = u32le(buf + 44);
    db.pool_size     = u32le(buf + 48);
    db.max_word_bytes   = u32le(buf + 52);
    db.max_custom_bytes = u32le(buf + 56);

    off = 64;
#define TAKE_SECTION(field, count) \
    if (count > (db.size - off) / sizeof(pinyin_rec)) { if (owned) free(buf); return FAILURE; } \
    db.field = (const pinyin_rec *)(buf + off); \
    off += (size_t)(count) * sizeof(pinyin_rec);

    TAKE_SECTION(words,      db.n_words)
    TAKE_SECTION(chars,      db.n_chars)
    TAKE_SECTION(surnames,   db.n_surnames)
    TAKE_SECTION(custom,     db.n_custom)
    TAKE_SECTION(poly_chars, db.n_poly_chars)
    TAKE_SECTION(poly_rules, db.n_poly_rules)
    TAKE_SECTION(s2t,        db.n_s2t)
    TAKE_SECTION(t2s,        db.n_t2s)
#undef TAKE_SECTION

    if (db.pool_size > db.size - off) {
        if (owned) free(buf);
        return FAILURE;
    }
    db.pool = (const char *)(buf + off);
    db.loaded = 1;
    db.owned = owned;
    db.path = estrdup(owned && path ? path : "(embedded)");

    if (PINYIN_DB.owned && PINYIN_DB.data) {
        free(PINYIN_DB.data);
        efree(PINYIN_DB.path);
    }
    PINYIN_DB = db;
    return SUCCESS;
}

static int pinyin_db_load_file(const char *path)
{
    FILE *fp;
    long fsize;
    unsigned char *buf;

    if (!path || !*path) {
        return FAILURE;
    }
    fp = fopen(path, "rb");
    if (!fp) {
        return FAILURE;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) < 64) {
        fclose(fp);
        return FAILURE;
    }
    rewind(fp);
    buf = (unsigned char *)malloc((size_t)fsize);
    if (!buf) {
        fclose(fp);
        return FAILURE;
    }
    if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {
        free(buf);
        fclose(fp);
        return FAILURE;
    }
    fclose(fp);
    return pinyin_db_load_bytes(buf, (size_t)fsize, path, 1);
}

static int pinyin_db_init(void)
{
    const char *ini_path;

    if (PINYIN_DB.loaded) {
        return SUCCESS;
    }

    /* 默认使用编译内嵌词典，零外部文件依赖；INI 可指定外部词典覆盖 */
    ini_path = INI_STR("biyuanbo.pinyin_data_file");
    if (ini_path && *ini_path && pinyin_db_load_file(ini_path) == SUCCESS) {
        return SUCCESS;
    }
    return pinyin_db_load_bytes((unsigned char *)biyuanbo_pinyin_data_bin,
                                BIYUANBO_PINYIN_DATA_LEN, "(embedded)", 0);
}

static int ensure_db(void)
{
    if (PINYIN_DB.loaded || pinyin_db_init() == SUCCESS) {
        return SUCCESS;
    }
    zend_throw_exception_ex(spl_ce_RuntimeException, 0,
        "biyuanbo: failed to load embedded pinyin dictionary; check biyuanbo.pinyin_data_file in php.ini");
    return FAILURE;
}

/* ========================================================================== */
/* ISBN 范围库加载（PYIS v1 / isbn_data.bin）                                   */
/* ========================================================================== */

static const char *isbn_pool_str(const isbn_db *db, uint32_t off)
{
    return (off < db->pool_size) ? (db->pool + off) : "";
}

static int isbn_db_load_bytes(unsigned char *buf, size_t size, const char *path, int owned)
{
    isbn_db db;
    size_t off;

    if (!buf || size < 64) {
        if (owned) free(buf);
        return FAILURE;
    }
    if (memcmp(buf, "ISBN", 4) != 0 || u32le(buf + 4) != 1 || u32le(buf + 8) != 64) {
        if (owned) free(buf);
        return FAILURE;
    }

    memset(&db, 0, sizeof(db));
    db.data = buf;
    db.size = size;
    db.n_groups          = u32le(buf + 16);
    db.n_rules           = u32le(buf + 20);
    db.n_names           = u32le(buf + 24);
    db.pool_size         = u32le(buf + 28);
    db.group_count       = u32le(buf + 32);
    db.valid_isbn_count  = u32le(buf + 36);
    db.max_rule_len      = u32le(buf + 40);

    off = 64;
    if (db.n_groups > (db.size - off) / sizeof(isbn_group_rec)) {
        if (owned) free(buf);
        return FAILURE;
    }
    db.groups = (const isbn_group_rec *)(buf + off);
    off += (size_t)db.n_groups * sizeof(isbn_group_rec);

    if (db.n_rules > (db.size - off) / sizeof(isbn_rec)) {
        if (owned) free(buf);
        return FAILURE;
    }
    db.rules = (const isbn_rec *)(buf + off);
    off += (size_t)db.n_rules * sizeof(isbn_rec);

    if (db.pool_size > db.size - off) {
        if (owned) free(buf);
        return FAILURE;
    }
    db.pool = (const char *)(buf + off);
    db.loaded = 1;
    db.owned = owned;
    db.path = estrdup(owned && path ? path : "(embedded)");

    if (ISBN_DB.owned && ISBN_DB.data) {
        free(ISBN_DB.data);
        efree(ISBN_DB.path);
    }
    ISBN_DB = db;
    return SUCCESS;
}

static int isbn_db_load_file(const char *path)
{
    FILE *fp;
    long fsize;
    unsigned char *buf;

    if (!path || !*path) {
        return FAILURE;
    }
    fp = fopen(path, "rb");
    if (!fp) {
        return FAILURE;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) < 64) {
        fclose(fp);
        return FAILURE;
    }
    rewind(fp);
    buf = (unsigned char *)malloc((size_t)fsize);
    if (!buf) {
        fclose(fp);
        return FAILURE;
    }
    if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {
        free(buf);
        fclose(fp);
        return FAILURE;
    }
    fclose(fp);
    return isbn_db_load_bytes(buf, (size_t)fsize, path, 1);
}

static int isbn_db_init(void)
{
    const char *ini_path;

    if (ISBN_DB.loaded) {
        return SUCCESS;
    }
    ini_path = INI_STR("biyuanbo.isbn_data_file");
    if (ini_path && *ini_path && isbn_db_load_file(ini_path) == SUCCESS) {
        return SUCCESS;
    }
    return isbn_db_load_bytes((unsigned char *)biyuanbo_isbn_data_bin,
                              BIYUANBO_ISBN_DATA_LEN, "(embedded)", 0);
}

static int ensure_isbn_db(void)
{
    if (ISBN_DB.loaded || isbn_db_init() == SUCCESS) {
        return SUCCESS;
    }
    zend_throw_exception_ex(spl_ce_RuntimeException, 0,
        "biyuanbo: failed to load embedded ISBN data; check biyuanbo.isbn_data_file in php.ini");
    return FAILURE;
}

/* ========================================================================== */
/* 基础查询：字节比较、二分查找、UTF-8 解码                                     */
/* ========================================================================== */

static int cmp_bytes(const char *a, size_t alen, const char *b, size_t blen)
{
    size_t m = alen < blen ? alen : blen;
    int c = m ? memcmp(a, b, m) : 0;
    if (c != 0) {
        return c;
    }
    return (alen > blen) - (alen < blen);
}

/* 按键查找（chars / s2t / t2s / poly_chars 均为按键升序） */
static const pinyin_rec *find_by_key(const pinyin_db *db, const pinyin_rec *arr,
                                     uint32_t n, const char *key, uint32_t klen, int packed_c)
{
    uint32_t lo = 0, hi = n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        const pinyin_rec *r = arr + mid;
        uint32_t rlen = packed_c ? (r->c & 0xffffU) : r->c;
        int c = cmp_bytes(pool_str(db, r->a), rlen, key, klen);
        if (c < 0) {
            lo = mid + 1;
        } else if (c > 0) {
            hi = mid;
        } else {
            return r;
        }
    }
    return NULL;
}

/* words / custom 按 (key_len, key) 升序；先定位长度桶，再按键二分 */
static void len_bucket(const pinyin_rec *arr, uint32_t n, uint32_t klen,
                       uint32_t *lo_out, uint32_t *hi_out)
{
    uint32_t lo = 0, hi = n, first = n, last = n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (arr[mid].c < klen) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    first = lo;
    hi = n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (arr[mid].c <= klen) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    last = lo;
    *lo_out = first;
    *hi_out = last;
}

static const pinyin_rec *find_in_bucket(const pinyin_db *db, const pinyin_rec *arr,
                                        uint32_t lo, uint32_t hi, const char *key, uint32_t klen)
{
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        int c = memcmp(pool_str(db, arr[mid].a), key, klen);
        if (c < 0) {
            lo = mid + 1;
        } else if (c > 0) {
            hi = mid;
        } else {
            return arr + mid;
        }
    }
    return NULL;
}

typedef struct {
    uint32_t cp;
    uint32_t off;   /* 原始字节偏移 */
    uint32_t len;   /* 原始字节长度 */
} pinyin_cp;

static size_t utf8_decode(const char *s, size_t len, pinyin_cp **out)
{
    pinyin_cp *cps = (pinyin_cp *)emalloc((len + 1) * sizeof(pinyin_cp));
    size_t n = 0, i = 0;
    const unsigned char *u = (const unsigned char *)s;

    while (i < len) {
        uint32_t cp = 0xFFFD;
        uint32_t clen = 1;
        unsigned char c = u[i];

        if (c < 0x80) {
            cp = c;
            clen = 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < len && (u[i + 1] & 0xC0) == 0x80) {
            cp = ((uint32_t)(c & 0x1F) << 6) | (u[i + 1] & 0x3F);
            clen = 2;
            if (cp < 0x80) { cp = 0xFFFD; clen = 1; }
        } else if ((c & 0xF0) == 0xE0 && i + 2 < len &&
                   (u[i + 1] & 0xC0) == 0x80 && (u[i + 2] & 0xC0) == 0x80) {
            cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(u[i + 1] & 0x3F) << 6) | (u[i + 2] & 0x3F);
            clen = 3;
            if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) { cp = 0xFFFD; clen = 1; }
        } else if ((c & 0xF8) == 0xF0 && i + 3 < len &&
                   (u[i + 1] & 0xC0) == 0x80 && (u[i + 2] & 0xC0) == 0x80 && (u[i + 3] & 0xC0) == 0x80) {
            cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(u[i + 1] & 0x3F) << 12) |
                 ((uint32_t)(u[i + 2] & 0x3F) << 6) | (u[i + 3] & 0x3F);
            clen = 4;
            if (cp < 0x10000 || cp > 0x10FFFF) { cp = 0xFFFD; clen = 1; }
        }
        cps[n].cp = cp;
        cps[n].off = (uint32_t)i;
        cps[n].len = clen;
        n++;
        i += clen;
    }
    *out = cps;
    return n;
}

static int is_han_cp(uint32_t cp)
{
    return cp == 0x3007 ||
           (cp >= 0x2E80 && cp <= 0x2FFF) ||
           (cp >= 0x3100 && cp <= 0x312F) ||
           (cp >= 0x31A0 && cp <= 0x31EF) ||
           (cp >= 0x3400 && cp <= 0x4DBF) ||
           (cp >= 0x4E00 && cp <= 0x9FFF) ||
           (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0x20000 && cp <= 0x2A6DF) ||
           (cp >= 0x2A700 && cp <= 0x2B73F) ||
           (cp >= 0x2B740 && cp <= 0x2B81F) ||
           (cp >= 0x2B820 && cp <= 0x2CEAF) ||
           (cp >= 0x2CEB0 && cp <= 0x2EBEF) ||
           (cp >= 0x30000 && cp <= 0x3134F) ||
           (cp >= 0x31350 && cp <= 0x323AF) ||
           (cp >= 0x2F800 && cp <= 0x2FA1F);
}

static int is_hanson_chinese_cp(uint32_t cp)
{
    return cp >= 0x4E00 && cp <= 0x9FA5;
}

/* ========================================================================== */
/* 声调风格转换                                                                */
/* ========================================================================== */

typedef struct {
    uint32_t cp;
    const char *base;
    uint8_t base_len;
    uint8_t tone;
} tone_map_entry;

static const tone_map_entry TONE_MAP[] = {
    {0x0251, "a", 1, 5}, {0x00FC, "v", 1, 5},
    {0x0101, "a", 1, 1}, {0x0113, "e", 1, 1}, {0x012B, "i", 1, 1},
    {0x014D, "o", 1, 1}, {0x016B, "u", 1, 1}, {0x01D6, "v", 1, 1},
    {0x00E1, "a", 1, 2}, {0x00E9, "e", 1, 2}, {0x00ED, "i", 1, 2},
    {0x00F3, "o", 1, 2}, {0x00FA, "u", 1, 2}, {0x01D8, "v", 1, 2},
    {0x01CE, "a", 1, 3}, {0x011B, "e", 1, 3}, {0x01D0, "i", 1, 3},
    {0x01D2, "o", 1, 3}, {0x01D4, "u", 1, 3}, {0x01DA, "v", 1, 3},
    {0x00E0, "a", 1, 4}, {0x00E8, "e", 1, 4}, {0x00EC, "i", 1, 4},
    {0x00F2, "o", 1, 4}, {0x00F9, "u", 1, 4}, {0x01DC, "v", 1, 4},
};

#define TONE_MAP_N (sizeof(TONE_MAP) / sizeof(TONE_MAP[0]))

static const tone_map_entry *find_tone(uint32_t cp)
{
    size_t i;
    for (i = 0; i < TONE_MAP_N; i++) {
        if (TONE_MAP[i].cp == cp) {
            return &TONE_MAP[i];
        }
    }
    return NULL;
}

/* style: 0=symbol, 1=none, 2=number; yu_to: 0='v', 1='u', 2='yu' */
static void append_formatted_token(smart_str *out, const char *s, size_t len,
                                   int style, int yu_to)
{
    pinyin_cp *cps = NULL;
    size_t n = utf8_decode(s, len, &cps);
    size_t i;
    int first_tone = 0;
    int has_mapped = 0;

    if (style == 0) {
        smart_str_appendl(out, s, len);
        efree(cps);
        return;
    }

    for (i = 0; i < n; i++) {
        const tone_map_entry *tm = find_tone(cps[i].cp);
        if (!tm) {
            smart_str_appendl(out, s + cps[i].off, cps[i].len);
            continue;
        }
        if (tm->base_len == 1 && tm->base[0] == 'v') {
            if (yu_to == 1) {
                smart_str_appendc(out, 'u');
            } else if (yu_to == 2) {
                smart_str_appendl(out, "yu", 2);
            } else {
                smart_str_appendc(out, 'v');
            }
        } else {
            smart_str_appendl(out, tm->base, tm->base_len);
        }
        has_mapped = 1;
        if (first_tone == 0 && tm->tone != 5) {
            first_tone = tm->tone;
        }
    }
    if (style == 2 && has_mapped) {
        smart_str_appendc(out, (char)('0' + (first_tone ? first_tone : 5)));
    }
    efree(cps);
}

/* ========================================================================== */
/* 运行时自定义映射与特殊字符映射                                               */
/* ========================================================================== */

static zend_string *custom_map_get(const char *key, size_t klen)
{
    zend_string *tmp;
    zval *zv;

    if (Z_TYPE(BIYUANBO_G(custom_map)) != IS_ARRAY ||
        zend_hash_num_elements(Z_ARRVAL(BIYUANBO_G(custom_map))) == 0) {
        return NULL;
    }
    tmp = zend_string_init(key, klen, 0);
    zv = zend_hash_find(Z_ARRVAL(BIYUANBO_G(custom_map)), tmp);
    zend_string_release(tmp);
    if (zv && Z_TYPE_P(zv) == IS_STRING) {
        return Z_STR_P(zv);
    }
    return NULL;
}

static zend_string *special_map_get(zval *map, const char *key, size_t klen)
{
    zend_string *tmp;
    zval *zv;
    if (!map || Z_TYPE_P(map) != IS_ARRAY) {
        return NULL;
    }
    tmp = zend_string_init(key, klen, 0);
    zv = zend_hash_find(Z_ARRVAL_P(map), tmp);
    zend_string_release(tmp);
    if (zv) {
        if (Z_TYPE_P(zv) == IS_STRING) {
            return Z_STR_P(zv);
        }
        if (Z_TYPE_P(zv) == IS_LONG) {
            return strpprintf(0, ZEND_LONG_FMT, Z_LVAL_P(zv));
        }
    }
    return NULL;
}

/* ========================================================================== */
/* 转换选项与核心算法                                                          */
/* ========================================================================== */

enum {
    MODE_SENTENCE = 0,
    MODE_FULL_SENTENCE,
    MODE_PHRASE,
    MODE_NAME,
    MODE_PASSPORT_NAME,
    MODE_CHARS,
    MODE_HETERONYM,
    MODE_PERMALINK,
    MODE_ABBR,
    MODE_TK_CONVERT
};

typedef struct {
    int mode;
    int tone_style;      /* 0 symbol, 1 none, 2 number */
    int yu_to;           /* 0 v, 1 u, 2 yu */
    int cleanup;         /* 1: overtrue 过滤非保留字符 */
    int keep_punctuation;
    int keep_alpha;
    int keep_number;
    int as_surname;
    int no_words;
    int only_hans;
    int heteronym;
    int heteronym_as_list;
    int preserve_english;
    int special_mode;    /* 0 keep, 1 delete, 2 replace */
    zval *special_map;
    zval *extra_custom;  /* 调用参数传入的临时多音字映射 */
    const char *separator;
    int script_convert;  /* 0 none, 1 to simplified, 2 to traditional */
    int return_string;   /* 1: 返回字符串而非数组 */
} pinyin_opts;

static void opts_init(pinyin_opts *o)
{
    memset(o, 0, sizeof(*o));
    o->tone_style = 0;
    o->yu_to = 0;
    o->cleanup = 1;
    o->keep_punctuation = 1;
    o->keep_alpha = 1;
    o->keep_number = 1;
    o->special_mode = 0;
    o->separator = " ";
}

/* 简繁互转：direction 1 = 转简体, 2 = 转繁体 */
static void convert_script(const char *in, size_t len, int direction, smart_str *out)
{
    pinyin_cp *cps = NULL;
    size_t n = utf8_decode(in, len, &cps);
    size_t i;
    const pinyin_db *db = &PINYIN_DB;

    for (i = 0; i < n; i++) {
        const pinyin_rec *r = NULL;
        if (cps[i].len == 3 && is_han_cp(cps[i].cp)) {
            r = find_by_key(db, direction == 1 ? db->t2s : db->s2t,
                            direction == 1 ? db->n_t2s : db->n_s2t,
                            in + cps[i].off, cps[i].len, 0);
        }
        if (r) {
            smart_str_appendl(out, pool_str(db, r->b), pool_len(db, r->b));
        } else {
            smart_str_appendl(out, in + cps[i].off, cps[i].len);
        }
    }
    efree(cps);
}

/* 在源串 src 的位置 cps[idx] 匹配 tekintian 多音字规则，返回带声调拼音或 NULL */
static const char *match_polyphone(const pinyin_db *db, const char *src,
                                   const pinyin_cp *cps, size_t n, size_t idx)
{
    char key[4];
    const pinyin_rec *pc;
    uint32_t r, t;

    if (cps[idx].len != 3) {
        return NULL;
    }
    /* 由码点构造 3 字节 UTF-8 查找 poly_chars */
    key[0] = (char)(0xE0 | ((cps[idx].cp >> 12) & 0x0F));
    key[1] = (char)(0x80 | ((cps[idx].cp >> 6) & 0x3F));
    key[2] = (char)(0x80 | (cps[idx].cp & 0x3F));
    pc = find_by_key(db, db->poly_chars, db->n_poly_chars, key, 3, 1);
    if (!pc) {
        return NULL;
    }

    for (r = 0; r < (pc->c >> 16); r++) {
        const pinyin_rec *rule = db->poly_rules + pc->b + r;
        int type = (int)((rule->c >> 8) & 0xFF);
        uint32_t ctx_len = rule->c & 0xFFU;
        const char *ctx = pool_str(db, rule->a);
        uint32_t ctx_cp = 0;
        const char *py = pool_str(db, rule->b);

        for (t = 0; t < ctx_len; ) {
            unsigned char ch = (unsigned char)ctx[t];
            if (ch < 0x80) { t += 1; }
            else if ((ch & 0xE0) == 0xC0) { t += 2; }
            else if ((ch & 0xF0) == 0xE0) { t += 3; }
            else { t += 4; }
            ctx_cp++;
        }
        if (ctx_cp == 0) {
            continue;
        }

        if (type == 1 || type == 2) {
            /* pre: 前一个汉字；post: 后一个汉字 */
            size_t j;
            int found = 0;
            if (type == 1 && idx == 0) {
                continue;
            }
            if (type == 1) {
                j = idx - 1;
                while (j > 0 && !is_han_cp(cps[j].cp)) {
                    j--;
                }
                if (j < n && is_han_cp(cps[j].cp)) {
                    found = 1;
                }
            } else {
                j = idx + 1;
                while (j < n && !is_han_cp(cps[j].cp)) {
                    j++;
                }
                if (j < n && is_han_cp(cps[j].cp)) {
                    found = 1;
                }
            }
            if (found && cps[j].len == ctx_len &&
                memcmp(src + cps[j].off, ctx, ctx_len) == 0) {
                return py;
            }
        } else if (type == 3 && ctx_cp <= n) {
            /* word: 包含目标字的完整词语（ctx 的所有汉字连续出现且覆盖 idx） */
            size_t start, end;
            for (start = (idx + 1 >= ctx_cp) ? idx + 1 - ctx_cp : 0;
                 start <= idx && start + ctx_cp <= n; start++) {
                end = start + ctx_cp;
                if (cps[end - 1].off + cps[end - 1].len - cps[start].off == ctx_len &&
                    memcmp(src + cps[start].off, ctx, ctx_len) == 0) {
                    return py;
                }
            }
        }
    }
    return NULL;
}

/* ========================================================================== */
/* 核心分词与拼音转换                                                          */
/* ========================================================================== */

static size_t utf8_char_count(const char *s, size_t len)
{
    size_t i = 0, n = 0;
    while (i < len) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { i += 1; }
        else if ((c & 0xE0) == 0xC0) { i += 2; }
        else if ((c & 0xF0) == 0xE0) { i += 3; }
        else { i += 4; }
        if (i > len) { i = len; }
        n++;
    }
    return n;
}

static const char *next_nul(const char *p, const char *end)
{
    while (p < end && *p != '\0') {
        p++;
    }
    return p;
}

/* overtrue 保留的非汉字字符判断 */
static int is_keep_nonhan(uint32_t cp, const pinyin_opts *o)
{
    if (cp < 0x80) {
        if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
            (cp >= '0' && cp <= '9') || cp == '_' || cp == '-') {
            return 1;
        }
        if (cp == ' ' || cp == '\t' || cp == '\r' || cp == '\n') {
            return 1;
        }
        return o->keep_punctuation ? 1 : 0;
    }
    /* 空白分隔符 \p{Z} 与组合附加符号 \p{M}（常用区间） */
    if (cp == 0x00A0 || (cp >= 0x2000 && cp <= 0x200B) || cp == 0x2028 || cp == 0x2029 ||
        cp == 0x3000 || cp == 0xFEFF ||
        (cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x20D0 && cp <= 0x20FF) || (cp >= 0xFE20 && cp <= 0xFE2F)) {
        return 1;
    }
    /* 中日韩标点 \p{P} */
    if ((cp >= 0x2001 && cp <= 0x206F) || (cp >= 0x3001 && cp <= 0x303F) ||
        (cp >= 0xFE10 && cp <= 0xFE4F) || (cp >= 0xFF01 && cp <= 0xFF65)) {
        return o->keep_punctuation ? 1 : 0;
    }
    return (!o->cleanup) ? 1 : 0;
}

static int contains_bytes(const char *hay, size_t hlen, const char *needle, size_t nlen)
{
    size_t i;
    if (nlen == 0 || nlen > hlen) {
        return 0;
    }
    for (i = 0; i <= hlen - nlen; i++) {
        if (hay[i] == needle[0] && memcmp(hay + i, needle, nlen) == 0) {
            return 1;
        }
    }
    return 0;
}

#define APPEND_TOKEN(buf, s, l) do { \
    smart_str_appendc((buf), '\t'); \
    smart_str_appendl((buf), (s), (l)); \
    smart_str_appendc((buf), '\t'); \
} while (0)

/* overtrue 风格：非汉字原样拼接，最终按空白切分，标点与相邻字符不被拆开 */
#define APPEND_RAW(buf, s, l) smart_str_appendl((buf), (s), (l))

static size_t split_ws_len(const char *p, size_t tlen, size_t i)
{
    unsigned char c = (unsigned char)p[i];
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f') {
        return 1;
    }
    /* U+00A0 (C2 A0) 与 U+3000 (E3 80 80) */
    if (c == 0xC2 && i + 1 < tlen && (unsigned char)p[i + 1] == 0xA0) {
        return 2;
    }
    if (c == 0xE3 && i + 2 < tlen && (unsigned char)p[i + 1] == 0x80 && (unsigned char)p[i + 2] == 0x80) {
        return 3;
    }
    return 0;
}

/* 把空格分隔的拼音串拆成独立音节并追加到 tokens */
static void append_syllables(smart_str *tokens, const char *val, size_t vlen)
{
    size_t i = 0;
    while (i < vlen) {
        size_t j = i;
        while (j < vlen && val[j] != ' ' && val[j] != '\t') {
            j++;
        }
        if (j > i) {
            APPEND_TOKEN(tokens, val + i, j - i);
        }
        i = j + 1;
    }
}

/* 从 HashTable 中查找最长匹配（custom_map 或 extra_custom） */
static zend_string *lookup_runtime_custom(zval *map, const char *src,
                                          const pinyin_cp *cps, size_t n, size_t idx,
                                          size_t *matched_cps)
{
    zend_string *found = NULL;
    size_t max_span = n - idx < 8 ? n - idx : 8;
    size_t span;

    if (!map || Z_TYPE_P(map) != IS_ARRAY) {
        return NULL;
    }
    for (span = max_span; span >= 1; span--) {
        size_t blen = cps[idx + span - 1].off + cps[idx + span - 1].len - cps[idx].off;
        zend_string *tmp = zend_string_init(src + cps[idx].off, blen, 0);
        zval *zv = zend_hash_find(Z_ARRVAL_P(map), tmp);
        zend_string_release(tmp);
        if (zv) {
            if (Z_TYPE_P(zv) == IS_STRING) {
                found = Z_STR_P(zv);
            } else if (Z_TYPE_P(zv) == IS_ARRAY) {
                zval *first = zend_hash_index_find(Z_ARRVAL_P(zv), 0);
                if (first && Z_TYPE_P(first) == IS_STRING) {
                    found = Z_STR_P(first);
                }
            }
            if (found) {
                *matched_cps = span;
                return found;
            }
        }
    }
    return NULL;
}

/* 在按 (长度, 字节序) 排序的词表中做最长匹配 */
static const pinyin_rec *lookup_word(const pinyin_db *db, const pinyin_rec *arr,
                                     uint32_t count, uint32_t max_bytes,
                                     const char *src, const pinyin_cp *cps, size_t n,
                                     size_t idx, size_t *matched_cps)
{
    size_t max_span = n - idx;
    size_t span;
    if (max_span > 14) {
        max_span = 14;
    }
    for (span = max_span; span >= 2; span--) {
        size_t blen, j;
        uint32_t lo, hi;
        const pinyin_rec *r;
        int all_han = 1;
        for (j = idx; j < idx + span; j++) {
            if (!is_han_cp(cps[j].cp)) {
                all_han = 0;
                break;
            }
        }
        if (!all_han) {
            continue;
        }
        blen = cps[idx + span - 1].off + cps[idx + span - 1].len - cps[idx].off;
        if (blen < 3 || blen > max_bytes || blen > 0xFFFFU) {
            continue;
        }
        len_bucket(arr, count, (uint32_t)blen, &lo, &hi);
        if (lo >= hi) {
            continue;
        }
        r = find_in_bucket(db, arr, lo, hi, src + cps[idx].off, (uint32_t)blen);
        if (r) {
            *matched_cps = span;
            return r;
        }
    }
    return NULL;
}

/* 姓氏前缀匹配（仅字符串开头，按长度降序） */
static const pinyin_rec *lookup_surname(const pinyin_db *db, const char *src,
                                        const pinyin_cp *cps, size_t n, size_t *matched_cps)
{
    uint32_t i;
    size_t total_bytes = cps[n - 1].off + cps[n - 1].len;
    for (i = 0; i < db->n_surnames; i++) {
        const pinyin_rec *r = db->surnames + i;
        uint32_t klen = r->c & 0xFFFFU;
        const char *key = pool_str(db, r->a);
        size_t cc;
        if (klen > total_bytes) {
            continue;
        }
        if (memcmp(src, key, klen) != 0) {
            continue;
        }
        cc = utf8_char_count(key, klen);
        if (cc > n) {
            continue;
        }
        *matched_cps = cc;
        return r;
    }
    return NULL;
}

/* 单字读音；返回第一个 NUL 结尾读音，*all_readings 可选 */
static const char *lookup_char(const pinyin_db *db, const char *key, uint32_t klen,
                               uint16_t *readings_count)
{
    const pinyin_rec *r = find_by_key(db, db->chars, db->n_chars, key, klen, 1);
    if (!r) {
        return NULL;
    }
    if (readings_count) {
        *readings_count = (uint16_t)((r->c >> 16) & 0xFFFFU);
    }
    return pool_str(db, r->b);
}

static void core_convert(const char *in, size_t in_len, const pinyin_opts *o, zval *rv)
{
    const pinyin_db *db = &PINYIN_DB;
    smart_str work = {0};
    smart_str tokens = {0};
    pinyin_cp *cps = NULL;
    size_t n, i = 0, wlen;
    const char *src;
    int is_tk = (o->mode == MODE_TK_CONVERT);

    if (o->script_convert != 0) {
        convert_script(in, in_len, o->script_convert, &work);
    } else {
        smart_str_appendl(&work, in, in_len);
    }
    if (work.s) {
        smart_str_0(&work);
    }
    src = work.s ? ZSTR_VAL(work.s) : "";
    wlen = work.s ? ZSTR_LEN(work.s) : 0;
    if (wlen == 0) {
        if (o->return_string) {
            ZVAL_EMPTY_STRING(rv);
        } else {
            array_init(rv);
        }
        smart_str_free(&work);
        return;
    }

    n = utf8_decode(src, wlen, &cps);

    while (i < n) {
        uint32_t cp = cps[i].cp;
        size_t clen = cps[i].len;
        size_t coff = cps[i].off;

        if (is_han_cp(cp)) {
            size_t matched = 0;
            const char *py = NULL;
            zend_string *custom_py = NULL;

            if (o->extra_custom) {
                custom_py = lookup_runtime_custom(o->extra_custom, src, cps, n, i, &matched);
            }
            if (!custom_py) {
                custom_py = custom_map_get(src + coff, clen);
                if (custom_py) {
                    matched = 1;
                }
            }
            if (custom_py) {
                append_syllables(&tokens, ZSTR_VAL(custom_py), ZSTR_LEN(custom_py));
                i += matched;
                continue;
            }

            /* 自定义多字词（tekintian）优先于通用词表 */
            if (!o->no_words) {
                size_t cspan = 0;
                const pinyin_rec *cw = NULL;
                const pinyin_rec *w = NULL;
                zend_string *long_custom = NULL;

                long_custom = lookup_runtime_custom(o->extra_custom, src, cps, n, i, &cspan);
                if (!long_custom) {
                    long_custom = lookup_runtime_custom(&BIYUANBO_G(custom_map), src, cps, n, i, &cspan);
                }
                if (long_custom) {
                    append_syllables(&tokens, ZSTR_VAL(long_custom), ZSTR_LEN(long_custom));
                    i += cspan;
                    continue;
                }
                cw = lookup_word(db, db->custom, db->n_custom, db->max_custom_bytes,
                                 src, cps, n, i, &matched);
                if (cw) {
                    append_syllables(&tokens, pool_str(db, cw->b), pool_len(db, cw->b));
                    i += matched;
                    continue;
                }
                w = lookup_word(db, db->words, db->n_words, db->max_word_bytes,
                                src, cps, n, i, &matched);
                if (w) {
                    append_syllables(&tokens, pool_str(db, w->b), pool_len(db, w->b));
                    i += matched;
                    continue;
                }
            }

            /* 姓氏（仅名字模式、首字） */
            if (o->as_surname && i == 0) {
                size_t sm = 0;
                const pinyin_rec *sr = lookup_surname(db, src, cps, n, &sm);
                if (sr) {
                    append_syllables(&tokens, pool_str(db, sr->b), pool_len(db, sr->b));
                    i += sm;
                    continue;
                }
            }

            /* 多音字上下文规则（tekintian） */
            py = match_polyphone(db, src, cps, n, i);
            if (!py) {
                py = lookup_char(db, src + coff, (uint32_t)clen, NULL);
            }
            if (py) {
                APPEND_TOKEN(&tokens, py, strlen(py));
            } else if (o->mode != MODE_CHARS) {
                /* 词典外汉字：sentence/fullSentence 保留原字，chars 模式跳过 */
                APPEND_TOKEN(&tokens, src + coff, clen);
            }
            i++;
            continue;
        }

        /* 非汉字处理 */
        if (o->only_hans || o->mode == MODE_CHARS) {
            i++;
            continue;
        }

        if (is_tk) {
            if (o->special_mode == 1) { /* delete */
                int allowed = (cp < 0x80) &&
                    ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
                     (cp >= '0' && cp <= '9') || cp == '_' || cp == '-' || cp == '+' || cp == '.');
                if (!allowed) {
                    i++;
                    continue;
                }
            } else if (o->special_mode == 2) { /* replace */
                zend_string *rep = special_map_get(o->special_map, src + coff, clen);
                if (rep) {
                    APPEND_TOKEN(&tokens, ZSTR_VAL(rep), ZSTR_LEN(rep));
                    i++;
                    continue;
                }
            }
            /* keep 或未命中的 replace：合并连续 ASCII 字母/数字为单个 token */
            if (cp < 0x80 && ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
                              (cp >= '0' && cp <= '9') || cp == '_' || cp == '-')) {
                size_t end = i + 1;
                while (end < n && cps[end].cp < 0x80 &&
                       ((cps[end].cp >= 'a' && cps[end].cp <= 'z') ||
                        (cps[end].cp >= 'A' && cps[end].cp <= 'Z') ||
                        (cps[end].cp >= '0' && cps[end].cp <= '9') ||
                        cps[end].cp == '_' || cps[end].cp == '-')) {
                    end++;
                }
                APPEND_TOKEN(&tokens, src + coff,
                             cps[end - 1].off + cps[end - 1].len - coff);
                i = end;
                continue;
            }
            APPEND_TOKEN(&tokens, src + coff, clen);
            i++;
            continue;
        }

        /* overtrue 风格：ASCII 单词/数字整体保护 */
        if (cp < 0x80 && ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
                          (cp >= '0' && cp <= '9') || cp == '_' || cp == '-')) {
            size_t end = i + 1;
            while (end < n && cps[end].cp < 0x80 &&
                   ((cps[end].cp >= 'a' && cps[end].cp <= 'z') ||
                    (cps[end].cp >= 'A' && cps[end].cp <= 'Z') ||
                    (cps[end].cp >= '0' && cps[end].cp <= '9') ||
                    cps[end].cp == '_' || cps[end].cp == '-')) {
                end++;
            }
            /* 与 overtrue 一致：在 ASCII 单词/数字段前置分隔符 \t */
            if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
                if (o->keep_alpha) {
                    smart_str_appendc(&tokens, '\t');
                    APPEND_RAW(&tokens, src + coff,
                               cps[end - 1].off + cps[end - 1].len - coff);
                }
            } else if (cp >= '0' && cp <= '9') {
                if (o->keep_number) {
                    smart_str_appendc(&tokens, '\t');
                    APPEND_RAW(&tokens, src + coff,
                               cps[end - 1].off + cps[end - 1].len - coff);
                }
            } else {
                smart_str_appendc(&tokens, '\t');
                APPEND_RAW(&tokens, src + coff,
                           cps[end - 1].off + cps[end - 1].len - coff);
            }
            i = end;
            continue;
        }
        if (is_keep_nonhan(cp, o)) {
            APPEND_RAW(&tokens, src + coff, clen);
        }
        i++;
    }

    efree(cps);

    if (!o->return_string) {
        array_init(rv);
    }

    /* 拆分 token 并做声调格式化 */
    if (tokens.s) {
        smart_str_0(&tokens);
    }
    {
        const char *p = tokens.s ? ZSTR_VAL(tokens.s) : "";
        size_t tlen = tokens.s ? ZSTR_LEN(tokens.s) : 0;
        size_t pos = 0;
        smart_str result_str = {0};
        int first = 1;

        while (pos < tlen) {
                    size_t end = pos;
            smart_str formatted = {0};
            size_t wsl = split_ws_len(p, tlen, pos);
            if (wsl > 0) {
                pos += wsl;
                continue;
            }
            while (end < tlen && split_ws_len(p, tlen, end) == 0) {
                end++;
            }
            if (end > pos) {
                if (o->mode == MODE_ABBR) {
                    const char *tok = p + pos;
                    size_t lt = end - pos;
                    size_t digits = 0, k;
                    for (k = 0; k < lt; k++) {
                        if (tok[k] >= '0' && tok[k] <= '9') { digits++; }
                    }
                    if (digits >= 2 ||
                        (o->preserve_english && contains_bytes(in, in_len, tok, lt))) {
                        smart_str_appendl(&formatted, tok, lt);
                    } else {
                        unsigned char c = (unsigned char)tok[0];
                        size_t first_len = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0 ? 2 : ((c & 0xF0) == 0xE0 ? 3 : 4));
                        if (first_len > lt) { first_len = lt; }
                        append_formatted_token(&formatted, tok, first_len, 1, o->yu_to);
                    }
                } else {
                    append_formatted_token(&formatted, p + pos, end - pos,
                                           o->tone_style, o->yu_to);
                }
                if (formatted.s) {
                    smart_str_0(&formatted);
                    if (o->return_string) {
                        if (!first) {
                            smart_str_appendl(&result_str, o->separator, strlen(o->separator));
                        }
                        smart_str_appendl(&result_str, ZSTR_VAL(formatted.s), ZSTR_LEN(formatted.s));
                    } else {
                        add_next_index_str(rv, formatted.s);
                        formatted.s = NULL; /* 所有权移交 zval */
                    }
                    first = 0;
                }
                smart_str_free(&formatted);
            }
            pos = end;
        }
        if (o->return_string) {
            zend_string *ret = NULL;
            if (result_str.s) {
                smart_str_0(&result_str);
                ret = result_str.s;
            } else {
                ret = zend_string_init("", 0, 0);
            }
            smart_str_free(&tokens);
            smart_str_free(&work);
            ZVAL_STR(rv, ret);
        }
    }

    smart_str_free(&tokens);
    smart_str_free(&work);
}

/* 多音字模式 */
static void core_heteronym(const char *in, size_t in_len, const pinyin_opts *o, zval *rv)
{
    const pinyin_db *db = &PINYIN_DB;
    pinyin_cp *cps = NULL;
    size_t n = utf8_decode(in, in_len, &cps);
    size_t i;

    array_init(rv);
    for (i = 0; i < n; i++) {
        uint16_t cnt = 0, k;
        const char *py;
        zval readings;
        const char *end;

        if (!is_han_cp(cps[i].cp)) {
            continue;
        }
        py = lookup_char(db, in + cps[i].off, cps[i].len, &cnt);
        if (!py || cnt == 0) {
            continue;
        }
        array_init(&readings);
        end = db->pool + db->pool_size;
        for (k = 0; k < cnt; k++) {
            size_t plen = (size_t)(next_nul(py, end) - py);
            smart_str formatted = {0};
            int dup = 0, j;
            append_formatted_token(&formatted, py, plen, o->tone_style, o->yu_to);
            if (formatted.s) {
                smart_str_0(&formatted);
                for (j = 0; j < zend_hash_num_elements(Z_ARRVAL(readings)); j++) {
                    zval *existing = zend_hash_index_find(Z_ARRVAL(readings), j);
                    if (existing && Z_TYPE_P(existing) == IS_STRING &&
                        ZSTR_LEN(Z_STR_P(existing)) == ZSTR_LEN(formatted.s) &&
                        memcmp(ZSTR_VAL(Z_STR_P(existing)), ZSTR_VAL(formatted.s), ZSTR_LEN(formatted.s)) == 0) {
                        dup = 1;
                        break;
                    }
                }
                if (!dup) {
                    add_next_index_str(&readings, formatted.s);
                    formatted.s = NULL;
                }
                smart_str_free(&formatted);
            }
            py += plen + 1;
            if (py > end) { break; }
        }
        if (o->heteronym_as_list) {
            zval item;
            array_init(&item);
            add_assoc_zval_ex(&item, in + cps[i].off, cps[i].len, &readings);
            add_next_index_zval(rv, &item);
        } else {
            zend_hash_str_update(Z_ARRVAL_P(rv), in + cps[i].off, cps[i].len, &readings);
        }
    }
    efree(cps);
}

/* 单字转换：返回 [汉字 => 常用音]，与 overtrue Pinyin::chars() 一致 */
static void core_chars(const char *in, size_t in_len, const pinyin_opts *o, zval *rv)
{
    const pinyin_db *db = &PINYIN_DB;
    pinyin_cp *cps = NULL;
    size_t n = utf8_decode(in, in_len, &cps);
    size_t i;

    array_init(rv);
    for (i = 0; i < n; i++) {
        const char *py;
        smart_str formatted = {0};
        if (!is_han_cp(cps[i].cp)) {
            continue;
        }
        py = lookup_char(db, in + cps[i].off, cps[i].len, NULL);
        if (!py) {
            continue;
        }
        append_formatted_token(&formatted, py, strlen(py), o->tone_style, o->yu_to);
        if (formatted.s) {
            zval zv;
            smart_str_0(&formatted);
            ZVAL_STR(&zv, formatted.s);
            zend_hash_str_update(Z_ARRVAL_P(rv), in + cps[i].off, cps[i].len, &zv);
        }
    }
    efree(cps);
}

/* ========================================================================== */
/* 选项解析                                                                    */
/* ========================================================================== */

static zval *arr_get(zval *arr, const char *key)
{
    if (!arr || Z_TYPE_P(arr) != IS_ARRAY) {
        return NULL;
    }
    return zend_hash_str_find(Z_ARRVAL_P(arr), key, strlen(key));
}

static int zval_truthy(zval *zv)
{
    return zv && (Z_TYPE_P(zv) == IS_TRUE ||
                  (Z_TYPE_P(zv) == IS_LONG && Z_LVAL_P(zv) != 0));
}

static int parse_tone_style_zval(zval *zv, int fallback)
{
    const char *s;
    size_t len;

    if (!zv) {
        return fallback;
    }
    if (Z_TYPE_P(zv) == IS_LONG) {
        long v = Z_LVAL_P(zv);
        return (v >= 0 && v <= 2) ? (int)v : fallback;
    }
    if (Z_TYPE_P(zv) == IS_OBJECT) {
        zval *prop = zend_read_property(Z_OBJCE_P(zv), Z_OBJ_P(zv), "value", sizeof("value") - 1, 1, NULL);
        if (prop && Z_TYPE_P(prop) == IS_STRING) {
            zv = prop;
        }
    }
    if (Z_TYPE_P(zv) != IS_STRING) {
        return fallback;
    }
    s = Z_STRVAL_P(zv);
    len = Z_STRLEN_P(zv);
    if (len == 6 && memcmp(s, "symbol", 6) == 0) { return 0; }
    if (len == 4 && memcmp(s, "none", 4) == 0) { return 1; }
    if (len == 6 && memcmp(s, "number", 6) == 0) { return 2; }
    return fallback;
}

static int parse_yu_to_zval(zval *zv, int fallback)
{
    if (!zv) {
        return fallback;
    }
    if (Z_TYPE_P(zv) == IS_LONG) {
        long v = Z_LVAL_P(zv);
        return (v >= 0 && v <= 2) ? (int)v : fallback;
    }
    if (Z_TYPE_P(zv) == IS_STRING) {
        if (Z_STRLEN_P(zv) == 1 && Z_STRVAL_P(zv)[0] == 'v') { return 0; }
        if (Z_STRLEN_P(zv) == 1 && Z_STRVAL_P(zv)[0] == 'u') { return 1; }
        if (Z_STRLEN_P(zv) == 2 && memcmp(Z_STRVAL_P(zv), "yu", 2) == 0) { return 2; }
    }
    return fallback;
}

static int parse_mode_str(const char *s, size_t len, int fallback)
{
    static const struct { const char *name; int mode; } modes[] = {
        {"sentence",           MODE_SENTENCE},
        {"full_sentence",      MODE_FULL_SENTENCE},
        {"fullSentence",       MODE_FULL_SENTENCE},
        {"phrase",             MODE_PHRASE},
        {"name",               MODE_NAME},
        {"passport_name",      MODE_PASSPORT_NAME},
        {"passportName",       MODE_PASSPORT_NAME},
        {"chars",              MODE_CHARS},
        {"heteronym",          MODE_HETERONYM},
        {"heteronym_as_list",  MODE_HETERONYM},
        {"heteronymAsList",    MODE_HETERONYM},
        {"permalink",          MODE_PERMALINK},
        {"abbr",               MODE_ABBR},
        {"name_abbr",          MODE_ABBR},
        {"nameAbbr",           MODE_ABBR},
        {"tk_convert",         MODE_TK_CONVERT},
        {"convert",            MODE_TK_CONVERT}
    };
    size_t i;
    for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        if (strlen(modes[i].name) == len && memcmp(modes[i].name, s, len) == 0) {
            return modes[i].mode;
        }
    }
    return fallback;
}

static void parse_special_char(zval *zv, pinyin_opts *o)
{
    if (!zv) {
        return;
    }
    if (Z_TYPE_P(zv) == IS_STRING) {
        if (Z_STRLEN_P(zv) == 4 && memcmp(Z_STRVAL_P(zv), "keep", 4) == 0) {
            o->special_mode = 0;
        } else if (Z_STRLEN_P(zv) == 6 && memcmp(Z_STRVAL_P(zv), "delete", 6) == 0) {
            o->special_mode = 1;
        } else if (Z_STRLEN_P(zv) == 7 && memcmp(Z_STRVAL_P(zv), "replace", 7) == 0) {
            o->special_mode = 2;
        }
    } else if (Z_TYPE_P(zv) == IS_ARRAY) {
        zval *mode = arr_get(zv, "mode");
        zval *map = arr_get(zv, "map");
        if (mode) {
            parse_special_char(mode, o);
        }
        if (map) {
            o->special_map = map;
            if (!mode) {
                o->special_mode = 2;
            }
        }
    }
}

static void apply_mode_defaults(pinyin_opts *o)
{
    switch (o->mode) {
        case MODE_FULL_SENTENCE:
            o->cleanup = 0;
            break;
        case MODE_PHRASE:
            o->keep_punctuation = 0;
            break;
        case MODE_NAME:
            o->as_surname = 1;
            break;
        case MODE_PASSPORT_NAME:
            o->as_surname = 1;
            o->yu_to = 2;
            o->tone_style = 1;
            break;
        case MODE_CHARS:
            o->only_hans = 1;
            o->no_words = 1;
            break;
        case MODE_HETERONYM:
            o->heteronym = 1;
            o->only_hans = 1;
            o->no_words = 1;
            break;
        case MODE_PERMALINK:
            o->keep_punctuation = 0;
            o->tone_style = 1;
            o->return_string = 1;
            o->separator = "-";
            break;
        case MODE_ABBR:
            o->keep_punctuation = 0;
            o->tone_style = 1;
            break;
        case MODE_TK_CONVERT:
            o->return_string = 1;
            o->tone_style = 1;
            o->cleanup = 0;
            o->special_mode = 1;
            o->separator = " ";
            break;
        default:
            break;
    }
}

static void apply_options_array(pinyin_opts *o, zval *opts)
{
    zval *zv;

    if (!opts || Z_TYPE_P(opts) != IS_ARRAY) {
        return;
    }
    if ((zv = arr_get(opts, "mode")) && Z_TYPE_P(zv) == IS_STRING) {
        const char *ms = Z_STRVAL_P(zv);
        size_t ml = Z_STRLEN_P(zv);
        if ((ml == 9 && memcmp(ms, "name_abbr", 9) == 0) ||
            (ml == 8 && memcmp(ms, "nameAbbr", 8) == 0)) {
            o->as_surname = 1;
        }
        if ((ml == 17 && memcmp(ms, "heteronym_as_list", 17) == 0) ||
            (ml == 15 && memcmp(ms, "heteronymAsList", 15) == 0)) {
            o->heteronym_as_list = 1;
        }
        o->mode = parse_mode_str(ms, ml, o->mode);
    }
    apply_mode_defaults(o);

    if ((zv = arr_get(opts, "toneStyle")) || (zv = arr_get(opts, "tone_style"))) {
        o->tone_style = parse_tone_style_zval(zv, o->tone_style);
    }
    if ((zv = arr_get(opts, "yuTo")) || (zv = arr_get(opts, "yu_to"))) {
        o->yu_to = parse_yu_to_zval(zv, o->yu_to);
    }
    if ((zv = arr_get(opts, "delimiter")) || (zv = arr_get(opts, "separator"))) {
        if (Z_TYPE_P(zv) == IS_STRING) {
            o->separator = Z_STRVAL_P(zv);
        }
    }
    if ((zv = arr_get(opts, "specialChar")) || (zv = arr_get(opts, "special_char"))) {
        parse_special_char(zv, o);
    }
    if ((zv = arr_get(opts, "polyphoneTempMap")) || (zv = arr_get(opts, "custom"))) {
        if (Z_TYPE_P(zv) == IS_ARRAY) {
            o->extra_custom = zv;
        }
    }
    if ((zv = arr_get(opts, "script")) || (zv = arr_get(opts, "convertScript"))) {
        if (Z_TYPE_P(zv) == IS_STRING &&
            Z_STRLEN_P(zv) == 10 && memcmp(Z_STRVAL_P(zv), "simplified", 10) == 0) {
            o->script_convert = 1;
        } else if (Z_TYPE_P(zv) == IS_STRING &&
                   Z_STRLEN_P(zv) == 11 && memcmp(Z_STRVAL_P(zv), "traditional", 11) == 0) {
            o->script_convert = 2;
        }
    }
    if ((zv = arr_get(opts, "preserveEnglishWords")) || (zv = arr_get(opts, "preserve_english"))) {
        o->preserve_english = zval_truthy(zv);
    }
    if ((zv = arr_get(opts, "returnString")) || (zv = arr_get(opts, "return_string"))) {
        o->return_string = zval_truthy(zv);
    }
    if ((zv = arr_get(opts, "heteronymAsList")) || (zv = arr_get(opts, "asList"))) {
        o->heteronym_as_list = zval_truthy(zv);
        if (o->heteronym_as_list) { o->heteronym = 1; }
    }
    if ((zv = arr_get(opts, "withTone")) || (zv = arr_get(opts, "with_tone"))) {
        o->tone_style = zval_truthy(zv) ? 0 : 1;
    }
    if ((zv = arr_get(opts, "surname")) || (zv = arr_get(opts, "asSurname"))) {
        o->as_surname = zval_truthy(zv);
    }
    if ((zv = arr_get(opts, "noWords")) || (zv = arr_get(opts, "no_words"))) {
        o->no_words = zval_truthy(zv);
    }
    if ((zv = arr_get(opts, "noPunctuation")) || (zv = arr_get(opts, "no_punctuation"))) {
        if (zval_truthy(zv)) { o->keep_punctuation = 0; }
    }
    if ((zv = arr_get(opts, "noAlpha")) || (zv = arr_get(opts, "no_alpha"))) {
        if (zval_truthy(zv)) { o->keep_alpha = 0; }
    }
    if ((zv = arr_get(opts, "noNumber")) || (zv = arr_get(opts, "no_number"))) {
        if (zval_truthy(zv)) { o->keep_number = 0; }
    }
    if ((zv = arr_get(opts, "noCleanup")) || (zv = arr_get(opts, "no_cleanup"))) {
        if (zval_truthy(zv)) { o->cleanup = 0; }
    }
    if ((zv = arr_get(opts, "onlyHans")) || (zv = arr_get(opts, "only_hans"))) {
        o->only_hans = zval_truthy(zv);
    }
    if ((zv = arr_get(opts, "noTone")) || (zv = arr_get(opts, "no_tone"))) {
        if (zval_truthy(zv)) { o->tone_style = 1; }
    }
    if ((zv = arr_get(opts, "useNumberTone"))) {
        if (zval_truthy(zv)) { o->tone_style = 2; }
    }
}

static void run_convert(INTERNAL_FUNCTION_PARAMETERS, const char *text, size_t text_len,
                        const pinyin_opts *o)
{
    if (ensure_db() == FAILURE) {
        RETURN_THROWS();
    }
    if (o->heteronym) {
        core_heteronym(text, text_len, o, return_value);
    } else if (o->mode == MODE_CHARS) {
        core_chars(text, text_len, o, return_value);
    } else {
        core_convert(text, text_len, o, return_value);
    }
}

/* ========================================================================== */
/* PHP 函数实现                                                                */
/* ========================================================================== */

PHP_FUNCTION(biyuanbo_pinyin_version)
{
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_STRING(PHP_BIYUANBO_VERSION);
}

PHP_FUNCTION(biyuanbo_pinyin_info)
{
    zval info;
    ZEND_PARSE_PARAMETERS_NONE();

    array_init(&info);
    add_assoc_string(&info, "version", PHP_BIYUANBO_VERSION);
    add_assoc_bool(&info, "loaded", PINYIN_DB.loaded);
    if (PINYIN_DB.loaded) {
        add_assoc_string(&info, "data_file", PINYIN_DB.path);
        add_assoc_long(&info, "words", PINYIN_DB.n_words);
        add_assoc_long(&info, "chars", PINYIN_DB.n_chars);
        add_assoc_long(&info, "surnames", PINYIN_DB.n_surnames);
        add_assoc_long(&info, "custom_words", PINYIN_DB.n_custom);
        add_assoc_long(&info, "polyphone_chars", PINYIN_DB.n_poly_chars);
        add_assoc_long(&info, "polyphone_rules", PINYIN_DB.n_poly_rules);
        add_assoc_long(&info, "simplified_to_traditional", PINYIN_DB.n_s2t);
        add_assoc_long(&info, "traditional_to_simplified", PINYIN_DB.n_t2s);
        add_assoc_long(&info, "data_size", (zend_long)PINYIN_DB.size);
    }
    RETURN_ZVAL(&info, 0, 0);
}

/* 通用便捷入口：sentence / fullSentence / phrase / name / passportName / chars */
static void simple_entry(INTERNAL_FUNCTION_PARAMETERS, int mode)
{
    zend_string *text;
    zval *tone = NULL;
    pinyin_opts o;
    opts_init(&o);
    o.mode = mode;
    apply_mode_defaults(&o);

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_ZVAL(tone)
    ZEND_PARSE_PARAMETERS_END();

    o.tone_style = parse_tone_style_zval(tone, o.tone_style);
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_sentence)       { simple_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, MODE_SENTENCE); }
PHP_FUNCTION(biyuanbo_pinyin_full_sentence)  { simple_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, MODE_FULL_SENTENCE); }
PHP_FUNCTION(biyuanbo_pinyin_phrase)         { simple_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, MODE_PHRASE); }
PHP_FUNCTION(biyuanbo_pinyin_name)           { simple_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, MODE_NAME); }
PHP_FUNCTION(biyuanbo_pinyin_passport_name)  { simple_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, MODE_PASSPORT_NAME); }
PHP_FUNCTION(biyuanbo_pinyin_chars)          { simple_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, MODE_CHARS); }

PHP_FUNCTION(biyuanbo_pinyin_heteronym)
{
    zend_string *text;
    zval *tone = NULL;
    zend_bool as_list = 0;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_HETERONYM;
    apply_mode_defaults(&o);

    ZEND_PARSE_PARAMETERS_START(1, 3)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_ZVAL(tone)
        Z_PARAM_BOOL(as_list)
    ZEND_PARSE_PARAMETERS_END();

    o.tone_style = parse_tone_style_zval(tone, o.tone_style);
    o.heteronym_as_list = (int)as_list;
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_heteronym_as_list)
{
    zend_string *text;
    zval *tone = NULL;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_HETERONYM;
    apply_mode_defaults(&o);

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_ZVAL(tone)
    ZEND_PARSE_PARAMETERS_END();

    o.tone_style = parse_tone_style_zval(tone, o.tone_style);
    o.heteronym_as_list = 1;
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_permalink)
{
    zend_string *text;
    zend_string *delimiter = NULL;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_PERMALINK;
    apply_mode_defaults(&o);

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR(delimiter)
    ZEND_PARSE_PARAMETERS_END();

    if (delimiter) {
        const char *d = ZSTR_VAL(delimiter);
        size_t dl = ZSTR_LEN(delimiter);
        if (!((dl == 1 && (d[0] == '_' || d[0] == '-' || d[0] == '.')) || dl == 0)) {
            zend_throw_exception_ex(spl_ce_InvalidArgumentException, 0,
                "Delimiter must be one of: '_', '-', '', '.'");
            RETURN_THROWS();
        }
        o.separator = ZSTR_VAL(delimiter);
    }
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_abbr)
{
    zend_string *text;
    zend_bool as_name = 0, preserve = 0;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_ABBR;
    apply_mode_defaults(&o);

    ZEND_PARSE_PARAMETERS_START(1, 3)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_BOOL(as_name)
        Z_PARAM_BOOL(preserve)
    ZEND_PARSE_PARAMETERS_END();

    o.as_surname = (int)as_name;
    o.preserve_english = (int)preserve;
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_name_abbr)
{
    zend_string *text;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_ABBR;
    apply_mode_defaults(&o);
    o.as_surname = 1;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(text)
    ZEND_PARSE_PARAMETERS_END();

    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_convert)
{
    zend_string *text;
    zval *options = NULL;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_SENTENCE;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_ARRAY(options)
    ZEND_PARSE_PARAMETERS_END();

    apply_options_array(&o, options);
    if (o.mode == MODE_PERMALINK) {
        const char *d = o.separator;
        size_t dl = strlen(d);
        if (!((dl == 1 && (d[0] == '_' || d[0] == '-' || d[0] == '.')) || dl == 0)) {
            zend_throw_exception_ex(spl_ce_InvalidArgumentException, 0,
                "Delimiter must be one of: '_', '-', '', '.'");
            RETURN_THROWS();
        }
    }
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

/* tekintian 风格：convert($text, $separator, $withTone, $specialChar) */
PHP_FUNCTION(biyuanbo_pinyin_tk_convert)
{
    zend_string *text;
    zend_string *separator = NULL;
    zend_bool with_tone = 0;
    zval *special = NULL;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_TK_CONVERT;
    apply_mode_defaults(&o);
    o.cleanup = 0;
    o.special_mode = 1; /* tekintian 默认 delete */

    ZEND_PARSE_PARAMETERS_START(1, 4)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR(separator)
        Z_PARAM_BOOL(with_tone)
        Z_PARAM_ZVAL(special)
    ZEND_PARSE_PARAMETERS_END();

    if (separator) {
        o.separator = ZSTR_VAL(separator);
    }
    o.tone_style = with_tone ? 0 : 1;
    parse_special_char(special, &o);
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

PHP_FUNCTION(biyuanbo_pinyin_url_slug)
{
    zend_string *text;
    zend_string *separator = NULL;
    pinyin_opts o;
    opts_init(&o);
    o.mode = MODE_TK_CONVERT;
    apply_mode_defaults(&o);
    o.separator = "-";
    o.special_mode = 1;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(text)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR(separator)
    ZEND_PARSE_PARAMETERS_END();

    if (separator) {
        o.separator = ZSTR_VAL(separator);
    }
    run_convert(INTERNAL_FUNCTION_PARAM_PASSTHRU, ZSTR_VAL(text), ZSTR_LEN(text), &o);
}

/* 运行时自定义拼音映射（请求级） */
PHP_FUNCTION(biyuanbo_pinyin_add_custom)
{
    zend_string *key, *value;
    zval *py;

    ZEND_PARSE_PARAMETERS_START(2, 2)
        Z_PARAM_STR(key)
        Z_PARAM_ZVAL(py)
    ZEND_PARSE_PARAMETERS_END();

    if (Z_TYPE_P(py) == IS_STRING) {
        value = Z_STR_P(py);
        zend_string_addref(value);
    } else if (Z_TYPE_P(py) == IS_ARRAY) {
        smart_str buf = {0};
        zval *item;
        ZEND_HASH_FOREACH_VAL(Z_ARRVAL_P(py), item) {
            if (Z_TYPE_P(item) == IS_STRING && Z_STRLEN_P(item) > 0) {
                if (buf.s && ZSTR_LEN(buf.s)) { smart_str_appendc(&buf, ' '); }
                smart_str_appendl(&buf, Z_STRVAL_P(item), Z_STRLEN_P(item));
            }
        } ZEND_HASH_FOREACH_END();
        if (!buf.s) {
            RETURN_FALSE;
        }
        smart_str_0(&buf);
        value = buf.s;
    } else {
        RETURN_FALSE;
    }

    if (Z_TYPE(BIYUANBO_G(custom_map)) != IS_ARRAY) {
        zval_ptr_dtor(&BIYUANBO_G(custom_map));
        array_init(&BIYUANBO_G(custom_map));
    }
    {
        zval zv;
        ZVAL_STR(&zv, value);
        zend_hash_str_update(Z_ARRVAL(BIYUANBO_G(custom_map)), ZSTR_VAL(key), ZSTR_LEN(key), &zv);
    }
    RETURN_TRUE;
}

PHP_FUNCTION(biyuanbo_pinyin_clear_custom)
{
    ZEND_PARSE_PARAMETERS_NONE();
    if (Z_TYPE(BIYUANBO_G(custom_map)) == IS_ARRAY) {
        zend_hash_clean(Z_ARRVAL(BIYUANBO_G(custom_map)));
    }
}

/* hanson/chinese 简繁互转 */
static void script_entry(INTERNAL_FUNCTION_PARAMETERS, int direction)
{
    zend_string *text;
    smart_str out = {0};

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(text)
    ZEND_PARSE_PARAMETERS_END();

    if (ensure_db() == FAILURE) {
        RETURN_THROWS();
    }
    convert_script(ZSTR_VAL(text), ZSTR_LEN(text), direction, &out);
    if (out.s) {
        smart_str_0(&out);
        RETURN_STR(out.s);
    }
    RETURN_EMPTY_STRING();
}

PHP_FUNCTION(biyuanbo_pinyin_to_simplified)  { script_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, 1); }
PHP_FUNCTION(biyuanbo_pinyin_to_traditional) { script_entry(INTERNAL_FUNCTION_PARAM_PASSTHRU, 2); }

PHP_FUNCTION(biyuanbo_pinyin_is_chinese)
{
    zend_string *text;
    pinyin_cp *cps = NULL;
    size_t n, i;
    int all = 1;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(text)
    ZEND_PARSE_PARAMETERS_END();

    n = utf8_decode(ZSTR_VAL(text), ZSTR_LEN(text), &cps);
    for (i = 0; i < n; i++) {
        if (!is_hanson_chinese_cp(cps[i].cp)) {
            all = 0;
            break;
        }
    }
    efree(cps);
    RETURN_BOOL(n > 0 && all);
}

PHP_FUNCTION(biyuanbo_pinyin_has_chinese)
{
    zend_string *text;
    pinyin_cp *cps = NULL;
    size_t n, i;
    int found = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(text)
    ZEND_PARSE_PARAMETERS_END();

    n = utf8_decode(ZSTR_VAL(text), ZSTR_LEN(text), &cps);
    for (i = 0; i < n; i++) {
        if (is_hanson_chinese_cp(cps[i].cp)) {
            found = 1;
            break;
        }
    }
    efree(cps);
    RETURN_BOOL(found);
}

PHP_FUNCTION(biyuanbo_pinyin_split_chars)
{
    zend_string *text;
    pinyin_cp *cps = NULL;
    size_t n, i;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(text)
    ZEND_PARSE_PARAMETERS_END();

    n = utf8_decode(ZSTR_VAL(text), ZSTR_LEN(text), &cps);
    array_init_size(return_value, n);
    for (i = 0; i < n; i++) {
        add_next_index_stringl(return_value, ZSTR_VAL(text) + cps[i].off, cps[i].len);
    }
    efree(cps);
}

/* ========================================================================== */
/* ISBN 解析、校验、转换与分组（对齐 nicebooks/isbn 0.8.x）                     */
/* ========================================================================== */

typedef struct _isbn_info_rec {
    int is10;
    char raw[16];
    char isbn13[16];
    char isbn10[16];
    int convertible_to10;
    const isbn_group_rec *group;
    int n_parts;
    char parts[5][16];
    char formatted[64];
} isbn_info_rec;

static int isbn_clean(const char *in, size_t len, char *out, size_t cap)
{
    size_t i, n = 0;
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c >= 0x80) {
            return 0; /* 必须为 7-bit ASCII */
        }
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z')) {
            if (n + 1 >= cap) {
                return 0;
            }
            out[n++] = (char)c;
        }
    }
    out[n] = '\0';
    return (int)n;
}

static char isbn_check10(const char *s9)
{
    int i, sum = 0;
    for (i = 0; i < 9; i++) {
        sum += (s9[i] - '0') * (1 + i);
    }
    sum %= 11;
    return (char)(sum == 10 ? 'X' : ('0' + sum));
}

static char isbn_check13(const char *s12)
{
    int i, sum = 0;
    for (i = 0; i < 12; i++) {
        sum += (s12[i] - '0') * (1 + 2 * (i % 2));
    }
    return (char)('0' + ((10 - (sum % 10)) % 10));
}

static int isbn_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

/* 仅做格式与校验位验证，成功时填充 res；不依赖范围数据 */
static int isbn_analyze(const char *in, size_t in_len, isbn_info_rec *res)
{
    char clean[256];
    int clen, i, sum;
    char prefix[4];
    const char *digits;
    uint32_t g, r;

    memset(res, 0, sizeof(*res));
    clen = isbn_clean(in, in_len, clean, sizeof(clean));
    if (clen == 0) {
        return 0;
    }
    for (i = 0; i < clen; i++) {
        if (clean[i] >= 'a' && clean[i] <= 'z') {
            clean[i] = (char)(clean[i] - 'a' + 'A');
        }
    }

    if (clen == 13 && clean[0] == '9' && clean[1] == '7' &&
        (clean[2] == '8' || clean[2] == '9')) {
        for (i = 0; i < 13; i++) {
            if (!isbn_is_digit(clean[i])) {
                return 0;
            }
        }
        for (sum = 0, i = 0; i < 12; i++) {
            sum += (clean[i] - '0') * (1 + 2 * (i % 2));
        }
        if (clean[12] != (char)('0' + ((10 - (sum % 10)) % 10))) {
            return 0;
        }
        res->is10 = 0;
        memcpy(res->raw, clean, 14);
        memcpy(res->isbn13, clean, 14);
        res->convertible_to10 = (clean[2] == '8');
        if (res->convertible_to10) {
            char s12[11];
            memcpy(s12, clean + 3, 9);
            s12[9] = isbn_check10(s12);
            s12[10] = '\0';
            memcpy(res->isbn10, s12, 11);
        }
        memcpy(prefix, clean, 3);
        prefix[3] = '\0';
        digits = clean + 3;
    } else if (clen == 10) {
        for (i = 0; i < 9; i++) {
            if (!isbn_is_digit(clean[i])) {
                return 0;
            }
        }
        if (clean[9] != 'X' && !isbn_is_digit(clean[9])) {
            return 0;
        }
        for (sum = 0, i = 0; i < 9; i++) {
            sum += (clean[i] - '0') * (1 + i);
        }
        sum %= 11;
        if (clean[9] != (char)(sum == 10 ? 'X' : ('0' + sum))) {
            return 0;
        }
        res->is10 = 1;
        res->convertible_to10 = 1;
        memcpy(res->raw, clean, 11);
        memcpy(res->isbn10, clean, 11);
        {
            char s12[14];
            memcpy(s12, "978", 3);
            memcpy(s12 + 3, clean, 9);
            s12[12] = isbn_check13(s12);
            s12[13] = '\0';
            memcpy(res->isbn13, s12, 14);
        }
        memcpy(prefix, "978", 4);
        digits = clean;
    } else {
        return 0;
    }

    for (g = 0; g < ISBN_DB.n_groups; g++) {
        const isbn_group_rec *grp = ISBN_DB.groups + g;
        const char *ean = isbn_pool_str(&ISBN_DB, grp->ean_off);
        const char *ident = isbn_pool_str(&ISBN_DB, grp->ident_off);
        size_t glen;
        if (strcmp(ean, prefix) != 0) {
            continue;
        }
        glen = strlen(ident);
        if (strlen(digits) < glen || memcmp(digits, ident, glen) != 0) {
            continue;
        }
        res->group = grp;
        for (r = 0; r < grp->rule_count; r++) {
            const isbn_rec *rule = ISBN_DB.rules + grp->rule_start + r;
            uint32_t rlen = rule->a;
            const char *rstart = isbn_pool_str(&ISBN_DB, rule->b);
            const char *rend = isbn_pool_str(&ISBN_DB, rule->c);
            char rv[16];
            size_t tail_len;
            if (glen + rlen > 10) {
                continue;
            }
            memcpy(rv, digits + glen, rlen);
            rv[rlen] = '\0';
            if (strcmp(rv, rstart) < 0 || strcmp(rv, rend) > 0) {
                continue;
            }
            tail_len = 10 - glen - rlen - 1;
            if (res->is10) {
                memcpy(res->parts[0], ident, glen);
                res->parts[0][glen] = '\0';
                memcpy(res->parts[1], rv, rlen + 1);
                memcpy(res->parts[2], digits + glen + rlen, tail_len);
                res->parts[2][tail_len] = '\0';
                memcpy(res->parts[3], digits + 9, 2);
                res->n_parts = 4;
            } else {
                memcpy(res->parts[0], prefix, 4);
                memcpy(res->parts[1], ident, glen);
                res->parts[1][glen] = '\0';
                memcpy(res->parts[2], rv, rlen + 1);
                memcpy(res->parts[3], digits + glen + rlen, tail_len);
                res->parts[3][tail_len] = '\0';
                memcpy(res->parts[4], digits + 9, 2);
                res->n_parts = 5;
            }
            break;
        }
        break;
    }

    if (res->n_parts > 0) {
        size_t pos = 0, p;
        for (p = 0; p < (size_t)res->n_parts; p++) {
            size_t l = strlen(res->parts[p]);
            if (p > 0) { res->formatted[pos++] = '-'; }
            memcpy(res->formatted + pos, res->parts[p], l);
            pos += l;
        }
        res->formatted[pos] = '\0';
    } else {
        memcpy(res->formatted, res->raw, strlen(res->raw) + 1);
    }
    return 1;
}

static void isbn_group_to_array(const isbn_group_rec *grp, zval *arr)
{
    const char *ean = isbn_pool_str(&ISBN_DB, grp->ean_off);
    const char *ident = isbn_pool_str(&ISBN_DB, grp->ident_off);
    const char *name_en = isbn_pool_str(&ISBN_DB, grp->name_en_off);
    const char *name_zh = isbn_pool_str(&ISBN_DB, grp->name_zh_off);
    char code[128];
    snprintf(code, sizeof(code), "%s-%s", ean, ident);
    array_init(arr);
    add_assoc_string(arr, "prefix", (char *)ean);
    add_assoc_string(arr, "identifier", (char *)ident);
    add_assoc_string(arr, "code", code);
    add_assoc_string(arr, "name", (char *)name_en);   /* 英文原名 */
    add_assoc_string(arr, "name_zh", (char *)name_zh); /* 中文翻译 */
}

static void isbn_info_to_array(const isbn_info_rec *info, zval *arr)
{
    zval group, parts;
    array_init(arr);
    add_assoc_bool(arr, "valid", info->n_parts > 0);
    add_assoc_bool(arr, "valid_registration_group", info->group != NULL);
    add_assoc_bool(arr, "is10", info->is10);
    add_assoc_bool(arr, "is13", !info->is10);
    add_assoc_bool(arr, "convertible_to10", info->convertible_to10);
    add_assoc_string(arr, "isbn", info->raw);
    add_assoc_string(arr, "formatted", info->formatted);
    add_assoc_string(arr, "isbn10", info->isbn10);
    add_assoc_string(arr, "isbn13", info->isbn13);
    add_assoc_stringl(arr, "check_digit", info->raw + strlen(info->raw) - 1, 1);

    if (info->n_parts > 0) {
        int p;
        array_init_size(&parts, (uint32_t)info->n_parts);
        for (p = 0; p < info->n_parts; p++) {
            add_next_index_string(&parts, info->parts[p]);
        }
        add_assoc_zval(arr, "parts", &parts);
        add_assoc_string(arr, "publisher_identifier",
            info->parts[info->is10 ? 1 : 2]);
        add_assoc_string(arr, "title_identifier",
            info->parts[info->is10 ? 2 : 3]);
    } else {
        add_assoc_null(arr, "parts");
        add_assoc_null(arr, "publisher_identifier");
        add_assoc_null(arr, "title_identifier");
    }

    if (info->group) {
        isbn_group_to_array(info->group, &group);
        add_assoc_zval(arr, "registration_group", &group);
        add_assoc_string(arr, "registration_group_name",
            (char *)isbn_pool_str(&ISBN_DB, info->group->name_en_off));
        add_assoc_string(arr, "registration_group_name_zh",
            (char *)isbn_pool_str(&ISBN_DB, info->group->name_zh_off));
    } else {
        add_assoc_null(arr, "registration_group");
        add_assoc_null(arr, "registration_group_name");
        add_assoc_null(arr, "registration_group_name_zh");
    }
}

#define ISBN_PARSE_OR_NULL(zstr, info) do { \
    if (ensure_isbn_db() == FAILURE) { RETURN_THROWS(); } \
    if (!isbn_analyze(ZSTR_VAL(zstr), ZSTR_LEN(zstr), &(info))) { RETURN_NULL(); } \
} while (0)

PHP_FUNCTION(biyuanbo_isbn_parse)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    isbn_info_to_array(&info, return_value);
}

PHP_FUNCTION(biyuanbo_isbn_validate)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ensure_isbn_db() == FAILURE) { RETURN_THROWS(); }
    RETURN_BOOL(isbn_analyze(ZSTR_VAL(zstr), ZSTR_LEN(zstr), &info) && info.n_parts > 0);
}

PHP_FUNCTION(biyuanbo_isbn_validate_format)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ensure_isbn_db() == FAILURE) { RETURN_THROWS(); }
    RETURN_BOOL(isbn_analyze(ZSTR_VAL(zstr), ZSTR_LEN(zstr), &info));
}

PHP_FUNCTION(biyuanbo_isbn_normalize)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    RETURN_STRING(info.raw);
}

PHP_FUNCTION(biyuanbo_isbn_format)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    RETURN_STRING(info.formatted);
}

PHP_FUNCTION(biyuanbo_isbn_to10)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    if (info.isbn10[0] == '\0') {
        RETURN_NULL();
    }
    RETURN_STRING(info.isbn10);
}

PHP_FUNCTION(biyuanbo_isbn_to13)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    RETURN_STRING(info.isbn13);
}

PHP_FUNCTION(biyuanbo_isbn_parts)
{
    zend_string *zstr;
    isbn_info_rec info;
    int p;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    if (info.n_parts == 0) {
        RETURN_NULL();
    }
    array_init_size(return_value, (uint32_t)info.n_parts);
    for (p = 0; p < info.n_parts; p++) {
        add_next_index_string(return_value, info.parts[p]);
    }
}

PHP_FUNCTION(biyuanbo_isbn_group)
{
    zend_string *zstr;
    isbn_info_rec info;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(zstr, info);
    if (!info.group) {
        RETURN_NULL();
    }
    isbn_group_to_array(info.group, return_value);
}

PHP_FUNCTION(biyuanbo_isbn_group_name_zh)
{
    zend_string *zstr;
    uint32_t i;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ensure_isbn_db() == FAILURE) {
        RETURN_THROWS();
    }
    for (i = 0; i < ISBN_DB.n_groups; i++) {
        const isbn_group_rec *grp = ISBN_DB.groups + i;
        const char *name_en = isbn_pool_str(&ISBN_DB, grp->name_en_off);
        if (strcmp(name_en, ZSTR_VAL(zstr)) == 0) {
            RETURN_STRING(isbn_pool_str(&ISBN_DB, grp->name_zh_off));
        }
    }
    RETURN_STR_COPY(zstr);
}

PHP_FUNCTION(biyuanbo_isbn_groups)
{
    uint32_t i;
    ZEND_PARSE_PARAMETERS_NONE();
    if (ensure_isbn_db() == FAILURE) {
        RETURN_THROWS();
    }
    array_init_size(return_value, ISBN_DB.n_groups);
    for (i = 0; i < ISBN_DB.n_groups; i++) {
        zval item;
        isbn_group_to_array(ISBN_DB.groups + i, &item);
        add_next_index_zval(return_value, &item);
    }
}

PHP_FUNCTION(biyuanbo_isbn_info)
{
    ZEND_PARSE_PARAMETERS_NONE();
    if (ensure_isbn_db() == FAILURE) {
        RETURN_THROWS();
    }
    array_init(return_value);
    add_assoc_string(return_value, "data_file", ISBN_DB.path);
    add_assoc_long(return_value, "groups", (zend_long)ISBN_DB.n_groups);
    add_assoc_long(return_value, "rules", (zend_long)ISBN_DB.n_rules);
    add_assoc_long(return_value, "names", (zend_long)ISBN_DB.n_names);
    add_assoc_long(return_value, "group_count", (zend_long)ISBN_DB.group_count);
    add_assoc_long(return_value, "valid_isbn_count", (zend_long)ISBN_DB.valid_isbn_count);
}

PHP_FUNCTION(biyuanbo_isbn_equal)
{
    zend_string *a, *b;
    isbn_info_rec ia, ib;
    ZEND_PARSE_PARAMETERS_START(2, 2)
        Z_PARAM_STR(a)
        Z_PARAM_STR(b)
    ZEND_PARSE_PARAMETERS_END();
    ISBN_PARSE_OR_NULL(a, ia);
    ISBN_PARSE_OR_NULL(b, ib);
    RETURN_BOOL(strcmp(ia.isbn13, ib.isbn13) == 0);
}


/* ========================================================================== */
/* 嵌入 biyuanbo 主模块的生命周期辅助                                          */
/* ========================================================================== */

void biyuanbo_pinyin_minit(void)
{
    (void)pinyin_db_init();
    (void)isbn_db_init();
}

void biyuanbo_pinyin_mshutdown(void)
{
    if (PINYIN_DB.owned && PINYIN_DB.data) {
        free(PINYIN_DB.data);
        efree(PINYIN_DB.path);
    }
    memset(&PINYIN_DB, 0, sizeof(PINYIN_DB));
    if (ISBN_DB.owned && ISBN_DB.data) {
        free(ISBN_DB.data);
        efree(ISBN_DB.path);
    }
    memset(&ISBN_DB, 0, sizeof(ISBN_DB));
}

void biyuanbo_pinyin_minfo(void)
{
    char buf[64];

    php_info_print_table_row(2, "Pinyin dictionary loaded", PINYIN_DB.loaded ? "yes" : "no");
    if (PINYIN_DB.loaded) {
        php_info_print_table_row(2, "Pinyin dictionary file", PINYIN_DB.path);
        snprintf(buf, sizeof(buf), "%u", PINYIN_DB.n_words);
        php_info_print_table_row(2, "Pinyin words", buf);
        snprintf(buf, sizeof(buf), "%u", PINYIN_DB.n_chars);
        php_info_print_table_row(2, "Pinyin characters", buf);
        snprintf(buf, sizeof(buf), "%u", PINYIN_DB.n_surnames);
        php_info_print_table_row(2, "Pinyin surnames", buf);
        snprintf(buf, sizeof(buf), "%u", PINYIN_DB.n_s2t);
        php_info_print_table_row(2, "Simplified/Traditional pairs", buf);
    }
    php_info_print_table_row(2, "ISBN data loaded", ISBN_DB.loaded ? "yes" : "no");
    if (ISBN_DB.loaded) {
        php_info_print_table_row(2, "ISBN data file", ISBN_DB.path);
        snprintf(buf, sizeof(buf), "%u", ISBN_DB.n_groups);
        php_info_print_table_row(2, "ISBN registration groups", buf);
        snprintf(buf, sizeof(buf), "%u", ISBN_DB.n_rules);
        php_info_print_table_row(2, "ISBN range rules", buf);
    }
}
