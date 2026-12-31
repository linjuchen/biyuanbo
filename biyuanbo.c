/*
  +----------------------------------------------------------------------+
  | biyuanbo PHP extension                                    |
  +----------------------------------------------------------------------+
  | Port of https://github.com/jxlwqq/id-validator (MIT License)         |
  | Validates mainland China ID cards (15/18 digits) and                  |
  | Hong Kong / Macao / Taiwan, China residence permits (18 digits).      |
  +----------------------------------------------------------------------+
*/

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include <string.h>

#include "php.h"
#include "php_ini.h"
#include "ext/standard/info.h"
#include "ext/random/php_random.h"

#include "php_biyuanbo.h"
#include "biyuanbo_data.h"
#include "biyuanbo_lunar.h"
#include "biyuanbo_pinyin.h"

#define BIYUANBO_ADDR_LEN 6
#define BIYUANBO_BIRTHDAY_LEN 8
#define BIYUANBO_ORDER_LEN 3
#define BIYUANBO_BODY17_LEN 17

typedef struct {
    char normalized[18];       /* uppercased input, no NUL terminator guarantee */
    char address_code[7];
    char birthday_code[9];
    char order[4];
    char check_bit[2];
    char body[18];             /* 17 digits for 18-digit ID, 15 digits for 15-digit ID */
    int type;                  /* 15 or 18 */
} biyuanbo_id_parts;

static zend_class_entry *biyuanbo_ce;

ZEND_DECLARE_MODULE_GLOBALS(biyuanbo)

/* ----------------------------- data lookup ---------------------------- */

static zend_long biyuanbo_find_address_code(zend_long code)
{
    size_t lo = 0;
    size_t hi = biyuanbo_address_codes_count;

    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        zend_long v = biyuanbo_address_codes[mid].code;
        if (v < code) {
            lo = mid + 1;
        } else if (v > code) {
            hi = mid;
        } else {
            return (zend_long) mid;
        }
    }
    return -1;
}

static const biyuanbo_timeline_group *biyuanbo_find_timeline_group(zend_long code)
{
    size_t lo = 0;
    size_t hi = biyuanbo_timeline_groups_count;

    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        zend_long v = biyuanbo_timeline_groups[mid].code;
        if (v < code) {
            lo = mid + 1;
        } else if (v > code) {
            hi = mid;
        } else {
            return &biyuanbo_timeline_groups[mid];
        }
    }
    return NULL;
}

static zend_long biyuanbo_parse_code6(const char *s)
{
    zend_long v = 0;
    int i;
    for (i = 0; i < 6; i++) {
        v = v * 10 + (s[i] - '0');
    }
    return v;
}

static void biyuanbo_copy_str(char *dst, size_t dst_len, const char *src)
{
    size_t n = strlen(src);
    if (n >= dst_len) {
        n = dst_len - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* Equivalent to Jxlwqq\IdValidator\Helper::_getAddress() */
static void biyuanbo_lookup_address(const char *code6, const char *birthday8, zend_bool strict_mode, char *out, size_t out_len)
{
    const biyuanbo_timeline_group *group;
    const char *result = NULL;
    zend_long code = biyuanbo_parse_code6(code6);
    int year = (birthday8[0] - '0') * 1000 + (birthday8[1] - '0') * 100
             + (birthday8[2] - '0') * 10 + (birthday8[3] - '0');

    out[0] = '\0';
    group = biyuanbo_find_timeline_group(code);
    if (group != NULL) {
        uint32_t i;
        for (i = group->offset; i < group->offset + group->count; i++) {
            const biyuanbo_timeline_entry *e = &biyuanbo_timeline_entries[i];
            zend_long start_year = e->start_year ? e->start_year : 1;
            zend_long end_year = e->end_year ? e->end_year : 9999;
            if (year >= start_year && year <= end_year) {
                result = e->address;
            }
        }
        if (result == NULL && !strict_mode && group->count > 0) {
            result = biyuanbo_timeline_entries[group->offset + group->count - 1].address;
        }
        if (result != NULL) {
            biyuanbo_copy_str(out, out_len, result);
        }
        return;
    }

    /* Historical suffixes: 20/01/02/11 */
    if (code6[4] == '2' && code6[5] == '0') {
        biyuanbo_copy_str(out, out_len, "\xE5\xB8\x82\xE5\x8C\xBA");
    } else if (code6[4] == '0' && code6[5] == '1') {
        biyuanbo_copy_str(out, out_len, "\xE5\xB8\x82\xE8\xBE\x96\xE5\x8C\xBA");
    } else if (code6[4] == '0' && code6[5] == '2') {
        biyuanbo_copy_str(out, out_len, "\xE5\x9F\x8E\xE5\x8C\xBA");
    } else if (code6[4] == '1' && code6[5] == '1') {
        biyuanbo_copy_str(out, out_len, "\xE9\x83\x8A\xE5\x8C\xBA");
    }
}

/* Equivalent to Jxlwqq\IdValidator\Helper::_getAddressInfo() */
static zend_bool biyuanbo_get_address_info(const char *code6, const char *birthday8, zend_bool strict_mode,
                                           char *province, size_t p_len, char *city, size_t c_len,
                                           char *district, size_t d_len)
{
    char province_code[7];
    char city_code[7];

    province_code[0] = code6[0];
    province_code[1] = code6[1];
    memcpy(province_code + 2, "0000", 5);
    province[0] = '\0';
    city[0] = '\0';
    district[0] = '\0';

    biyuanbo_lookup_address(province_code, birthday8, strict_mode, province, p_len);

    /* Hong Kong / Macao / Taiwan, China residence permits have no city/district data */
    if (code6[0] == '8') {
        return province[0] != '\0';
    }

    memcpy(city_code, code6, 4);
    memcpy(city_code + 4, "00", 3);
    biyuanbo_lookup_address(city_code, birthday8, strict_mode, city, c_len);
    biyuanbo_lookup_address(code6, birthday8, strict_mode, district, d_len);

    return (province[0] != '\0' && district[0] != '\0');
}

/* --------------------------- validation core -------------------------- */

static int biyuanbo_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static int biyuanbo_is_leap(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int biyuanbo_days_in_month(int year, int month)
{
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && biyuanbo_is_leap(year)) {
        return 29;
    }
    return days[month - 1];
}

static zend_bool biyuanbo_valid_date(int year, int month, int day)
{
    return year >= 1800 && month >= 1 && month <= 12
        && day >= 1 && day <= biyuanbo_days_in_month(year, month);
}

static zend_bool biyuanbo_check_birthday(const char *b)
{
    int year, month, day, i;
    for (i = 0; i < 8; i++) {
        if (!biyuanbo_is_digit(b[i])) {
            return 0;
        }
    }
    year = (b[0] - '0') * 1000 + (b[1] - '0') * 100 + (b[2] - '0') * 10 + (b[3] - '0');
    month = (b[4] - '0') * 10 + (b[5] - '0');
    day = (b[6] - '0') * 10 + (b[7] - '0');
    return biyuanbo_valid_date(year, month, day);
}

static char biyuanbo_calc_check_bit(const char *body17)
{
    static const int weights[17] = {7, 9, 10, 5, 8, 4, 2, 1, 6, 3, 7, 9, 10, 5, 8, 4, 2};
    int sum = 0;
    int r;
    int i;
    for (i = 0; i < 17; i++) {
        sum += (body17[i] - '0') * weights[i];
    }
    r = (12 - (sum % 11)) % 11;
    return r == 10 ? 'X' : (char) ('0' + r);
}

static zend_bool biyuanbo_parse_id(zend_string *id_str, biyuanbo_id_parts *parts)
{
    size_t len = ZSTR_LEN(id_str);
    const unsigned char *src = (const unsigned char *) ZSTR_VAL(id_str);
    size_t i;
    size_t digits_len;

    if (len != 15 && len != 18) {
        return 0;
    }
    if (memchr(src, '\0', len) != NULL) {
        return 0;
    }

    for (i = 0; i < len; i++) {
        unsigned char c = src[i];
        if (c >= 'a' && c <= 'z') {
            c = (unsigned char) (c - 'a' + 'A');
        }
        parts->normalized[i] = (char) c;
    }

    digits_len = (len == 15) ? 15 : 17;
    for (i = 0; i < digits_len; i++) {
        if (!biyuanbo_is_digit(parts->normalized[i])) {
            return 0;
        }
    }
    if (len == 18) {
        char cb = parts->normalized[17];
        if (cb != 'X' && !biyuanbo_is_digit(cb)) {
            return 0;
        }
        parts->check_bit[0] = cb;
        parts->check_bit[1] = '\0';
    } else {
        parts->check_bit[0] = '\0';
    }

    memcpy(parts->address_code, parts->normalized, 6);
    parts->address_code[6] = '\0';
    if (len == 15) {
        memcpy(parts->birthday_code, "19", 2);
        memcpy(parts->birthday_code + 2, parts->normalized + 6, 6);
        parts->birthday_code[8] = '\0';
    } else {
        memcpy(parts->birthday_code, parts->normalized + 6, 8);
        parts->birthday_code[8] = '\0';
    }
    memcpy(parts->order, parts->normalized + (len == 15 ? 12 : 14), 3);
    parts->order[3] = '\0';
    memcpy(parts->body, parts->normalized, digits_len);
    parts->body[digits_len] = '\0';
    parts->type = (int) len;

    return 1;
}

static zend_bool biyuanbo_validate(zend_string *id_str, zend_bool strict_mode, biyuanbo_id_parts *parts)
{
    char province[128], city[128], district[128];

    if (!biyuanbo_parse_id(id_str, parts)) {
        return 0;
    }
    if (!biyuanbo_check_birthday(parts->birthday_code)) {
        return 0;
    }
    if (!biyuanbo_get_address_info(parts->address_code, parts->birthday_code, strict_mode,
                                   province, sizeof(province), city, sizeof(city),
                                   district, sizeof(district))) {
        return 0;
    }
    if (parts->type == 15) {
        return 1;
    }
    return biyuanbo_calc_check_bit(parts->body) == parts->check_bit[0];
}

static const char *biyuanbo_constellation(const char *birthday8)
{
    int month = (birthday8[4] - '0') * 10 + (birthday8[5] - '0');
    int day = (birthday8[6] - '0') * 10 + (birthday8[7] - '0');
    int idx;

    if (month < 1 || month > 12) {
        return "";
    }
    idx = month - 1;
    if (day < biyuanbo_constellations[idx].start_day) {
        idx = (month == 1) ? 11 : (idx - 1);
    }
    return biyuanbo_constellations[idx].name;
}

static const char *biyuanbo_chinese_zodiac(const char *birthday8)
{
    int year = (birthday8[0] - '0') * 1000 + (birthday8[1] - '0') * 100
             + (birthday8[2] - '0') * 10 + (birthday8[3] - '0');
    int idx = ((year - 1900) % 12 + 12) % 12;
    return biyuanbo_chinese_zodiacs[idx];
}

/* ----------------------------- generators ----------------------------- */

static zend_long biyuanbo_rand_range(zend_long min, zend_long max)
{
    if (min >= max) {
        return min;
    }
    return php_mt_rand_range(min, max);
}

static void biyuanbo_pad_left(const char *raw, char *out, int width)
{
    int raw_len = (int) strlen(raw);
    int pad = width - raw_len;
    int i;
    if (pad < 0) {
        pad = 0;
        raw_len = width;
    }
    for (i = 0; i < pad; i++) {
        out[i] = '0';
    }
    memcpy(out + pad, raw, (size_t) raw_len);
    out[width] = '\0';
}

static int biyuanbo_current_year(void)
{
    time_t now = time(NULL);
#ifdef PHP_WIN32
    struct tm local_tm;
    if (localtime_s(&local_tm, &now) == 0) {
        return local_tm.tm_year + 1900;
    }
#else
    struct tm *local = localtime(&now);
    if (local != NULL) {
        return local->tm_year + 1900;
    }
#endif
    return 2026;
}

/* Equivalent to Jxlwqq\IdValidator\Generator::_generatorBirthdayCode() */
static void biyuanbo_generate_birthday_code(zend_long address_code, const char *address,
                                            const char *birthday_raw, char *out)
{
    char year_raw[5] = "", month_raw[3] = "", day_raw[3] = "";
    char year_s[5], month_s[3], day_s[3];
    size_t blen = strlen(birthday_raw);
    int current_year = biyuanbo_current_year();
    zend_long start_year = 1;
    zend_long end_year = 9999;
    int year, month, day;
    const biyuanbo_timeline_group *group;

    if (blen > 4) blen = 4;
    if (blen > 0) memcpy(year_raw, birthday_raw, blen);
    if (strlen(birthday_raw) > 4) {
        size_t mlen = strlen(birthday_raw + 4);
        if (mlen > 2) mlen = 2;
        memcpy(month_raw, birthday_raw + 4, mlen);
    }
    if (strlen(birthday_raw) > 6) {
        size_t dlen = strlen(birthday_raw + 6);
        if (dlen > 2) dlen = 2;
        memcpy(day_raw, birthday_raw + 6, dlen);
    }

    biyuanbo_pad_left(year_raw, year_s, 4);
    biyuanbo_pad_left(month_raw, month_s, 2);
    biyuanbo_pad_left(day_raw, day_s, 2);
    year = atoi(year_s);
    month = atoi(month_s);
    day = atoi(day_s);

    if (year < 1800 || year > current_year) {
        year = (int) biyuanbo_rand_range(1950, current_year - 1);
    }

    group = biyuanbo_find_timeline_group(address_code);
    if (group != NULL) {
        uint32_t i;
        for (i = group->offset; i < group->offset + group->count; i++) {
            const biyuanbo_timeline_entry *e = &biyuanbo_timeline_entries[i];
            if (strcmp(e->address, address) == 0) {
                start_year = e->start_year ? e->start_year : 1;
                end_year = e->end_year ? e->end_year : 9999;
            }
        }
    }

    if (year < start_year) year = (int) start_year;
    if (year > end_year) year = (int) end_year;

    if (month < 1 || month > 12) {
        month = (int) biyuanbo_rand_range(1, 12);
    }
    if (day < 1 || day > 31) {
        day = (int) biyuanbo_rand_range(1, 28);
    }
    if (!biyuanbo_valid_date(year, month, day)) {
        zend_long low = start_year > 1950 ? start_year : 1950;
        zend_long high = end_year < current_year ? end_year : current_year;
        high -= 1;
        if (low > high) {
            low = 1950;
            high = current_year - 1;
        }
        year = (int) biyuanbo_rand_range(low, high);
        month = (int) biyuanbo_rand_range(1, 12);
        day = (int) biyuanbo_rand_range(1, 28);
    }

    snprintf(out, 9, "%04d%02d%02d", year, month, day);
}

/* Equivalent to Jxlwqq\IdValidator\Generator::_generatorAddressCode() */
static zend_long biyuanbo_generate_address_code(const char *address)
{
    zend_long found = -1;
    size_t i;
    int classification = 0; /* 0 country, 1 province, 2 city, 3 special/district */
    zend_long prefix2 = 0;
    zend_long prefix4 = 0;
    zend_long picked = 0;
    zend_long matches = 0;

    for (i = 0; i < biyuanbo_address_codes_count; i++) {
        if (strcmp(biyuanbo_address_codes[i].name, address) == 0) {
            found = biyuanbo_address_codes[i].code;
            break;
        }
    }

    if (found > 0) {
        if (found / 100000 == 8) {
            classification = 3;
        } else if (found % 10000 == 0) {
            classification = 1;
            prefix2 = found / 10000;
        } else if (found % 100 == 0) {
            classification = 2;
            prefix4 = found / 100;
        } else {
            classification = 3;
        }
    }

    if (classification == 3 && found > 0) {
        picked = found;
    } else {
        /* Reservoir sampling over matching keys of biyuanbo_address_codes */
        for (i = 0; i < biyuanbo_address_codes_count; i++) {
            zend_long code = biyuanbo_address_codes[i].code;
            if (code % 100 == 0) {
                continue; /* regex (?!00)[0-9]{2}$ excludes xx00 codes */
            }
            if (classification == 1 && code / 10000 != prefix2) {
                continue;
            }
            if (classification == 2 && code / 100 != prefix4) {
                continue;
            }
            matches++;
            if (matches == 1 || biyuanbo_rand_range(1, matches) == 1) {
                picked = code;
            }
        }
    }

    return picked;
}

static void biyuanbo_generate_fake_id(zend_bool is_eighteen, zend_string *address,
                                      const char *birthday_raw, zend_long sex, zend_bool has_sex,
                                      zval *return_value)
{
    const char *address_name;
    zend_long address_code;
    char birthday_code[9];
    zend_long order;
    char body[19];
    char address_buf[256];

    if (address == NULL || ZSTR_LEN(address) == 0
        || ZSTR_LEN(address) >= sizeof(address_buf)
        || memchr(ZSTR_VAL(address), '\0', ZSTR_LEN(address)) != NULL) {
        size_t idx = (size_t) biyuanbo_rand_range(0, (zend_long) biyuanbo_address_codes_count - 1);
        address_code = biyuanbo_address_codes[idx].code;
        address_name = biyuanbo_address_codes[idx].name;
    } else {
        memcpy(address_buf, ZSTR_VAL(address), ZSTR_LEN(address));
        address_buf[ZSTR_LEN(address)] = '\0';
        address_name = address_buf;
        address_code = biyuanbo_generate_address_code(address_name);
    }

    biyuanbo_generate_birthday_code(address_code, address_name, birthday_raw, birthday_code);

    order = biyuanbo_rand_range(111, 999);
    if (has_sex && sex != order % 2) {
        order -= 1;
    }

    if (!is_eighteen) {
        snprintf(body, sizeof(body), "%06ld%s%03ld",
                 address_code, birthday_code + 2, order);
        RETVAL_STRING(body);
        return;
    }

    snprintf(body, sizeof(body), "%06ld%s%03ld", address_code, birthday_code, order);
    {
        char check_bit = biyuanbo_calc_check_bit(body);
        snprintf(body + BIYUANBO_BODY17_LEN, sizeof(body) - BIYUANBO_BODY17_LEN, "%c", check_bit);
    }
    RETVAL_STRING(body);
}

/* ------------------------------ PHP API ------------------------------- */

PHP_FUNCTION(biyuanbo_is_valid_id_card)
{
    zend_string *id;
    zend_bool strict_mode = 0;
    biyuanbo_id_parts parts;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR_EX(id, 0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_BOOL_EX(strict_mode, _dummy, 0, 1)
    ZEND_PARSE_PARAMETERS_END();

    RETURN_BOOL(biyuanbo_validate(id, strict_mode, &parts));
}

PHP_FUNCTION(biyuanbo_get_id_card_info)
{
    zend_string *id;
    zend_bool strict_mode = 0;
    biyuanbo_id_parts parts;
    char province[128], city[128], district[128];
    char full_address[384];
    char birthday_fmt[11];
    zend_long abandoned;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR_EX(id, 0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_BOOL_EX(strict_mode, _dummy, 0, 1)
    ZEND_PARSE_PARAMETERS_END();

    if (!biyuanbo_validate(id, strict_mode, &parts)) {
        RETURN_FALSE;
    }
    biyuanbo_get_address_info(parts.address_code, parts.birthday_code, strict_mode,
                              province, sizeof(province), city, sizeof(city),
                              district, sizeof(district));

    abandoned = (biyuanbo_find_address_code(biyuanbo_parse_code6(parts.address_code)) < 0) ? 1 : 0;
    snprintf(full_address, sizeof(full_address), "%s%s%s", province, city, district);
    snprintf(birthday_fmt, sizeof(birthday_fmt), "%.4s-%.2s-%.2s",
             parts.birthday_code, parts.birthday_code + 4, parts.birthday_code + 6);

    array_init(return_value);
    add_assoc_string(return_value, "addressCode", parts.address_code);
    add_assoc_long(return_value, "abandoned", abandoned);
    add_assoc_string(return_value, "address", full_address);

    {
        zval tree;
        array_init(&tree);
        add_next_index_string(&tree, province);
        add_next_index_string(&tree, city);
        add_next_index_string(&tree, district);
        add_assoc_zval(return_value, "addressTree", &tree);
    }

    add_assoc_string(return_value, "birthdayCode", birthday_fmt);
    add_assoc_string(return_value, "constellation", (char *) biyuanbo_constellation(parts.birthday_code));
    add_assoc_string(return_value, "chineseZodiac", (char *) biyuanbo_chinese_zodiac(parts.birthday_code));
    add_assoc_long(return_value, "sex", ((parts.order[2] - '0') % 2 == 0) ? 0 : 1);
    add_assoc_long(return_value, "length", parts.type);
    add_assoc_string(return_value, "checkBit", parts.check_bit);
}

PHP_FUNCTION(biyuanbo_fake_id)
{
    zend_bool is_eighteen = 1;
    zend_string *address = NULL;
    zend_string *birthday_str = NULL;
    zend_long birthday_long = 0;
    zend_bool birthday_is_null = 1;
    zend_long sex = 0;
    zend_bool sex_is_null = 1;
    char birthday_buf[32];

    ZEND_PARSE_PARAMETERS_START(0, 4)
        Z_PARAM_OPTIONAL
        Z_PARAM_BOOL_EX(is_eighteen, _dummy, 0, 1)
        Z_PARAM_STR_EX(address, 1, 1)
        Z_PARAM_PROLOGUE(1, 0);
        if (UNEXPECTED(!zend_parse_arg_str_or_long(_arg, &birthday_str, &birthday_long,
                                                   &birthday_is_null, 1, _i))) {
            _expected_type = Z_EXPECTED_STRING_OR_LONG_OR_NULL;
            _error_code = ZPP_ERROR_WRONG_ARG;
            break;
        }
        Z_PARAM_LONG_EX(sex, sex_is_null, 1, 1)
    ZEND_PARSE_PARAMETERS_END();

    birthday_buf[0] = '\0';
    if (birthday_str != NULL && !birthday_is_null) {
        size_t n = ZSTR_LEN(birthday_str);
        if (n > 0 && memchr(ZSTR_VAL(birthday_str), '\0', n) == NULL) {
            if (n >= sizeof(birthday_buf)) n = sizeof(birthday_buf) - 1;
            memcpy(birthday_buf, ZSTR_VAL(birthday_str), n);
            birthday_buf[n] = '\0';
        }
    } else if (!birthday_is_null) {
        snprintf(birthday_buf, sizeof(birthday_buf), "%ld", birthday_long);
    }

    biyuanbo_generate_fake_id(is_eighteen, address, birthday_buf, sex, !sex_is_null, return_value);
}

PHP_FUNCTION(biyuanbo_upgrade_id)
{
    zend_string *id;
    biyuanbo_id_parts parts;
    char body[19];
    char check_bit;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR_EX(id, 0, 1)
    ZEND_PARSE_PARAMETERS_END();

    if (!biyuanbo_validate(id, 0, &parts)) {
        RETURN_FALSE;
    }

    /* Mirrors upstream: _generateShortType() takes the first 15 characters. */
    memcpy(body, parts.normalized, 6);
    memcpy(body + 6, "19", 2);
    memcpy(body + 8, parts.normalized + 6, 6);
    memcpy(body + 14, parts.normalized + 12, 3);
    body[17] = '\0';
    check_bit = biyuanbo_calc_check_bit(body);
    snprintf(body + 17, 2, "%c", check_bit);

    RETURN_STRING(body);
}

PHP_FUNCTION(biyuanbo_version)
{
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_STRING(PHP_BIYUANBO_VERSION);
}

/* --------------------- vehicle plate (carNoCheck) --------------------- */
/* Equivalent to the five /u PCRE patterns accepted by carNoCheck().
 * All Chinese literals are UTF-8 hex escapes so this source stays pure ASCII. */

typedef struct {
    const char *ptr;
    size_t len;
} biyuanbo_cp;

static const char *const biyuanbo_prov_han[] = {
    "\xE4\xBA\xAC", "\xE6\xB4\xA5", "\xE6\xB2\xAA", "\xE6\xB8\x9D",
    "\xE5\x86\x80", "\xE8\xB1\xAB", "\xE4\xBA\x91", "\xE8\xBE\xBD",
    "\xE9\xBB\x91", "\xE6\xB9\x98", "\xE7\x9A\x96", "\xE9\xB2\x81",
    "\xE6\x96\xB0", "\xE8\x8B\x8F", "\xE6\xB5\x99", "\xE8\xB5\xA3",
    "\xE9\x84\x82", "\xE6\xA1\x82", "\xE7\x94\x98", "\xE6\x99\x8B",
    "\xE8\x92\x99", "\xE9\x99\x95", "\xE5\x90\x89", "\xE9\x97\xBD",
    "\xE8\xB4\xB5", "\xE7\xB2\xA4", "\xE9\x9D\x92", "\xE8\x97\x8F",
    "\xE5\xB7\x9D", "\xE5\xAE\x81", "\xE7\x90\xBC", "\xE4\xBD\xBF",
    "\xE9\xA2\x86"
};

static const char *const biyuanbo_tail_han[] = {
    "\xE6\x8C\x82", "\xE5\xAD\xA6", "\xE8\xAD\xA6", "\xE6\xB8\xAF", "\xE6\xBE\xB3"
};

#define BIYUANBO_CP_IS_HAN(cp, lit) \
    ((cp)->len == 3 && memcmp((cp)->ptr, (lit), 3) == 0)

static int biyuanbo_cp_upper(const biyuanbo_cp *cp)
{
    return cp->len == 1 && cp->ptr[0] >= 'A' && cp->ptr[0] <= 'Z';
}

static int biyuanbo_cp_digit(const biyuanbo_cp *cp)
{
    return cp->len == 1 && cp->ptr[0] >= '0' && cp->ptr[0] <= '9';
}

static int biyuanbo_cp_upper_no_io(const biyuanbo_cp *cp)
{
    return biyuanbo_cp_upper(cp) && cp->ptr[0] != 'I' && cp->ptr[0] != 'O';
}

static int biyuanbo_cp_alnum_no_io(const biyuanbo_cp *cp)
{
    return biyuanbo_cp_upper_no_io(cp) || biyuanbo_cp_digit(cp);
}

static int biyuanbo_cp_df(const biyuanbo_cp *cp)
{
    return cp->len == 1 && (cp->ptr[0] == 'D' || cp->ptr[0] == 'F');
}

static int biyuanbo_cp_prov(const biyuanbo_cp *cp)
{
    size_t i;
    if (biyuanbo_cp_upper(cp)) {
        return 1;
    }
    if (cp->len != 3) {
        return 0;
    }
    for (i = 0; i < sizeof(biyuanbo_prov_han) / sizeof(biyuanbo_prov_han[0]); i++) {
        if (memcmp(cp->ptr, biyuanbo_prov_han[i], 3) == 0) {
            return 1;
        }
    }
    return 0;
}

static int biyuanbo_cp_tail(const biyuanbo_cp *cp)
{
    size_t i;
    if (biyuanbo_cp_alnum_no_io(cp)) {
        return 1;
    }
    if (cp->len != 3) {
        return 0;
    }
    for (i = 0; i < sizeof(biyuanbo_tail_han) / sizeof(biyuanbo_tail_han[0]); i++) {
        if (memcmp(cp->ptr, biyuanbo_tail_han[i], 3) == 0) {
            return 1;
        }
    }
    return 0;
}

static int biyuanbo_utf8_split(const char *s, size_t len, biyuanbo_cp *out, int max_cp)
{
    size_t i = 0;
    int n = 0;
    while (i < len) {
        unsigned char c = (unsigned char) s[i];
        size_t clen, k;
        unsigned int codepoint;
        if (c < 0x80) {
            clen = 1;
            codepoint = c;
        } else if ((c & 0xE0) == 0xC0) {
            clen = 2;
            codepoint = c & 0x1F;
        } else if ((c & 0xF0) == 0xE0) {
            clen = 3;
            codepoint = c & 0x0F;
        } else if ((c & 0xF8) == 0xF0) {
            clen = 4;
            codepoint = c & 0x07;
        } else {
            return -1;
        }
        if (i + clen > len || n >= max_cp) {
            return -1;
        }
        for (k = 1; k < clen; k++) {
            unsigned char cc = (unsigned char) s[i + k];
            if ((cc & 0xC0) != 0x80) {
                return -1;
            }
            codepoint = (codepoint << 6) | (cc & 0x3F);
        }
        if ((clen == 2 && codepoint < 0x80)
            || (clen == 3 && codepoint < 0x800)
            || (clen == 4 && codepoint < 0x10000)
            || (codepoint >= 0xD800 && codepoint <= 0xDFFF)
            || codepoint > 0x10FFFF) {
            return -1;
        }
        out[n].ptr = s + i;
        out[n].len = clen;
        n++;
        i += clen;
    }
    return n;
}

static int biyuanbo_car_no_match(const char *s, size_t len)
{
    biyuanbo_cp cp[9];
    int n;
    int p1, p2, p3, p4, p5;

    /* PCRE "$" without the D modifier also matches before a single trailing \n */
    if (len > 0 && s[len - 1] == '\n') {
        len--;
    }

    n = biyuanbo_utf8_split(s, len, cp, 9);
    if (n < 0) {
        return 0;
    }

    /* 1: [PROV][UPPER_NO_IO][ALNUM_NO_IO]{4}[TAIL] */
    p1 = (n == 7)
        && biyuanbo_cp_prov(&cp[0])
        && biyuanbo_cp_upper_no_io(&cp[1])
        && biyuanbo_cp_alnum_no_io(&cp[2])
        && biyuanbo_cp_alnum_no_io(&cp[3])
        && biyuanbo_cp_alnum_no_io(&cp[4])
        && biyuanbo_cp_alnum_no_io(&cp[5])
        && biyuanbo_cp_tail(&cp[6]);

    /* 2: [Qiong][A-Z][ALNUM_NO_IO]{4}[TAIL] */
    p2 = (n == 7)
        && BIYUANBO_CP_IS_HAN(&cp[0], "\xE7\x90\xBC")
        && biyuanbo_cp_upper(&cp[1])
        && biyuanbo_cp_alnum_no_io(&cp[2])
        && biyuanbo_cp_alnum_no_io(&cp[3])
        && biyuanbo_cp_alnum_no_io(&cp[4])
        && biyuanbo_cp_alnum_no_io(&cp[5])
        && biyuanbo_cp_tail(&cp[6]);

    /* 3: WJ[PROV][UPPER_NO_IO][ALNUM_NO_IO]{4}[TAIL] */
    p3 = (n == 9)
        && cp[0].len == 1 && cp[0].ptr[0] == 'W'
        && cp[1].len == 1 && cp[1].ptr[0] == 'J'
        && biyuanbo_cp_prov(&cp[2])
        && biyuanbo_cp_upper_no_io(&cp[3])
        && biyuanbo_cp_alnum_no_io(&cp[4])
        && biyuanbo_cp_alnum_no_io(&cp[5])
        && biyuanbo_cp_alnum_no_io(&cp[6])
        && biyuanbo_cp_alnum_no_io(&cp[7])
        && biyuanbo_cp_tail(&cp[8]);

    /* 4: [PROV][UPPER_NO_IO][DF][ALNUM_NO_IO]{5} */
    p4 = (n == 8)
        && biyuanbo_cp_prov(&cp[0])
        && biyuanbo_cp_upper_no_io(&cp[1])
        && biyuanbo_cp_df(&cp[2])
        && biyuanbo_cp_alnum_no_io(&cp[3])
        && biyuanbo_cp_alnum_no_io(&cp[4])
        && biyuanbo_cp_alnum_no_io(&cp[5])
        && biyuanbo_cp_alnum_no_io(&cp[6])
        && biyuanbo_cp_alnum_no_io(&cp[7]);

    /* 5: [PROV][UPPER_NO_IO][ALNUM_NO_IO]{5}[DF] */
    p5 = (n == 8)
        && biyuanbo_cp_prov(&cp[0])
        && biyuanbo_cp_upper_no_io(&cp[1])
        && biyuanbo_cp_alnum_no_io(&cp[2])
        && biyuanbo_cp_alnum_no_io(&cp[3])
        && biyuanbo_cp_alnum_no_io(&cp[4])
        && biyuanbo_cp_alnum_no_io(&cp[5])
        && biyuanbo_cp_alnum_no_io(&cp[6])
        && biyuanbo_cp_df(&cp[7]);

    return p1 || p2 || p3 || p4 || p5;
}

PHP_FUNCTION(biyuanbo_car_no_check)
{
    zend_string *car_no;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR_EX(car_no, 0, 1)
    ZEND_PARSE_PARAMETERS_END();

    RETURN_BOOL(biyuanbo_car_no_match(ZSTR_VAL(car_no), ZSTR_LEN(car_no)));
}

/* ------------------------- bank card (Luhn) ------------------------- */
/* Mirrors App\Helper\Check::isBankCard(): str_split + krsort + i%2 doubling.
 * Equivalent to scanning from the second-to-last digit backwards: position
 * 0 (second-to-last) doubles, position 2 doubles, etc. */
static zend_bool biyuanbo_is_bank_card(const char *s, size_t len)
{
    size_t i;
    int total = 0;
    int last_n;

    if (len < 2 || len > 32) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
    }

    last_n = s[len - 1] - '0';
    /* Walk backwards from the second-to-last digit (i = len-2) */
    {
        size_t idx;
        int j = 0;
        for (idx = len - 1; idx > 0; idx--) {
            int n = s[idx - 1] - '0';
            if (j % 2 == 0) {
                int ix = n * 2;
                if (ix >= 10) {
                    total += 1 + (ix % 10);
                } else {
                    total += ix;
                }
            } else {
                total += n;
            }
            j++;
        }
    }

    return (10 - (total % 10)) == last_n;
}

PHP_FUNCTION(biyuanbo_is_bank_card)
{
    zend_string *card_number;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR_EX(card_number, 0, 1)
    ZEND_PARSE_PARAMETERS_END();

    RETURN_BOOL(biyuanbo_is_bank_card(ZSTR_VAL(card_number), ZSTR_LEN(card_number)));
}

/* ---------------------------- lunar API glue -------------------------- */

static int biyuanbo_lunar_valid_solar(zend_long y, zend_long m, zend_long d,
                                      zend_long h, zend_long mi, zend_long s)
{
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int dim;
    if (y < 1000 || y > 9999 || m < 1 || m > 12 || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59) {
        return 0;
    }
    dim = days[m - 1];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) {
        dim = 29;
    }
    return d >= 1 && d <= dim;
}

static void biyuanbo_lunar_pairs(zval *arr, const char *key, int gan, int zhi)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%s%s", biyuanbo_lunar_gan[gan + 1], biyuanbo_lunar_zhi[zhi + 1]);
    add_assoc_string(arr, key, buf);
}

static void biyuanbo_lunar_format_jd(double jd, char *buf, size_t len)
{
    int y, m, d, h, mi, s;
    biyuanbo_solar_from_julian_day(jd, &y, &m, &d, &h, &mi, &s);
    snprintf(buf, len, "%04d-%02d-%02d %02d:%02d:%02d", y, m, d, h, mi, s);
}

static void biyuanbo_lunar_build_result(zval *arr, const biyuanbo_lunar_t *l,
                                        const biyuanbo_lunar_year_t *ly,
                                        int solar_year, int solar_month, int solar_day)
{
    static const char *const season[13] = {
        "",
        "\xE5\xAD\x9F\xE6\x98\xA5", "\xE4\xBB\xB2\xE6\x98\xA5", "\xE5\xAD\xA3\xE6\x98\xA5",
        "\xE5\xAD\x9F\xE5\xA4\x8F", "\xE4\xBB\xB2\xE5\xA4\x8F", "\xE5\xAD\xA3\xE5\xA4\x8F",
        "\xE5\xAD\x9F\xE7\xA7\x8B", "\xE4\xBB\xB2\xE7\xA7\x8B", "\xE5\xAD\xA3\xE7\xA7\x8B",
        "\xE5\xAD\x9F\xE5\x86\xAC", "\xE4\xBB\xB2\xE5\x86\xAC", "\xE5\xAD\xA3\xE5\x86\xAC"
    };
    char buf[64], mbuf[80];
    int i, abs_month;
    int xz = biyuanbo_solar_xing_zuo(solar_month, solar_day);

    array_init(arr);
    add_assoc_long(arr, "year", l->year);
    add_assoc_long(arr, "month", l->month);
    add_assoc_long(arr, "day", l->day);
    add_assoc_long(arr, "hour", l->hour);
    add_assoc_long(arr, "minute", l->minute);
    add_assoc_long(arr, "second", l->second);

    add_assoc_string(arr, "yearGan", (char *) biyuanbo_lunar_gan[l->yearGanIndex + 1]);
    add_assoc_string(arr, "yearZhi", (char *) biyuanbo_lunar_zhi[l->yearZhiIndex + 1]);
    biyuanbo_lunar_pairs(arr, "yearGanZhi", l->yearGanIndex, l->yearZhiIndex);
    add_assoc_string(arr, "yearGanByLiChun", (char *) biyuanbo_lunar_gan[l->yearGanIndexByLiChun + 1]);
    add_assoc_string(arr, "yearZhiByLiChun", (char *) biyuanbo_lunar_zhi[l->yearZhiIndexByLiChun + 1]);
    biyuanbo_lunar_pairs(arr, "yearGanZhiByLiChun", l->yearGanIndexByLiChun, l->yearZhiIndexByLiChun);
    add_assoc_string(arr, "yearGanExact", (char *) biyuanbo_lunar_gan[l->yearGanIndexExact + 1]);
    add_assoc_string(arr, "yearZhiExact", (char *) biyuanbo_lunar_zhi[l->yearZhiIndexExact + 1]);
    biyuanbo_lunar_pairs(arr, "yearGanZhiExact", l->yearGanIndexExact, l->yearZhiIndexExact);
    add_assoc_string(arr, "yearShengXiao", (char *) biyuanbo_lunar_sheng_xiao[l->yearZhiIndex + 1]);
    add_assoc_string(arr, "yearShengXiaoByLiChun", (char *) biyuanbo_lunar_sheng_xiao[l->yearZhiIndexByLiChun + 1]);
    add_assoc_string(arr, "yearShengXiaoExact", (char *) biyuanbo_lunar_sheng_xiao[l->yearZhiIndexExact + 1]);

    add_assoc_string(arr, "monthGan", (char *) biyuanbo_lunar_gan[l->monthGanIndex + 1]);
    add_assoc_string(arr, "monthZhi", (char *) biyuanbo_lunar_zhi[l->monthZhiIndex + 1]);
    biyuanbo_lunar_pairs(arr, "monthGanZhi", l->monthGanIndex, l->monthZhiIndex);
    biyuanbo_lunar_pairs(arr, "monthGanZhiExact", l->monthGanIndexExact, l->monthZhiIndexExact);
    add_assoc_string(arr, "monthShengXiao", (char *) biyuanbo_lunar_sheng_xiao[l->monthZhiIndex + 1]);

    add_assoc_string(arr, "dayGan", (char *) biyuanbo_lunar_gan[l->dayGanIndex + 1]);
    add_assoc_string(arr, "dayZhi", (char *) biyuanbo_lunar_zhi[l->dayZhiIndex + 1]);
    biyuanbo_lunar_pairs(arr, "dayGanZhi", l->dayGanIndex, l->dayZhiIndex);
    biyuanbo_lunar_pairs(arr, "dayGanZhiExact", l->dayGanIndexExact, l->dayZhiIndexExact);
    biyuanbo_lunar_pairs(arr, "dayGanZhiExact2", l->dayGanIndexExact2, l->dayZhiIndexExact2);
    add_assoc_string(arr, "dayShengXiao", (char *) biyuanbo_lunar_sheng_xiao[l->dayZhiIndex + 1]);

    add_assoc_string(arr, "timeGan", (char *) biyuanbo_lunar_gan[l->timeGanIndex + 1]);
    add_assoc_string(arr, "timeZhi", (char *) biyuanbo_lunar_zhi[l->timeZhiIndex + 1]);
    biyuanbo_lunar_pairs(arr, "timeGanZhi", l->timeGanIndex, l->timeZhiIndex);
    add_assoc_string(arr, "timeShengXiao", (char *) biyuanbo_lunar_sheng_xiao[l->timeZhiIndex + 1]);

    abs_month = l->month < 0 ? -l->month : l->month;
    snprintf(mbuf, sizeof(mbuf), "%s%s", l->month < 0 ? "\xE9\x97\xB0" : "",
             biyuanbo_lunar_month[abs_month % 13]);
    add_assoc_string(arr, "monthInChinese", mbuf);
    add_assoc_string(arr, "dayInChinese", (char *) biyuanbo_lunar_day[l->day % 31]);
    add_assoc_string(arr, "season", (char *) season[abs_month % 13]);
    add_assoc_long(arr, "week", l->weekIndex);
    add_assoc_string(arr, "weekInChinese", (char *) biyuanbo_lunar_week[l->weekIndex % 7]);
    add_assoc_string(arr, "xingZuo", (char *) biyuanbo_lunar_xing_zuo[xz % 12]);

    add_assoc_string(arr, "jieQi", "");
    add_assoc_string(arr, "jie", "");
    add_assoc_string(arr, "qi", "");
    {
        /* Align with tyme4php 1.5.4 SolarTime::getTerm(): switch at the exact
         * solar term instant, not at the start of the calendar day. */
        long long cur_hms = (long long) solar_year * 10000000000LL +
                            (long long) solar_month * 100000000LL +
                            (long long) solar_day * 1000000LL +
                            (long long) l->hour * 10000LL +
                            (long long) l->minute * 100LL + l->second;
        int active = -1;
        for (i = 0; i < 31; i++) {
            int y, m, d, h, mi, s;
            long long term_hms;
            biyuanbo_solar_from_julian_day(l->jieQiJulianDays[i], &y, &m, &d, &h, &mi, &s);
            term_hms = (long long) y * 10000000000LL + (long long) m * 100000000LL +
                       (long long) d * 1000000LL + (long long) h * 10000LL +
                       (long long) mi * 100LL + s;
            if (cur_hms >= term_hms) {
                active = i;
            } else {
                break;
            }
        }
        if (active >= 0) {
            convert_jie_qi_name(biyuanbo_lunar_jie_qi_in_use[active], buf, sizeof(buf));
            add_assoc_string(arr, "jieQi", buf);
            add_assoc_string(arr, (active % 2 == 0) ? "jie" : "qi", buf);
        }
    }

    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", solar_year, solar_month, solar_day);
    add_assoc_string(arr, "solarYmd", buf);
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
             solar_year, solar_month, solar_day, l->hour, l->minute, l->second);
    add_assoc_string(arr, "solar", buf);
    add_assoc_long(arr, "leapMonth", ly->leapMonth);
    add_assoc_long(arr, "yearDayCount", ly->dayCount);
}

PHP_FUNCTION(biyuanbo_lunar_from_solar)
{
    zend_long year, month, day, hour = 0, minute = 0, second = 0;
    biyuanbo_lunar_t l;
    biyuanbo_lunar_year_t ly;

    ZEND_PARSE_PARAMETERS_START(3, 6)
        Z_PARAM_LONG(year)
        Z_PARAM_LONG(month)
        Z_PARAM_LONG(day)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(hour)
        Z_PARAM_LONG(minute)
        Z_PARAM_LONG(second)
    ZEND_PARSE_PARAMETERS_END();

    if (!biyuanbo_lunar_valid_solar(year, month, day, hour, minute, second) ||
        !biyuanbo_lunar_from_solar((int) year, (int) month, (int) day,
                                   (int) hour, (int) minute, (int) second, &l, &ly)) {
        RETURN_FALSE;
    }
    biyuanbo_lunar_build_result(return_value, &l, &ly, (int) year, (int) month, (int) day);
}

PHP_FUNCTION(biyuanbo_solar_from_lunar)
{
    zend_long year, month, day, hour = 0, minute = 0, second = 0;
    biyuanbo_lunar_t l;
    biyuanbo_lunar_year_t ly;
    int sy, sm, sd;

    ZEND_PARSE_PARAMETERS_START(3, 6)
        Z_PARAM_LONG(year)
        Z_PARAM_LONG(month)
        Z_PARAM_LONG(day)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(hour)
        Z_PARAM_LONG(minute)
        Z_PARAM_LONG(second)
    ZEND_PARSE_PARAMETERS_END();

    if (year < 1000 || year > 9999 || month < -12 || month > 12 || month == 0 ||
        day < 1 || day > 30 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        RETURN_FALSE;
    }
    if (!biyuanbo_lunar_from_ymd((int) year, (int) month, (int) day,
                                 (int) hour, (int) minute, (int) second,
                                 &l, &ly, &sy, &sm, &sd)) {
        RETURN_FALSE;
    }
    biyuanbo_lunar_build_result(return_value, &l, &ly, sy, sm, sd);
}

PHP_FUNCTION(biyuanbo_lunar_year_info)
{
    zend_long year;
    biyuanbo_lunar_year_t ly;
    zval months, jie_qi;
    char buf[64];
    int i;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_LONG(year)
    ZEND_PARSE_PARAMETERS_END();

    if (year < 1000 || year > 9999 || !biyuanbo_lunar_build_year((int) year, &ly)) {
        RETURN_FALSE;
    }
    array_init(return_value);
    add_assoc_long(return_value, "year", ly.year);
    snprintf(buf, sizeof(buf), "%s%s", biyuanbo_lunar_gan[ly.ganIndex + 1],
             biyuanbo_lunar_zhi[ly.zhiIndex + 1]);
    add_assoc_string(return_value, "ganZhi", buf);
    add_assoc_long(return_value, "leapMonth", ly.leapMonth);
    add_assoc_long(return_value, "dayCount", ly.dayCount);

    array_init(&months);
    for (i = 0; i < ly.monthCount; i++) {
        zval m;
        array_init(&m);
        add_assoc_long(&m, "year", ly.months[i].year);
        add_assoc_long(&m, "month", ly.months[i].month);
        add_assoc_long(&m, "dayCount", ly.months[i].dayCount);
        add_assoc_long(&m, "index", ly.months[i].index);
        add_assoc_double(&m, "firstJulianDay", ly.months[i].firstJulianDay);
        add_next_index_zval(&months, &m);
    }
    add_assoc_zval(return_value, "months", &months);

    array_init(&jie_qi);
    for (i = 0; i < 31; i++) {
        char name[32];
        convert_jie_qi_name(biyuanbo_lunar_jie_qi_in_use[i], name, sizeof(name));
        biyuanbo_lunar_format_jd(ly.jieQiJulianDays[i], buf, sizeof(buf));
        add_assoc_string(&jie_qi, name, buf);
    }
    add_assoc_zval(return_value, "jieQi", &jie_qi);
}

PHP_FUNCTION(biyuanbo_jie_qi)
{
    zend_long year;
    biyuanbo_lunar_year_t ly;
    int i;
    char buf[64];

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_LONG(year)
    ZEND_PARSE_PARAMETERS_END();

    if (year < 1000 || year > 9999 || !biyuanbo_lunar_build_year((int) year, &ly)) {
        RETURN_FALSE;
    }
    array_init(return_value);
    for (i = 0; i < 31; i++) {
        int y, m, d, h, mi, s;
        char name[32];
        biyuanbo_solar_from_julian_day(ly.jieQiJulianDays[i], &y, &m, &d, &h, &mi, &s);
        if (y != (int) year) {
            continue;
        }
        convert_jie_qi_name(biyuanbo_lunar_jie_qi_in_use[i], name, sizeof(name));
        snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", y, m, d, h, mi, s);
        add_assoc_string(return_value, name, buf);
    }
}

ZEND_METHOD(Biyuanbo, isValidIdCard)
{
    zif_biyuanbo_is_valid_id_card(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, getIdCardInfo)
{
    zif_biyuanbo_get_id_card_info(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, fakeId)
{
    zif_biyuanbo_fake_id(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, upgradeId)
{
    zif_biyuanbo_upgrade_id(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, version)
{
    zif_biyuanbo_version(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, carNoCheck)
{
    zif_biyuanbo_car_no_check(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, isBankCard)
{
    zif_biyuanbo_is_bank_card(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, lunarFromSolar)
{
    zif_biyuanbo_lunar_from_solar(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, solarFromLunar)
{
    zif_biyuanbo_solar_from_lunar(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, lunarYearInfo)
{
    zif_biyuanbo_lunar_year_info(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Biyuanbo, jieQi)
{
    zif_biyuanbo_jie_qi(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

/* arginfo references zim_* symbols defined above, so include it after them. */
#include "biyuanbo_arginfo.h"

/* ----------------------------- module glue ---------------------------- */

static const zend_function_entry biyuanbo_functions[] = {
    PHP_FE(biyuanbo_is_valid_id_card, arginfo_biyuanbo_is_valid_id_card)
    PHP_FE(biyuanbo_get_id_card_info, arginfo_biyuanbo_get_id_card_info)
    PHP_FE(biyuanbo_fake_id, arginfo_biyuanbo_fake_id)
    PHP_FE(biyuanbo_upgrade_id, arginfo_biyuanbo_upgrade_id)
    PHP_FE(biyuanbo_version, arginfo_biyuanbo_version)
    PHP_FE(biyuanbo_car_no_check, arginfo_biyuanbo_car_no_check)
    PHP_FE(biyuanbo_is_bank_card, arginfo_biyuanbo_is_bank_card)
    PHP_FE(biyuanbo_lunar_from_solar, arginfo_biyuanbo_lunar_from_solar)
    PHP_FE(biyuanbo_solar_from_lunar, arginfo_biyuanbo_solar_from_lunar)
    PHP_FE(biyuanbo_lunar_year_info, arginfo_biyuanbo_lunar_year_info)
    PHP_FE(biyuanbo_jie_qi, arginfo_biyuanbo_jie_qi)
    PHP_FE(biyuanbo_pinyin_version, arginfo_biyuanbo_pinyin_no_args)
    PHP_FE(biyuanbo_pinyin_info, arginfo_biyuanbo_pinyin_no_args)
    PHP_FE(biyuanbo_pinyin_sentence, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_full_sentence, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_phrase, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_name, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_passport_name, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_chars, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_heteronym, arginfo_biyuanbo_pinyin_heteronym)
    PHP_FE(biyuanbo_pinyin_heteronym_as_list, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_pinyin_permalink, arginfo_biyuanbo_pinyin_permalink)
    PHP_FE(biyuanbo_pinyin_abbr, arginfo_biyuanbo_pinyin_abbr)
    PHP_FE(biyuanbo_pinyin_name_abbr, arginfo_biyuanbo_pinyin_name_abbr)
    PHP_FE(biyuanbo_pinyin_convert, arginfo_biyuanbo_pinyin_convert)
    PHP_FE(biyuanbo_pinyin_tk_convert, arginfo_biyuanbo_pinyin_tk_convert)
    PHP_FE(biyuanbo_pinyin_url_slug, arginfo_biyuanbo_pinyin_url_slug)
    PHP_FE(biyuanbo_pinyin_add_custom, arginfo_biyuanbo_pinyin_add_custom)
    PHP_FE(biyuanbo_pinyin_clear_custom, arginfo_biyuanbo_pinyin_void)
    PHP_FE(biyuanbo_pinyin_to_simplified, arginfo_biyuanbo_pinyin_str)
    PHP_FE(biyuanbo_pinyin_to_traditional, arginfo_biyuanbo_pinyin_str)
    PHP_FE(biyuanbo_pinyin_is_chinese, arginfo_biyuanbo_pinyin_bool)
    PHP_FE(biyuanbo_pinyin_has_chinese, arginfo_biyuanbo_pinyin_bool)
    PHP_FE(biyuanbo_pinyin_split_chars, arginfo_biyuanbo_pinyin_simple)
    PHP_FE(biyuanbo_isbn_parse, arginfo_biyuanbo_isbn_array)
    PHP_FE(biyuanbo_isbn_validate, arginfo_biyuanbo_isbn_bool)
    PHP_FE(biyuanbo_isbn_validate_format, arginfo_biyuanbo_isbn_bool)
    PHP_FE(biyuanbo_isbn_normalize, arginfo_biyuanbo_isbn_str)
    PHP_FE(biyuanbo_isbn_format, arginfo_biyuanbo_isbn_str)
    PHP_FE(biyuanbo_isbn_to10, arginfo_biyuanbo_isbn_str)
    PHP_FE(biyuanbo_isbn_to13, arginfo_biyuanbo_isbn_str)
    PHP_FE(biyuanbo_isbn_parts, arginfo_biyuanbo_isbn_array)
    PHP_FE(biyuanbo_isbn_group, arginfo_biyuanbo_isbn_array)
    PHP_FE(biyuanbo_isbn_group_name_zh, arginfo_biyuanbo_isbn_name_zh)
    PHP_FE(biyuanbo_isbn_groups, arginfo_biyuanbo_isbn_no_args)
    PHP_FE(biyuanbo_isbn_info, arginfo_biyuanbo_isbn_no_args)
    PHP_FE(biyuanbo_isbn_equal, arginfo_biyuanbo_isbn_equal)
    PHP_FE_END
};

PHP_INI_BEGIN()
    PHP_INI_ENTRY("biyuanbo.pinyin_data_file", "", PHP_INI_SYSTEM, NULL)
    PHP_INI_ENTRY("biyuanbo.isbn_data_file", "", PHP_INI_SYSTEM, NULL)
PHP_INI_END()

PHP_GINIT_FUNCTION(biyuanbo)
{
#if defined(COMPILE_DL_BIYUANBO) && defined(ZTS)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif
    ZVAL_UNDEF(&biyuanbo_globals->custom_map);
}

PHP_RINIT_FUNCTION(biyuanbo)
{
#if defined(COMPILE_DL_BIYUANBO) && defined(ZTS)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif
    ZVAL_UNDEF(&BIYUANBO_G(custom_map));
    return SUCCESS;
}

PHP_RSHUTDOWN_FUNCTION(biyuanbo)
{
    zval_ptr_dtor(&BIYUANBO_G(custom_map));
    ZVAL_UNDEF(&BIYUANBO_G(custom_map));
    return SUCCESS;
}

PHP_GSHUTDOWN_FUNCTION(biyuanbo)
{
    /* 请求级 custom_map 已在 RSHUTDOWN 释放；此处不能再访问请求堆 */
    ZVAL_UNDEF(&biyuanbo_globals->custom_map);
}

PHP_MINIT_FUNCTION(biyuanbo)
{
    zend_class_entry ce;

    REGISTER_INI_ENTRIES();
    biyuanbo_pinyin_minit();

    REGISTER_STRING_CONSTANT("BIYUANBO_VERSION", PHP_BIYUANBO_VERSION,
                             CONST_CS | CONST_PERSISTENT);

    INIT_CLASS_ENTRY(ce, "Biyuanbo", class_Biyuanbo_methods);
    biyuanbo_ce = zend_register_internal_class(&ce);
    biyuanbo_ce->ce_flags |= ZEND_ACC_FINAL;

    return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(biyuanbo)
{
    biyuanbo_pinyin_mshutdown();
    UNREGISTER_INI_ENTRIES();
    return SUCCESS;
}

PHP_MINFO_FUNCTION(biyuanbo)
{
    char counts[64];

    php_info_print_table_start();
    php_info_print_table_header(2, "biyuanbo support", "enabled");
    php_info_print_table_row(2, "Version", PHP_BIYUANBO_VERSION);
    php_info_print_table_row(2, "Upstream data", "www.biyuanbo.com");
    snprintf(counts, sizeof(counts), "%zu", biyuanbo_address_codes_count);
    php_info_print_table_row(2, "Address codes", counts);
    snprintf(counts, sizeof(counts), "%zu", biyuanbo_timeline_entries_count);
    php_info_print_table_row(2, "Timeline entries", counts);
    php_info_print_table_row(2, "Lunar upstream", "6tail/tyme4php 1.5.4 (MIT)");
    biyuanbo_pinyin_minfo();
    php_info_print_table_end();
    DISPLAY_INI_ENTRIES();
}

zend_module_entry biyuanbo_module_entry = {
    STANDARD_MODULE_HEADER,
    PHP_BIYUANBO_EXTNAME,
    biyuanbo_functions,
    PHP_MINIT(biyuanbo),
    PHP_MSHUTDOWN(biyuanbo),
    PHP_RINIT(biyuanbo),
    PHP_RSHUTDOWN(biyuanbo),
    PHP_MINFO(biyuanbo),
    PHP_BIYUANBO_VERSION,
    PHP_MODULE_GLOBALS(biyuanbo),
    PHP_GINIT(biyuanbo),
    PHP_GSHUTDOWN(biyuanbo),
    NULL,
    STANDARD_MODULE_PROPERTIES_EX
};

#ifdef COMPILE_DL_BIYUANBO
# ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
# endif
ZEND_GET_MODULE(biyuanbo)
#endif
