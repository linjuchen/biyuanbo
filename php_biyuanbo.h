/*
  +----------------------------------------------------------------------+
  | biyuanbo PHP extension                                    |
  +----------------------------------------------------------------------+
  | Port of https://github.com/jxlwqq/id-validator (MIT License)         |
  +----------------------------------------------------------------------+
*/

#ifndef PHP_BIYUANBO_H
#define PHP_BIYUANBO_H

extern zend_module_entry biyuanbo_module_entry;
#define phpext_biyuanbo_ptr &biyuanbo_module_entry

#define PHP_BIYUANBO_VERSION "1.4.0"
#define PHP_BIYUANBO_EXTNAME "biyuanbo"

#ifdef PHP_WIN32
# define PHP_BIYUANBO_API __declspec(dllexport)
#elif defined(__GNUC__) && __GNUC__ >= 4
# define PHP_BIYUANBO_API __attribute__((visibility("default")))
#else
# define PHP_BIYUANBO_API
#endif

#ifdef ZTS
#include "TSRM.h"
#endif

PHP_MINIT_FUNCTION(biyuanbo);
PHP_MSHUTDOWN_FUNCTION(biyuanbo);
PHP_MINFO_FUNCTION(biyuanbo);

PHP_FUNCTION(biyuanbo_is_valid_id_card);
PHP_FUNCTION(biyuanbo_get_id_card_info);
PHP_FUNCTION(biyuanbo_fake_id);
PHP_FUNCTION(biyuanbo_upgrade_id);
PHP_FUNCTION(biyuanbo_version);
PHP_FUNCTION(biyuanbo_car_no_check);
PHP_FUNCTION(biyuanbo_is_bank_card);
PHP_FUNCTION(biyuanbo_lunar_from_solar);
PHP_FUNCTION(biyuanbo_solar_from_lunar);
PHP_FUNCTION(biyuanbo_lunar_year_info);
PHP_FUNCTION(biyuanbo_jie_qi);

PHP_FUNCTION(biyuanbo_pinyin_version);
PHP_FUNCTION(biyuanbo_pinyin_info);
PHP_FUNCTION(biyuanbo_pinyin_sentence);
PHP_FUNCTION(biyuanbo_pinyin_full_sentence);
PHP_FUNCTION(biyuanbo_pinyin_phrase);
PHP_FUNCTION(biyuanbo_pinyin_name);
PHP_FUNCTION(biyuanbo_pinyin_passport_name);
PHP_FUNCTION(biyuanbo_pinyin_chars);
PHP_FUNCTION(biyuanbo_pinyin_heteronym);
PHP_FUNCTION(biyuanbo_pinyin_heteronym_as_list);
PHP_FUNCTION(biyuanbo_pinyin_permalink);
PHP_FUNCTION(biyuanbo_pinyin_abbr);
PHP_FUNCTION(biyuanbo_pinyin_name_abbr);
PHP_FUNCTION(biyuanbo_pinyin_convert);
PHP_FUNCTION(biyuanbo_pinyin_tk_convert);
PHP_FUNCTION(biyuanbo_pinyin_url_slug);
PHP_FUNCTION(biyuanbo_pinyin_add_custom);
PHP_FUNCTION(biyuanbo_pinyin_clear_custom);
PHP_FUNCTION(biyuanbo_pinyin_to_simplified);
PHP_FUNCTION(biyuanbo_pinyin_to_traditional);
PHP_FUNCTION(biyuanbo_pinyin_is_chinese);
PHP_FUNCTION(biyuanbo_pinyin_has_chinese);
PHP_FUNCTION(biyuanbo_pinyin_split_chars);
PHP_FUNCTION(biyuanbo_isbn_parse);
PHP_FUNCTION(biyuanbo_isbn_validate);
PHP_FUNCTION(biyuanbo_isbn_validate_format);
PHP_FUNCTION(biyuanbo_isbn_normalize);
PHP_FUNCTION(biyuanbo_isbn_format);
PHP_FUNCTION(biyuanbo_isbn_to10);
PHP_FUNCTION(biyuanbo_isbn_to13);
PHP_FUNCTION(biyuanbo_isbn_parts);
PHP_FUNCTION(biyuanbo_isbn_group);
PHP_FUNCTION(biyuanbo_isbn_group_name_zh);
PHP_FUNCTION(biyuanbo_isbn_groups);
PHP_FUNCTION(biyuanbo_isbn_info);
PHP_FUNCTION(biyuanbo_isbn_equal);

ZEND_BEGIN_MODULE_GLOBALS(biyuanbo)
    zval custom_map;         /* 请求级临时拼音自定义映射 (array: key => "yin jie") */
ZEND_END_MODULE_GLOBALS(biyuanbo)

ZEND_EXTERN_MODULE_GLOBALS(biyuanbo)
#define BIYUANBO_G(v) ZEND_MODULE_GLOBALS_ACCESSOR(biyuanbo, v)

#if defined(ZTS) && defined(COMPILE_DL_BIYUANBO)
ZEND_TSRMLS_CACHE_EXTERN()
#endif

#endif /* PHP_BIYUANBO_H */
