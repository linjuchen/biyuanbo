/* This is a generated file, edit the .stub.php file instead.
 * Stub hash: auto-generated for biyuanbo 1.4.1
 */

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_is_valid_id_card, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, id, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, strictMode, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_biyuanbo_get_id_card_info, 0, 1, MAY_BE_ARRAY | MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, id, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, strictMode, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_fake_id, 0, 0, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, isEighteen, _IS_BOOL, 0, "true")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, address, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_MASK(0, birthday, MAY_BE_STRING | MAY_BE_LONG | MAY_BE_NULL, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, sex, IS_LONG, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_biyuanbo_upgrade_id, 0, 1, MAY_BE_STRING | MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, id, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_version, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_car_no_check, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, car_no, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_is_bank_card, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, card_number, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_biyuanbo_lunar_from_solar, 0, 3, MAY_BE_ARRAY | MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, year, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, month, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, day, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, hour, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, minute, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, second, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_biyuanbo_solar_from_lunar, 0, 3, MAY_BE_ARRAY | MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, year, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, month, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, day, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, hour, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, minute, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, second, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_biyuanbo_lunar_year_info, 0, 1, MAY_BE_ARRAY | MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, year, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_biyuanbo_jie_qi, 0, 1, MAY_BE_ARRAY | MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, year, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_Biyuanbo_isValidIdCard arginfo_biyuanbo_is_valid_id_card
#define arginfo_class_Biyuanbo_getIdCardInfo arginfo_biyuanbo_get_id_card_info
#define arginfo_class_Biyuanbo_fakeId arginfo_biyuanbo_fake_id
#define arginfo_class_Biyuanbo_upgradeId arginfo_biyuanbo_upgrade_id
#define arginfo_class_Biyuanbo_version arginfo_biyuanbo_version
#define arginfo_class_Biyuanbo_carNoCheck arginfo_biyuanbo_car_no_check
#define arginfo_class_Biyuanbo_isBankCard arginfo_biyuanbo_is_bank_card
#define arginfo_class_Biyuanbo_lunarFromSolar arginfo_biyuanbo_lunar_from_solar
#define arginfo_class_Biyuanbo_solarFromLunar arginfo_biyuanbo_solar_from_lunar
#define arginfo_class_Biyuanbo_lunarYearInfo arginfo_biyuanbo_lunar_year_info
#define arginfo_class_Biyuanbo_jieQi arginfo_biyuanbo_jie_qi

static const zend_function_entry class_Biyuanbo_methods[] = {
	ZEND_ME(Biyuanbo, isValidIdCard, arginfo_class_Biyuanbo_isValidIdCard, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, getIdCardInfo, arginfo_class_Biyuanbo_getIdCardInfo, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, fakeId, arginfo_class_Biyuanbo_fakeId, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, upgradeId, arginfo_class_Biyuanbo_upgradeId, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, version, arginfo_class_Biyuanbo_version, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, carNoCheck, arginfo_class_Biyuanbo_carNoCheck, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, isBankCard, arginfo_class_Biyuanbo_isBankCard, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, lunarFromSolar, arginfo_class_Biyuanbo_lunarFromSolar, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, solarFromLunar, arginfo_class_Biyuanbo_solarFromLunar, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, lunarYearInfo, arginfo_class_Biyuanbo_lunarYearInfo, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_ME(Biyuanbo, jieQi, arginfo_class_Biyuanbo_jieQi, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	ZEND_FE_END
};

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_simple, 0, 1, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_INFO_WITH_DEFAULT_VALUE(0, toneStyle, "\"symbol\"")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_heteronym, 0, 1, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_INFO_WITH_DEFAULT_VALUE(0, toneStyle, "\"symbol\"")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, asList, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_permalink, 0, 1, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, delimiter, IS_STRING, 0, "\"-\"")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_abbr, 0, 1, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, asName, _IS_BOOL, 0, "false")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, preserveEnglishWords, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_name_abbr, 0, 1, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_biyuanbo_pinyin_convert, 0, 0, 1)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_INFO_WITH_DEFAULT_VALUE(0, options, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_tk_convert, 0, 1, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, separator, IS_STRING, 0, "\" \"")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, withTone, _IS_BOOL, 0, "false")
    ZEND_ARG_INFO_WITH_DEFAULT_VALUE(0, specialChar, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_url_slug, 0, 1, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, separator, IS_STRING, 0, "\"-\"")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_add_custom, 0, 2, _IS_BOOL, 0)
    ZEND_ARG_TYPE_INFO(0, key, IS_STRING, 0)
    ZEND_ARG_INFO(0, pinyin)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_void, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_str, 0, 1, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_pinyin_bool, 0, 1, _IS_BOOL, 0)
    ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_biyuanbo_pinyin_no_args, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_isbn_str, 0, 1, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, isbn, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_isbn_bool, 0, 1, _IS_BOOL, 0)
    ZEND_ARG_TYPE_INFO(0, isbn, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_isbn_array, 0, 1, IS_ARRAY, 1)
    ZEND_ARG_TYPE_INFO(0, isbn, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_isbn_equal, 0, 2, _IS_BOOL, 0)
    ZEND_ARG_TYPE_INFO(0, a, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, b, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_isbn_name_zh, 0, 1, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, name, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_biyuanbo_isbn_no_args, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()
