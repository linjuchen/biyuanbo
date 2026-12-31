--TEST--
biyuanbo module load and API surface
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
var_dump(extension_loaded('biyuanbo'));
var_dump(BIYUANBO_VERSION);
var_dump(class_exists('Biyuanbo'));
$required = [
    'biyuanbo_is_valid_id_card',
    'biyuanbo_get_id_card_info',
    'biyuanbo_fake_id',
    'biyuanbo_upgrade_id',
    'biyuanbo_version',
    'biyuanbo_car_no_check',
    'biyuanbo_is_bank_card',
    'biyuanbo_lunar_from_solar',
    'biyuanbo_solar_from_lunar',
    'biyuanbo_lunar_year_info',
    'biyuanbo_jie_qi',
    'biyuanbo_pinyin_version',
    'biyuanbo_pinyin_info',
    'biyuanbo_pinyin_sentence',
    'biyuanbo_pinyin_full_sentence',
    'biyuanbo_pinyin_phrase',
    'biyuanbo_pinyin_name',
    'biyuanbo_pinyin_passport_name',
    'biyuanbo_pinyin_chars',
    'biyuanbo_pinyin_heteronym',
    'biyuanbo_pinyin_heteronym_as_list',
    'biyuanbo_pinyin_permalink',
    'biyuanbo_pinyin_abbr',
    'biyuanbo_pinyin_name_abbr',
    'biyuanbo_pinyin_convert',
    'biyuanbo_pinyin_tk_convert',
    'biyuanbo_pinyin_url_slug',
    'biyuanbo_pinyin_add_custom',
    'biyuanbo_pinyin_clear_custom',
    'biyuanbo_pinyin_to_simplified',
    'biyuanbo_pinyin_to_traditional',
    'biyuanbo_pinyin_is_chinese',
    'biyuanbo_pinyin_has_chinese',
    'biyuanbo_pinyin_split_chars',
    'biyuanbo_isbn_parse',
    'biyuanbo_isbn_validate',
    'biyuanbo_isbn_validate_format',
    'biyuanbo_isbn_normalize',
    'biyuanbo_isbn_format',
    'biyuanbo_isbn_to10',
    'biyuanbo_isbn_to13',
    'biyuanbo_isbn_parts',
    'biyuanbo_isbn_group',
    'biyuanbo_isbn_group_name_zh',
    'biyuanbo_isbn_groups',
    'biyuanbo_isbn_info',
    'biyuanbo_isbn_equal',
];
var_dump(count($required));
var_dump(count(array_filter($required, 'function_exists')));
$v = new Biyuanbo();
var_dump($v->version());
ob_start();
phpinfo(INFO_MODULES);
$info = ob_get_clean();
var_dump(str_contains($info, 'www.biyuanbo.com'));
var_dump(str_contains($info, '6tail/tyme4php 1.5.4'));
var_dump(str_contains($info, 'Pinyin dictionary loaded => yes'));
var_dump(str_contains($info, 'ISBN data loaded => yes'));
?>
--EXPECT--
bool(true)
string(5) "1.4.1"
bool(true)
int(47)
int(47)
string(5) "1.4.1"
bool(true)
bool(true)
bool(true)
bool(true)
