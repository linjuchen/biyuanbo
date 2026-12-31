<?php
/**
 * ISBN 纯 PHP 回退实现：当 pinyin C 扩展未加载时，读取同一份 data/isbn_data.bin，
 * 提供与 C 实现一致的 isbn_* 函数（含英文组名的中文翻译字段）。
 *
 * 若扩展已加载，本文件不定义任何函数，零开销。
 */

declare(strict_types=1);

namespace BiyuanboFallback\Isbn {

    final class Engine
    {
        public static ?string $blob = null;
        public static array $head = [];
        public static int $ruleBase = 0;
        public static int $poolBase = 0;

        public static function init(): void
        {
            if (self::$blob !== null) {
                return;
            }
            $paths = [];
            if ($ini = ini_get('biyuanbo.isbn_data_file')) {
                $paths[] = $ini;
            }
            if ($env = getenv('ISBN_DATA_FILE')) {
                $paths[] = $env;
            }
            $paths[] = __DIR__ . '/../data/isbn_data.bin';
            $paths[] = __DIR__ . '/data/isbn_data.bin';
            foreach ($paths as $path) {
                if ($path && is_file($path)) {
                    $blob = file_get_contents($path);
                    if ($blob !== false && substr($blob, 0, 4) === 'ISBN') {
                        self::$blob = $blob;
                        break;
                    }
                }
            }
            if (self::$blob === null) {
                throw new \RuntimeException('pinyin: data/isbn_data.bin not found');
            }
            self::$head = unpack(
                'a4magic/Vver/Vhsize/Vflags/Vgroups/Vrules/Vnames/Vpool/Vgc/Vvic/Vmaxlen/Vr1/Vr2/Vr3/Vr4',
                substr(self::$blob, 0, 64)
            );
            self::$ruleBase = 64 + self::$head['groups'] * 24;
            self::$poolBase = self::$ruleBase + self::$head['rules'] * 12;
        }

        public static function str(int $off): string
        {
            $end = strpos(self::$blob, "\0", self::$poolBase + $off);
            return substr(self::$blob, self::$poolBase + $off, $end - self::$poolBase - $off);
        }

        public static function group(int $i): array
        {
            $g = unpack('Ve/Vi/Vn/Vz/Vs/Vc', substr(self::$blob, 64 + $i * 24, 24));
            return [
                'prefix' => self::str($g['e']),
                'identifier' => self::str($g['i']),
                'name' => self::str($g['n']),
                'name_zh' => self::str($g['z']),
                'rule_start' => $g['s'],
                'rule_count' => $g['c'],
            ];
        }

        public static function groups(): array
        {
            $out = [];
            for ($i = 0; $i < self::$head['groups']; $i++) {
                $out[] = self::group($i);
            }
            return $out;
        }

        public static function rule(int $i): array
        {
            $r = unpack('Vl/Vs/Ve', substr(self::$blob, self::$ruleBase + $i * 12, 12));
            return [
                'length' => $r['l'],
                'start' => self::str($r['s']),
                'end' => self::str($r['e']),
            ];
        }

        public static function check10(string $s9): string
        {
            $sum = 0;
            for ($i = 0; $i < 9; $i++) {
                $sum += (int)$s9[$i] * (1 + $i);
            }
            $sum %= 11;
            return $sum === 10 ? 'X' : (string)$sum;
        }

        public static function check13(string $s12): string
        {
            $sum = 0;
            for ($i = 0; $i < 12; $i++) {
                $sum += (int)$s12[$i] * (1 + 2 * ($i % 2));
            }
            return (string)((10 - ($sum % 10)) % 10);
        }

        /** 与 C 实现 isbn_analyze 完全等价；格式/校验位不合法返回 null */
        public static function analyze(string $in): ?array
        {
            self::init();
            // 7-bit ASCII 检查
            if (preg_match('/^[\x00-\x7f]*$/', $in) !== 1) {
                return null;
            }
            $clean = preg_replace('/[^0-9a-zA-Z]/', '', $in);
            $clean = strtoupper($clean);
            $len = strlen($clean);
            if ($len === 0) {
                return null;
            }

            $res = [
                'is10' => false,
                'raw' => '',
                'isbn10' => '',
                'isbn13' => '',
                'convertible_to10' => false,
                'group' => null,
                'parts' => null,
                'formatted' => '',
            ];

            if ($len === 13 && preg_match('/^97[89][0-9]{10}$/', $clean) === 1) {
                if ($clean[12] !== self::check13(substr($clean, 0, 12))) {
                    return null;
                }
                $res['raw'] = $clean;
                $res['isbn13'] = $clean;
                $res['convertible_to10'] = str_starts_with($clean, '978');
                if ($res['convertible_to10']) {
                    $s9 = substr($clean, 3, 9);
                    $res['isbn10'] = $s9 . self::check10($s9);
                }
                $prefix = substr($clean, 0, 3);
                $digits = substr($clean, 3);
            } elseif ($len === 10 && preg_match('/^[0-9]{9}[0-9X]$/', $clean) === 1) {
                if ($clean[9] !== self::check10(substr($clean, 0, 9))) {
                    return null;
                }
                $res['is10'] = true;
                $res['convertible_to10'] = true;
                $res['raw'] = $clean;
                $res['isbn10'] = $clean;
                $s12 = '978' . substr($clean, 0, 9);
                $res['isbn13'] = $s12 . self::check13($s12);
                $prefix = '978';
                $digits = $clean;
            } else {
                return null;
            }

            foreach (self::groups() as $g) {
                if ($g['prefix'] !== $prefix) {
                    continue;
                }
                $ident = $g['identifier'];
                $glen = strlen($ident);
                if (substr($digits, 0, $glen) !== $ident) {
                    continue;
                }
                $res['group'] = $g;
                for ($r = $g['rule_start']; $r < $g['rule_start'] + $g['rule_count']; $r++) {
                    $rule = self::rule($r);
                    $rlen = $rule['length'];
                    if ($glen + $rlen > 10) {
                        continue;
                    }
                    $rangeValue = substr($digits, $glen, $rlen);
                    if (strcmp($rangeValue, $rule['start']) < 0 || strcmp($rangeValue, $rule['end']) > 0) {
                        continue;
                    }
                    $tail = substr($digits, $glen + $rlen, 10 - $glen - $rlen - 1);
                    $check = substr($digits, 9, 1);
                    $res['parts'] = $res['is10']
                        ? [$ident, $rangeValue, $tail, $check]
                        : [$prefix, $ident, $rangeValue, $tail, $check];
                    break;
                }
                break;
            }
            $res['formatted'] = $res['parts'] !== null ? implode('-', $res['parts']) : $res['raw'];
            return $res;
        }

        public static function toArray(?array $res): array
        {
            $g = $res['group'];
            $parts = $res['parts'];
            $is10 = $res['is10'];
            return [
                'valid' => $parts !== null,
                'valid_registration_group' => $g !== null,
                'is10' => $is10,
                'is13' => !$is10,
                'convertible_to10' => $res['convertible_to10'],
                'isbn' => $res['raw'],
                'formatted' => $res['formatted'],
                'isbn10' => $res['isbn10'],
                'isbn13' => $res['isbn13'],
                'check_digit' => substr($res['raw'], -1),
                'parts' => $parts,
                'publisher_identifier' => $parts !== null ? $parts[$is10 ? 1 : 2] : null,
                'title_identifier' => $parts !== null ? $parts[$is10 ? 2 : 3] : null,
                'registration_group' => $g !== null ? [
                    'prefix' => $g['prefix'],
                    'identifier' => $g['identifier'],
                    'code' => $g['prefix'] . '-' . $g['identifier'],
                    'name' => $g['name'],
                    'name_zh' => $g['name_zh'],
                ] : null,
                'registration_group_name' => $g['name'] ?? null,
                'registration_group_name_zh' => $g['name_zh'] ?? null,
            ];
        }
    }
}

namespace {
    if (!extension_loaded('biyuanbo')) {

    function biyuanbo_isbn_parse(string $isbn): ?array
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        return $res === null ? null : \BiyuanboFallback\Isbn\Engine::toArray($res);
    }

    function biyuanbo_isbn_validate(string $isbn): bool
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        return $res !== null && $res['parts'] !== null;
    }

    function biyuanbo_isbn_validate_format(string $isbn): bool
    {
        return \BiyuanboFallback\Isbn\Engine::analyze($isbn) !== null;
    }

    function biyuanbo_isbn_normalize(string $isbn): ?string
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        return $res['raw'] ?? null;
    }

    function biyuanbo_isbn_format(string $isbn): ?string
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        return $res['formatted'] ?? null;
    }

    function biyuanbo_isbn_to10(string $isbn): ?string
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        if ($res === null || $res['isbn10'] === '') {
            return null;
        }
        return $res['isbn10'];
    }

    function biyuanbo_isbn_to13(string $isbn): ?string
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        return $res['isbn13'] ?? null;
    }

    function biyuanbo_isbn_parts(string $isbn): ?array
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        return $res['parts'] ?? null;
    }

    function biyuanbo_isbn_group(string $isbn): ?array
    {
        $res = \BiyuanboFallback\Isbn\Engine::analyze($isbn);
        if ($res === null || $res['group'] === null) {
            return null;
        }
        $g = $res['group'];
        return [
            'prefix' => $g['prefix'],
            'identifier' => $g['identifier'],
            'code' => $g['prefix'] . '-' . $g['identifier'],
            'name' => $g['name'],
            'name_zh' => $g['name_zh'],
        ];
    }

    function biyuanbo_isbn_group_name_zh(string $name): string
    {
        foreach (\BiyuanboFallback\Isbn\Engine::groups() as $g) {
            if ($g['name'] === $name) {
                return $g['name_zh'];
            }
        }
        return $name;
    }

    function biyuanbo_isbn_groups(): array
    {
        $out = [];
        foreach (\BiyuanboFallback\Isbn\Engine::groups() as $g) {
            $out[] = [
                'prefix' => $g['prefix'],
                'identifier' => $g['identifier'],
                'code' => $g['prefix'] . '-' . $g['identifier'],
                'name' => $g['name'],
                'name_zh' => $g['name_zh'],
            ];
        }
        return $out;
    }

    function biyuanbo_isbn_info(): array
    {
        \BiyuanboFallback\Isbn\Engine::init();
        return [
            'data_file' => __DIR__ . '/../data/isbn_data.bin',
            'groups' => \BiyuanboFallback\Isbn\Engine::$head['groups'],
            'rules' => \BiyuanboFallback\Isbn\Engine::$head['rules'],
            'names' => \BiyuanboFallback\Isbn\Engine::$head['names'],
            'group_count' => \BiyuanboFallback\Isbn\Engine::$head['gc'],
            'valid_isbn_count' => \BiyuanboFallback\Isbn\Engine::$head['vic'],
        ];
    }

    function biyuanbo_isbn_equal(string $a, string $b): bool
    {
        $ia = \BiyuanboFallback\Isbn\Engine::analyze($a);
        $ib = \BiyuanboFallback\Isbn\Engine::analyze($b);
        return $ia !== null && $ib !== null && $ia['isbn13'] === $ib['isbn13'];
    }
    }
}
