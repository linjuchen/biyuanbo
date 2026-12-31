<?php

/** @generate-class-entries */

final class Biyuanbo
{
    public static function isValidIdCard(string $id, bool $strictMode = false): bool {}

    public static function getIdCardInfo(string $id, bool $strictMode = false): array|false {}

    public static function fakeId(bool $isEighteen = true, ?string $address = null, string|int|null $birthday = null, ?int $sex = null): string {}

    public static function upgradeId(string $id): string|false {}

    public static function version(): string {}

    public static function carNoCheck(string $car_no): bool {}

    public static function isBankCard(string $card_number): bool {}

    public static function lunarFromSolar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false {}

    public static function solarFromLunar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false {}

    public static function lunarYearInfo(int $year): array|false {}

    public static function jieQi(int $year): array|false {}
}

function biyuanbo_is_valid_id_card(string $id, bool $strictMode = false): bool {}

function biyuanbo_get_id_card_info(string $id, bool $strictMode = false): array|false {}

function biyuanbo_fake_id(bool $isEighteen = true, ?string $address = null, string|int|null $birthday = null, ?int $sex = null): string {}

function biyuanbo_upgrade_id(string $id): string|false {}

function biyuanbo_version(): string {}

function biyuanbo_car_no_check(string $car_no): bool {}

function biyuanbo_is_bank_card(string $card_number): bool {}

function biyuanbo_lunar_from_solar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false {}

function biyuanbo_solar_from_lunar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false {}

function biyuanbo_lunar_year_info(int $year): array|false {}

function biyuanbo_jie_qi(int $year): array|false {}

const BIYUANBO_VERSION = '1.4.1';

function biyuanbo_pinyin_version(): mixed {}

function biyuanbo_pinyin_info(): mixed {}

function biyuanbo_pinyin_sentence(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_full_sentence(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_phrase(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_name(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_passport_name(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_chars(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_heteronym(string $text, $toneStyle = 'symbol', bool $asList = false): array  {}

function biyuanbo_pinyin_heteronym_as_list(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_pinyin_permalink(string $text, string $delimiter = '-'): string  {}

function biyuanbo_pinyin_abbr(string $text, bool $asName = false, bool $preserveEnglishWords = false): array  {}

function biyuanbo_pinyin_name_abbr(string $text): array  {}

function biyuanbo_pinyin_convert(string $text, $options = []): mixed {}

function biyuanbo_pinyin_tk_convert(string $text, string $separator = ' ', bool $withTone = false, $specialChar = []): string  {}

function biyuanbo_pinyin_url_slug(string $text, string $separator = '-'): string  {}

function biyuanbo_pinyin_add_custom(string $key, $pinyin): bool  {}

function biyuanbo_pinyin_clear_custom(): void  {}

function biyuanbo_pinyin_to_simplified(string $text): string  {}

function biyuanbo_pinyin_to_traditional(string $text): string  {}

function biyuanbo_pinyin_is_chinese(string $text): bool  {}

function biyuanbo_pinyin_has_chinese(string $text): bool  {}

function biyuanbo_pinyin_split_chars(string $text, $toneStyle = 'symbol'): array  {}

function biyuanbo_isbn_parse(string $isbn): ?array  {}

function biyuanbo_isbn_validate(string $isbn): bool  {}

function biyuanbo_isbn_validate_format(string $isbn): bool  {}

function biyuanbo_isbn_normalize(string $isbn): ?string  {}

function biyuanbo_isbn_format(string $isbn): ?string  {}

function biyuanbo_isbn_to10(string $isbn): ?string  {}

function biyuanbo_isbn_to13(string $isbn): ?string  {}

function biyuanbo_isbn_parts(string $isbn): ?array  {}

function biyuanbo_isbn_group(string $isbn): ?array  {}

function biyuanbo_isbn_group_name_zh(string $name): string  {}

function biyuanbo_isbn_groups(): array  {}

function biyuanbo_isbn_info(): array  {}

function biyuanbo_isbn_equal(string $a, string $b): bool  {}
