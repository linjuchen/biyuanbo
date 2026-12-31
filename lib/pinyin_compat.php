<?php
/**
 * 面向三个上游包的类 API 兼容层。
 *
 * 底层全部调用 PHP 扩展提供的 pinyin_* 函数（扩展未加载时自动使用纯 PHP 回退实现）。
 * 引入方式：require_once __DIR__ . '/pinyin_compat.php';
 */

declare(strict_types=1);

namespace Biyuanbo;

use ArrayAccess;
use JsonSerializable;
use Stringable;

enum ToneStyle: string
{
    case SYMBOL = 'symbol';
    case NUMBER = 'number';
    case NONE   = 'none';
}

class Collection implements ArrayAccess, JsonSerializable, Stringable
{
    public function __construct(private array $items = []) {}

    public function join(string $separator = ' '): string
    {
        return implode($separator, array_map(
            static fn ($item) => is_array($item) ? '[' . implode(', ', $item) . ']' : $item,
            $this->items
        ));
    }

    public function map(callable $callback): self
    {
        return new self(array_map($callback, $this->all()));
    }

    public function all(): array
    {
        return $this->items;
    }

    public function toArray(): array
    {
        return $this->items;
    }

    public function toJson(int $options = 0): string
    {
        return json_encode($this->all(), $options | JSON_THROW_ON_ERROR);
    }

    public function __toString(): string
    {
        return $this->join();
    }

    public function offsetExists(mixed $offset): bool
    {
        return isset($this->items[$offset]);
    }

    public function offsetGet(mixed $offset): mixed
    {
        return $this->items[$offset] ?? null;
    }

    public function offsetSet(mixed $offset, mixed $value): void
    {
        if ($offset === null) {
            $this->items[] = $value;
        } else {
            $this->items[$offset] = $value;
        }
    }

    public function offsetUnset(mixed $offset): void
    {
        unset($this->items[$offset]);
    }

    public function jsonSerialize(): array
    {
        return $this->items;
    }
}

/** 兼容 overtrue/pinyin 的静态 API */
class Pinyin
{
    public static function sentence(string $text, string|ToneStyle $toneStyle = ToneStyle::SYMBOL): Collection
    {
        return new Collection(\biyuanbo_pinyin_sentence($text, self::style($toneStyle)));
    }

    public static function fullSentence(string $text, string|ToneStyle $toneStyle = ToneStyle::SYMBOL): Collection
    {
        return new Collection(\biyuanbo_pinyin_full_sentence($text, self::style($toneStyle)));
    }

    public static function phrase(string $text, string|ToneStyle $toneStyle = ToneStyle::SYMBOL): Collection
    {
        return new Collection(\biyuanbo_pinyin_phrase($text, self::style($toneStyle)));
    }

    public static function name(string $name, string|ToneStyle $toneStyle = ToneStyle::SYMBOL): Collection
    {
        return new Collection(\biyuanbo_pinyin_name($name, self::style($toneStyle)));
    }

    public static function passportName(string $name, string|ToneStyle $toneStyle = ToneStyle::NONE): Collection
    {
        return new Collection(\biyuanbo_pinyin_passport_name($name, self::style($toneStyle)));
    }

    public static function chars(string $text, string|ToneStyle $toneStyle = ToneStyle::SYMBOL): Collection
    {
        return new Collection(\biyuanbo_pinyin_chars($text, self::style($toneStyle)));
    }

    public static function heteronym(string $text, string|ToneStyle $toneStyle = ToneStyle::SYMBOL, bool $asList = false): Collection
    {
        return new Collection(\biyuanbo_pinyin_heteronym($text, self::style($toneStyle), $asList));
    }

    public static function heteronymAsList(string $text, string|ToneStyle $toneStyle = ToneStyle::SYMBOL): Collection
    {
        return new Collection(\biyuanbo_pinyin_heteronym_as_list($text, self::style($toneStyle)));
    }

    public static function permalink(string $text, string $delimiter = '-'): string
    {
        return \biyuanbo_pinyin_permalink($text, $delimiter);
    }

    public static function abbr(string $text, bool $asName = false, bool $preserveEnglishWords = false): Collection
    {
        return new Collection(\biyuanbo_pinyin_abbr($text, $asName, $preserveEnglishWords));
    }

    public static function nameAbbr(string $text): Collection
    {
        return new Collection(\biyuanbo_pinyin_name_abbr($text));
    }

    public static function convert(string $text, array $options = []): Collection|string
    {
        $result = \biyuanbo_pinyin_convert($text, $options);
        return is_string($result) ? $result : new Collection($result);
    }

    private static function style(string|ToneStyle $style): string
    {
        return $style instanceof ToneStyle ? $style->value : $style;
    }
}

/** 兼容 tekintian/pinyin 的 PinyinConverter API */
class Converter
{
    public function __construct(private array $config = []) {}

    public function convert(string $text, string $separator = ' ', bool $withTone = false, array|string $specialChar = []): string
    {
        return \biyuanbo_pinyin_tk_convert($text, $separator, $withTone, $specialChar);
    }

    public function getUrlSlug(string $text, string $separator = '-'): string
    {
        return \biyuanbo_pinyin_url_slug($text, $separator);
    }

    public function addCustomPinyin(string $char, string|array $pinyin, bool $withTone = false): bool
    {
        return \biyuanbo_pinyin_add_custom($char, $pinyin);
    }

    public function clearCache(): void
    {
        \biyuanbo_pinyin_clear_custom();
    }
}

/** 兼容 hanson/chinese 的 Chinese API */
class Chinese
{
    public static function simplified(string $text): string
    {
        return \biyuanbo_pinyin_to_simplified($text);
    }

    public static function traditional(string $text): string
    {
        return \biyuanbo_pinyin_to_traditional($text);
    }

    public static function toArray(string $text): array
    {
        return \biyuanbo_pinyin_split_chars($text);
    }

    public static function isChinese(string $text): bool
    {
        return \biyuanbo_pinyin_is_chinese($text);
    }

    public static function hasChinese(string $text): bool
    {
        return \biyuanbo_pinyin_has_chinese($text);
    }
}
