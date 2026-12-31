<?php
/**
 * 纯 PHP 回退实现：当 pinyin C 扩展未加载时，读取同一份 data/pinyin_data.bin，
 * 提供完全一致的 pinyin_* 函数。既可用于无编译环境的快速试用，也用于对照验证 C 实现。
 *
 * 若扩展已加载，本文件不定义任何函数，零开销。
 */

declare(strict_types=1);

namespace BiyuanboFallback\Pinyin {

final class Engine
{
    public static ?string $blob = null;
    public static array $heads = [];
    public static array $base = [];
    public static int $poolBase = 0;
    public static array $custom = [];
    public static array $extraCustom = [];

    public static function init(): void
    {
        if (self::$blob !== null) {
            return;
        }
        $paths = [];
        if ($ini = ini_get('biyuanbo.pinyin_data_file')) {
            $paths[] = $ini;
        }
        if ($env = getenv('PINYIN_DATA_FILE')) {
            $paths[] = $env;
        }
        $paths[] = __DIR__ . '/../data/pinyin_data.bin';
        $paths[] = __DIR__ . '/data/pinyin_data.bin';
        foreach ($paths as $path) {
            if ($path && is_file($path)) {
                $blob = file_get_contents($path);
                if ($blob !== false && substr($blob, 0, 4) === 'PYDB') {
                    self::$blob = $blob;
                    break;
                }
            }
        }
        if (self::$blob === null) {
            throw new \RuntimeException('pinyin: data/pinyin_data.bin not found');
        }
        $h = unpack('a4magic/Vver/Vhsize/Vflags/Vwords/Vchars/Vsurn/Vcustom/Vpchars/Vprules/Vs2t/Vt2s/Vpool/Vmaxw/Vmaxc/Vres', substr(self::$blob, 0, 64));
        self::$heads = $h;
        $off = 64;
        foreach (['words', 'chars', 'surn', 'custom', 'pchars', 'prules', 's2t', 't2s'] as $sec) {
            self::$base[$sec] = $off;
            $off += $h[$sec] * 16;
        }
        self::$poolBase = $off;
    }

    public static function rec(string $sec, int $i): array
    {
        return unpack('Va/Vb/Vc/Vd', substr(self::$blob, self::$base[$sec] + $i * 16, 16));
    }

    public static function str(int $off): string
    {
        $p = self::$poolBase + $off;
        $end = strpos(self::$blob, "\0", $p);
        return substr(self::$blob, $p, ($end === false ? strlen(self::$blob) : $end) - $p);
    }

    public static function findByKey(string $sec, string $key, bool $packed = false): ?array
    {
        $lo = 0;
        $hi = self::$heads[$sec];
        while ($lo < $hi) {
            $mid = $lo + intdiv($hi - $lo, 2);
            $r = self::rec($sec, $mid);
            $rlen = $packed ? ($r['c'] & 0xFFFF) : $r['c'];
            $rk = self::str($r['a']);
            $c = strcmp($rk, $key);
            if ($c < 0) {
                $lo = $mid + 1;
            } elseif ($c > 0) {
                $hi = $mid;
            } else {
                return $r;
            }
        }
        return null;
    }

    public static function lenBucket(string $sec, int $len): array
    {
        $n = self::$heads[$sec];
        $lo = 0;
        $hi = $n;
        while ($lo < $hi) {
            $mid = $lo + intdiv($hi - $lo, 2);
            if (self::rec($sec, $mid)['c'] < $len) {
                $lo = $mid + 1;
            } else {
                $hi = $mid;
            }
        }
        $first = $lo;
        $hi = $n;
        while ($lo < $hi) {
            $mid = $lo + intdiv($hi - $lo, 2);
            if (self::rec($sec, $mid)['c'] <= $len) {
                $lo = $mid + 1;
            } else {
                $hi = $mid;
            }
        }
        return [$first, $lo];
    }

    public static function findInBucket(string $sec, int $lo, int $hi, string $key): ?array
    {
        while ($lo < $hi) {
            $mid = $lo + intdiv($hi - $lo, 2);
            $c = strcmp(self::str(self::rec($sec, $mid)['a']), $key);
            if ($c < 0) {
                $lo = $mid + 1;
            } elseif ($c > 0) {
                $hi = $mid;
            } else {
                return self::rec($sec, $mid);
            }
        }
        return null;
    }

    public static function decode(string $s): array
    {
        $out = [];
        $len = strlen($s);
        for ($i = 0; $i < $len;) {
            $c = ord($s[$i]);
            $cp = 0xFFFD;
            $clen = 1;
            if ($c < 0x80) {
                $cp = $c;
            } elseif (($c & 0xE0) === 0xC0 && $i + 1 < $len && (ord($s[$i + 1]) & 0xC0) === 0x80) {
                $cp = (($c & 0x1F) << 6) | (ord($s[$i + 1]) & 0x3F);
                $clen = 2;
                if ($cp < 0x80) { $cp = 0xFFFD; $clen = 1; }
            } elseif (($c & 0xF0) === 0xE0 && $i + 2 < $len && (ord($s[$i + 1]) & 0xC0) === 0x80 && (ord($s[$i + 2]) & 0xC0) === 0x80) {
                $cp = (($c & 0x0F) << 12) | ((ord($s[$i + 1]) & 0x3F) << 6) | (ord($s[$i + 2]) & 0x3F);
                $clen = 3;
                if ($cp < 0x800 || ($cp >= 0xD800 && $cp <= 0xDFFF)) { $cp = 0xFFFD; $clen = 1; }
            } elseif (($c & 0xF8) === 0xF0 && $i + 3 < $len) {
                $cp = (($c & 0x07) << 18) | ((ord($s[$i + 1]) & 0x3F) << 12) |
                      ((ord($s[$i + 2]) & 0x3F) << 6) | (ord($s[$i + 3]) & 0x3F);
                $clen = 4;
                if ($cp < 0x10000 || $cp > 0x10FFFF) { $cp = 0xFFFD; $clen = 1; }
            }
            $out[] = ['cp' => $cp, 'off' => $i, 'len' => $clen];
            $i += $clen;
        }
        return $out;
    }

    public static function isHan(int $cp): bool
    {
        return $cp === 0x3007 ||
            ($cp >= 0x2E80 && $cp <= 0x2FFF) ||
            ($cp >= 0x3100 && $cp <= 0x312F) ||
            ($cp >= 0x31A0 && $cp <= 0x31EF) ||
            ($cp >= 0x3400 && $cp <= 0x4DBF) ||
            ($cp >= 0x4E00 && $cp <= 0x9FFF) ||
            ($cp >= 0xF900 && $cp <= 0xFAFF) ||
            ($cp >= 0x20000 && $cp <= 0x2A6DF) ||
            ($cp >= 0x2A700 && $cp <= 0x2B73F) ||
            ($cp >= 0x2B740 && $cp <= 0x2B81F) ||
            ($cp >= 0x2B820 && $cp <= 0x2CEAF) ||
            ($cp >= 0x2CEB0 && $cp <= 0x2EBEF) ||
            ($cp >= 0x30000 && $cp <= 0x3134F) ||
            ($cp >= 0x31350 && $cp <= 0x323AF) ||
            ($cp >= 0x2F800 && $cp <= 0x2FA1F);
    }

    public static function isChineseCp(int $cp): bool
    {
        return $cp >= 0x4E00 && $cp <= 0x9FA5;
    }

    public const TONE_MAP = [
        0x0251 => ['a', 5], 0x00FC => ['v', 5],
        0x0101 => ['a', 1], 0x0113 => ['e', 1], 0x012B => ['i', 1], 0x014D => ['o', 1], 0x016B => ['u', 1], 0x01D6 => ['v', 1],
        0x00E1 => ['a', 2], 0x00E9 => ['e', 2], 0x00ED => ['i', 2], 0x00F3 => ['o', 2], 0x00FA => ['u', 2], 0x01D8 => ['v', 2],
        0x01CE => ['a', 3], 0x011B => ['e', 3], 0x01D0 => ['i', 3], 0x01D2 => ['o', 3], 0x01D4 => ['u', 3], 0x01DA => ['v', 3],
        0x00E0 => ['a', 4], 0x00E8 => ['e', 4], 0x00EC => ['i', 4], 0x00F2 => ['o', 4], 0x00F9 => ['u', 4], 0x01DC => ['v', 4],
    ];

    public static function formatTone(string $tok, int $style, int $yuTo): string
    {
        if ($style === 0) {
            return $tok;
        }
        $cps = self::decode($tok);
        $out = '';
        $firstTone = 0;
        $hasMapped = false;
        foreach ($cps as $c) {
            $m = self::TONE_MAP[$c['cp']] ?? null;
            if ($m === null) {
                $out .= substr($tok, $c['off'], $c['len']);
                continue;
            }
            [$base, $tone] = $m;
            if ($base === 'v') {
                $out .= $yuTo === 1 ? 'u' : ($yuTo === 2 ? 'yu' : 'v');
            } else {
                $out .= $base;
            }
            $hasMapped = true;
            if ($firstTone === 0 && $tone !== 5) {
                $firstTone = $tone;
            }
        }
        if ($style === 2 && $hasMapped) {
            $out .= (string)($firstTone ?: 5);
        }
        return $out;
    }

    public static function convertScript(string $s, int $direction): string
    {
        self::init();
        $cps = self::decode($s);
        $sec = $direction === 1 ? 't2s' : 's2t';
        $out = '';
        foreach ($cps as $c) {
            $r = ($c['len'] === 3 && self::isHan($c['cp']))
                ? self::findByKey($sec, substr($s, $c['off'], $c['len']))
                : null;
            $out .= $r ? self::str($r['b']) : substr($s, $c['off'], $c['len']);
        }
        return $out;
    }

    public static function matchPolyphone(string $src, array $cps, int $idx): ?string
    {
        $cp = $cps[$idx]['cp'];
        $key = chr(0xE0 | (($cp >> 12) & 0x0F)) . chr(0x80 | (($cp >> 6) & 0x3F)) . chr(0x80 | ($cp & 0x3F));
        $pc = self::findByKey('pchars', $key, true);
        if (!$pc) {
            return null;
        }
        $n = count($cps);
        for ($r = 0; $r < ($pc['c'] >> 16); $r++) {
            $rule = self::rec('prules', $pc['b'] + $r);
            $type = ($rule['c'] >> 8) & 0xFF;
            $ctxLen = $rule['c'] & 0xFF;
            $ctx = self::str($rule['a']);
            $py = self::str($rule['b']);
            $ctxCpCount = count(self::decode($ctx));
            if ($type === 1 || $type === 2) {
                if ($type === 1 && $idx === 0) { continue; }
                $j = $type === 1 ? $idx - 1 : $idx + 1;
                if ($type === 1) {
                    while ($j > 0 && !self::isHan($cps[$j]['cp'])) { $j--; }
                    $found = $j < $n && self::isHan($cps[$j]['cp']);
                } else {
                    while ($j < $n && !self::isHan($cps[$j]['cp'])) { $j++; }
                    $found = $j < $n && self::isHan($cps[$j]['cp']);
                }
                if (!$found) { continue; }
                if ($found && $cps[$j]['len'] === $ctxLen && substr($src, $cps[$j]['off'], $ctxLen) === $ctx) {
                    return $py;
                }
            } elseif ($type === 3 && $ctxCpCount <= $n) {
                $startMax = min($idx, $n - $ctxCpCount);
                $startMin = max(0, $idx + 1 - $ctxCpCount);
                for ($start = $startMin; $start <= $startMax; $start++) {
                    $end = $start + $ctxCpCount;
                    $span = $cps[$end - 1]['off'] + $cps[$end - 1]['len'] - $cps[$start]['off'];
                    if ($span === $ctxLen && substr($src, $cps[$start]['off'], $ctxLen) === $ctx) {
                        return $py;
                    }
                }
            }
        }
        return null;
    }

    public static function isKeepNonHan(int $cp, array $o): bool
    {
        if ($cp < 0x80) {
            if (($cp >= ord('a') && $cp <= ord('z')) || ($cp >= ord('A') && $cp <= ord('Z')) ||
                ($cp >= ord('0') && $cp <= ord('9')) || $cp === ord('_') || $cp === ord('-')) {
                return true;
            }
            if (in_array($cp, [32, 9, 13, 10], true)) {
                return true;
            }
            return (bool)$o['keep_punctuation'];
        }
        if ($cp === 0x00A0 || ($cp >= 0x2000 && $cp <= 0x200B) || $cp === 0x2028 || $cp === 0x2029 ||
            $cp === 0x3000 || $cp === 0xFEFF ||
            ($cp >= 0x0300 && $cp <= 0x036F) || ($cp >= 0x1AB0 && $cp <= 0x1AFF) ||
            ($cp >= 0x20D0 && $cp <= 0x20FF) || ($cp >= 0xFE20 && $cp <= 0xFE2F)) {
            return true;
        }
        if (($cp >= 0x2001 && $cp <= 0x206F) || ($cp >= 0x3001 && $cp <= 0x303F) ||
            ($cp >= 0xFE10 && $cp <= 0xFE4F) || ($cp >= 0xFF01 && $cp <= 0xFF65)) {
            return (bool)$o['keep_punctuation'];
        }
        return !$o['cleanup'];
    }

    public static function lookupRuntimeCustom(array $map, string $src, array $cps, int $idx, int &$matched): ?string
    {
        $maxSpan = min(count($cps) - $idx, 8);
        for ($span = $maxSpan; $span >= 1; $span--) {
            $blen = $cps[$idx + $span - 1]['off'] + $cps[$idx + $span - 1]['len'] - $cps[$idx]['off'];
            $key = substr($src, $cps[$idx]['off'], $blen);
            if (isset($map[$key])) {
                $v = $map[$key];
                $matched = $span;
                return is_array($v) ? (string)($v[0] ?? '') : (string)$v;
            }
        }
        return null;
    }

    public static function lookupWord(string $sec, int $maxBytes, string $src, array $cps, int $idx, int &$matched): ?array
    {
        $maxSpan = min(count($cps) - $idx, 14);
        for ($span = $maxSpan; $span >= 2; $span--) {
            $allHan = true;
            for ($j = $idx; $j < $idx + $span; $j++) {
                if (!self::isHan($cps[$j]['cp'])) { $allHan = false; break; }
            }
            if (!$allHan) { continue; }
            $blen = $cps[$idx + $span - 1]['off'] + $cps[$idx + $span - 1]['len'] - $cps[$idx]['off'];
            if ($blen < 3 || $blen > $maxBytes) { continue; }
            [$lo, $hi] = self::lenBucket($sec, $blen);
            $r = self::findInBucket($sec, $lo, $hi, substr($src, $cps[$idx]['off'], $blen));
            if ($r) {
                $matched = $span;
                return $r;
            }
        }
        return null;
    }

    public static function normalizeSyllables(string $s): string
    {
        return implode(' ', array_filter(preg_split('/[\s\t]+/u', trim($s), -1, PREG_SPLIT_NO_EMPTY) ?: [],
            static fn ($v) => $v !== ''));
    }

    public static function coreConvert(string $in, array $o): array|string
    {
        self::init();
        $src = $o['script'] === 1 ? self::convertScript($in, 1)
             : ($o['script'] === 2 ? self::convertScript($in, 2) : $in);
        if ($src === '') {
            return $o['return_string'] ? '' : [];
        }
        $cps = self::decode($src);
        $n = count($cps);
        $buf = '';
        $isTk = $o['mode'] === 'tk_convert';
        $emitTok = static function (string $s) use (&$buf): void {
            $buf .= "\t" . $s . "\t";
        };
        $emitRaw = static function (string $s) use (&$buf, $isTk, $emitTok): void {
            if ($isTk) { $emitTok($s); } else { $buf .= $s; }
        };
        $appendTokens = static function (string $val) use ($emitTok): void {
            foreach (preg_split('/[\s\t]+/u', trim($val), -1, PREG_SPLIT_NO_EMPTY) ?: [] as $s) {
                $emitTok($s);
            }
        };

        for ($i = 0; $i < $n;) {
            $c = $cps[$i];
            $cp = $c['cp'];
            if (self::isHan($cp)) {
                $matched = 0;
                $custom = self::lookupRuntimeCustom(self::$extraCustom, $src, $cps, $i, $matched)
                       ?? self::lookupRuntimeCustom(self::$custom, $src, $cps, $i, $matched);
                if ($custom !== null) {
                    $appendTokens($custom);
                    $i += $matched;
                    continue;
                }
                if (!$o['no_words']) {
                    $cw = self::lookupWord('custom', self::$heads['maxc'], $src, $cps, $i, $matched);
                    if ($cw) {
                        $appendTokens(self::str($cw['b']));
                        $i += $matched;
                        continue;
                    }
                    $w = self::lookupWord('words', self::$heads['maxw'], $src, $cps, $i, $matched);
                    if ($w) {
                        $appendTokens(self::str($w['b']));
                        $i += $matched;
                        continue;
                    }
                }
                if ($o['as_surname'] && $i === 0) {
                    for ($s = 0; $s < self::$heads['surn']; $s++) {
                        $r = self::rec('surn', $s);
                        $key = self::str($r['a']);
                        if (str_starts_with($src, $key)) {
                            $appendTokens(self::str($r['b']));
                            $i += count(self::decode($key));
                            continue 2;
                        }
                    }
                }
                $py = self::matchPolyphone($src, $cps, $i);
                if ($py === null) {
                    $r = self::findByKey('chars', substr($src, $c['off'], $c['len']), true);
                    if ($r) {
                        $py = self::str($r['b']);
                    }
                }
                if ($py !== null) {
                    $emitTok($py);
                } elseif ($o['mode'] !== 'chars') {
                    $emitRaw(substr($src, $c['off'], $c['len']));
                }
                $i++;
                continue;
            }

            if ($o['only_hans'] || $o['mode'] === 'chars') {
                $i++;
                continue;
            }
            $isAsciiWord = $cp < 0x80 && (
                ($cp >= ord('a') && $cp <= ord('z')) || ($cp >= ord('A') && $cp <= ord('Z')) ||
                ($cp >= ord('0') && $cp <= ord('9')) || $cp === ord('_') || $cp === ord('-'));
            $isAsciiAlnum = $cp < 0x80 && (
                ($cp >= ord('a') && $cp <= ord('z')) || ($cp >= ord('A') && $cp <= ord('Z')) ||
                ($cp >= ord('0') && $cp <= ord('9')));

            if ($isTk) {
                if ($o['special_mode'] === 1) {
                    $allowed = $isAsciiAlnum || in_array($cp, [ord('_'), ord('-'), ord('+'), ord('.')], true);
                    if (!$allowed) { $i++; continue; }
                } elseif ($o['special_mode'] === 2) {
                    $ch = substr($src, $c['off'], $c['len']);
                    if (isset($o['special_map'][$ch]) && is_scalar($o['special_map'][$ch])) {
                        $emitTok((string)$o['special_map'][$ch]);
                        $i++;
                        continue;
                    }
                }
                if ($isAsciiWord) {
                    $end = $i + 1;
                    while ($end < $n && $cps[$end]['cp'] < 0x80) {
                        $x = $cps[$end]['cp'];
                        if (!(($x >= ord('a') && $x <= ord('z')) || ($x >= ord('A') && $x <= ord('Z')) ||
                              ($x >= ord('0') && $x <= ord('9')) || $x === ord('_') || $x === ord('-'))) {
                            break;
                        }
                        $end++;
                    }
                    $emitTok(substr($src, $c['off'], $cps[$end - 1]['off'] + $cps[$end - 1]['len'] - $c['off']));
                    $i = $end;
                    continue;
                }
                $emitTok(substr($src, $c['off'], $c['len']));
                $i++;
                continue;
            }

            if ($isAsciiWord) {
                $end = $i + 1;
                while ($end < $n && $cps[$end]['cp'] < 0x80) {
                    $x = $cps[$end]['cp'];
                    if (!(($x >= ord('a') && $x <= ord('z')) || ($x >= ord('A') && $x <= ord('Z')) ||
                          ($x >= ord('0') && $x <= ord('9')) || $x === ord('_') || $x === ord('-'))) {
                        break;
                    }
                    $end++;
                }
                $keep = $isAsciiAlnum
                    ? ((($cp >= ord('a') && $cp <= ord('z')) || ($cp >= ord('A') && $cp <= ord('Z'))) ? $o['keep_alpha'] : $o['keep_number'])
                    : true;
                if ($keep) {
                    $emitRaw("\t" . substr($src, $c['off'], $cps[$end - 1]['off'] + $cps[$end - 1]['len'] - $c['off']));
                }
                $i = $end;
                continue;
            }
            if (self::isKeepNonHan($cp, $o)) {
                $emitRaw(substr($src, $c['off'], $c['len']));
            }
            $i++;
        }

        $tokens = preg_split('/[\s\t\x{00A0}\x{3000}]+/u', $buf, -1, PREG_SPLIT_NO_EMPTY) ?: [];
        $out = [];
        foreach ($tokens as $tok) {
            if ($o['mode'] === 'abbr') {
                $digits = substr_count($tok, '0') + substr_count($tok, '1') + substr_count($tok, '2') +
                          substr_count($tok, '3') + substr_count($tok, '4') + substr_count($tok, '5') +
                          substr_count($tok, '6') + substr_count($tok, '7') + substr_count($tok, '8') + substr_count($tok, '9');
                if ($digits >= 2 || ($o['preserve_english'] && str_contains($in, $tok))) {
                    $out[] = $tok;
                } else {
                    $b = ord($tok[0]);
                    $l = $b < 0x80 ? 1 : (($b & 0xE0) === 0xC0 ? 2 : (($b & 0xF0) === 0xE0 ? 3 : 4));
                    $out[] = self::formatTone(substr($tok, 0, min($l, strlen($tok))), 1, $o['yu_to']);
                }
            } else {
                $out[] = self::formatTone($tok, $o['tone_style'], $o['yu_to']);
            }
        }
        return $o['return_string'] ? implode($o['separator'], $out) : $out;
    }

    public static function coreChars(string $in, array $o): array
    {
        self::init();
        $result = [];
        foreach (self::decode($in) as $c) {
            if (!self::isHan($c['cp'])) { continue; }
            $r = self::findByKey('chars', substr($in, $c['off'], $c['len']), true);
            if (!$r) { continue; }
            $result[substr($in, $c['off'], $c['len'])] =
                self::formatTone(self::str($r['b']), $o['tone_style'], $o['yu_to']);
        }
        return $result;
    }

    public static function coreHeteronym(string $in, array $o): array
    {
        self::init();
        $cps = self::decode($in);
        $result = [];
        foreach ($cps as $c) {
            if (!self::isHan($c['cp'])) { continue; }
            $r = self::findByKey('chars', substr($in, $c['off'], $c['len']), true);
            if (!$r) { continue; }
            $cnt = $r['c'] >> 16;
            $p = self::$poolBase + $r['b'];
            $readings = [];
            for ($k = 0; $k < $cnt; $k++) {
                $end = strpos(self::$blob, "\0", $p);
                $v = substr(self::$blob, $p, $end - $p);
                $f = self::formatTone($v, $o['tone_style'], $o['yu_to']);
                if (!in_array($f, $readings, true)) {
                    $readings[] = $f;
                }
                $p = $end + 1;
            }
            $ch = substr($in, $c['off'], $c['len']);
            if ($o['heteronym_as_list']) {
                $result[] = [$ch => $readings];
            } else {
                $result[$ch] = $readings;
            }
        }
        return $result;
    }
}

/* -------------------------------------------------------------------------- */
/* 全局函数（与 C 扩展签名一致）                                                 */
/* -------------------------------------------------------------------------- */

}

namespace {
    if (!extension_loaded('biyuanbo')) {

    function biyuanbo_pinyin_version(): string
    {
        return '1.4.0-fallback';
    }

    function biyuanbo_pinyin_info(): array
    {
        \BiyuanboFallback\Pinyin\Engine::init();
        $h = \BiyuanboFallback\Pinyin\Engine::$heads;
        return [
            'version' => biyuanbo_pinyin_version(),
            'loaded' => true,
            'words' => $h['words'],
            'chars' => $h['chars'],
            'surnames' => $h['surn'],
            'custom_words' => $h['custom'],
            'polyphone_chars' => $h['pchars'],
            'polyphone_rules' => $h['prules'],
            'simplified_to_traditional' => $h['s2t'],
            'traditional_to_simplified' => $h['t2s'],
            'data_size' => strlen(\BiyuanboFallback\Pinyin\Engine::$blob),
        ];
    }

    function pinyin_options(array $options = []): array
    {
        $o = [
            'mode' => 'sentence', 'tone_style' => 0, 'yu_to' => 0, 'cleanup' => true,
            'keep_punctuation' => true, 'keep_alpha' => true, 'keep_number' => true,
            'as_surname' => false, 'no_words' => false, 'only_hans' => false,
            'heteronym' => false, 'heteronym_as_list' => false, 'preserve_english' => false,
            'special_mode' => 0, 'special_map' => [], 'separator' => ' ', 'script' => 0,
            'return_string' => false,
        ];
        $mode = $options['mode'] ?? 'sentence';
        $o['mode'] = match ($mode) {
            'fullSentence' => 'full_sentence',
            'passportName' => 'passport_name',
            'heteronymAsList', 'heteronym_as_list' => 'heteronym',
            'nameAbbr', 'name_abbr' => 'abbr',
            'tk_convert', 'convert' => 'tk_convert',
            default => $mode,
        };
        $style = static function ($v, int $def): int {
            if (is_int($v)) { return max(0, min(2, $v)); }
            if (is_object($v) && isset($v->value)) { $v = $v->value; }
            return match ((string)$v) { 'symbol' => 0, 'none' => 1, 'number' => 2, default => $def };
        };
        $yu = static function ($v, int $def): int {
            return match ((string)$v) { 'v' => 0, 'u' => 1, 'yu' => 2, default => $def };
        };
        $truthy = static fn ($v): bool => (bool)$v;

        switch ($o['mode']) {
            case 'full_sentence': $o['cleanup'] = false; break;
            case 'phrase': $o['keep_punctuation'] = false; break;
            case 'name': $o['as_surname'] = true; break;
            case 'passport_name': $o['as_surname'] = true; $o['yu_to'] = 2; $o['tone_style'] = 1; break;
            case 'chars': $o['only_hans'] = true; $o['no_words'] = true; break;
            case 'heteronym': $o['heteronym'] = true; $o['only_hans'] = true; $o['no_words'] = true; break;
            case 'permalink':
                $o['keep_punctuation'] = false; $o['tone_style'] = 1;
                $o['return_string'] = true; $o['separator'] = '-';
                break;
            case 'abbr': $o['keep_punctuation'] = false; $o['tone_style'] = 1; break;
            case 'tk_convert':
                $o['return_string'] = true; $o['tone_style'] = 1;
                $o['cleanup'] = false; $o['special_mode'] = 1;
                break;
        }
        if ($mode === 'nameAbbr' || $mode === 'name_abbr') {
            $o['as_surname'] = true;
        }
        if (isset($options['toneStyle']) || isset($options['tone_style'])) {
            $o['tone_style'] = $style($options['toneStyle'] ?? $options['tone_style'], $o['tone_style']);
        }
        if (isset($options['yuTo']) || isset($options['yu_to'])) {
            $o['yu_to'] = $yu($options['yuTo'] ?? $options['yu_to'], $o['yu_to']);
        }
        if (isset($options['delimiter']) || isset($options['separator'])) {
            $o['separator'] = (string)($options['delimiter'] ?? $options['separator']);
        }
        if (isset($options['specialChar']) || isset($options['special_char'])) {
            $sp = $options['specialChar'] ?? $options['special_char'];
            if (is_string($sp)) {
                $o['special_mode'] = match ($sp) { 'keep' => 0, 'delete' => 1, 'replace' => 2, default => 0 };
            } elseif (is_array($sp)) {
                if (isset($sp['mode'])) {
                    $o['special_mode'] = match ($sp['mode']) { 'keep' => 0, 'delete' => 1, 'replace' => 2, default => 0 };
                }
                if (isset($sp['map'])) {
                    $o['special_map'] = (array)$sp['map'];
                    if (!isset($sp['mode'])) {
                        $o['special_mode'] = 2;
                    }
                }
            }
        }
        if (isset($options['polyphoneTempMap']) || isset($options['custom'])) {
            \BiyuanboFallback\Pinyin\Engine::$extraCustom = (array)($options['polyphoneTempMap'] ?? $options['custom']);
        } else {
            \BiyuanboFallback\Pinyin\Engine::$extraCustom = [];
        }
        if (isset($options['script']) || isset($options['convertScript'])) {
            $o['script'] = match ((string)($options['script'] ?? $options['convertScript'])) {
                'simplified' => 1, 'traditional' => 2, default => 0,
            };
        }
        foreach ([
            'preserveEnglishWords' => 'preserve_english', 'preserve_english' => 'preserve_english',
            'returnString' => 'return_string', 'return_string' => 'return_string',
            'heteronymAsList' => 'heteronym_as_list', 'asList' => 'heteronym_as_list',
            'surname' => 'as_surname', 'asSurname' => 'as_surname',
            'noWords' => 'no_words', 'no_words' => 'no_words',
            'onlyHans' => 'only_hans', 'only_hans' => 'only_hans',
        ] as $k => $target) {
            if (isset($options[$k])) { $o[$target] = $truthy($options[$k]); }
        }
        if (isset($options['noPunctuation']) || isset($options['no_punctuation'])) {
            if ($truthy($options['noPunctuation'] ?? $options['no_punctuation'])) { $o['keep_punctuation'] = false; }
        }
        if (isset($options['noAlpha']) || isset($options['no_alpha'])) {
            if ($truthy($options['noAlpha'] ?? $options['no_alpha'])) { $o['keep_alpha'] = false; }
        }
        if (isset($options['noNumber']) || isset($options['no_number'])) {
            if ($truthy($options['noNumber'] ?? $options['no_number'])) { $o['keep_number'] = false; }
        }
        if (isset($options['noCleanup']) || isset($options['no_cleanup'])) {
            if ($truthy($options['noCleanup'] ?? $options['no_cleanup'])) { $o['cleanup'] = false; }
        }
        if (isset($options['withTone']) || isset($options['with_tone'])) {
            $o['tone_style'] = $truthy($options['withTone'] ?? $options['with_tone']) ? 0 : 1;
        }
        if (isset($options['noTone']) || isset($options['no_tone'])) {
            if ($truthy($options['noTone'] ?? $options['no_tone'])) { $o['tone_style'] = 1; }
        }
        if (!empty($options['useNumberTone'])) { $o['tone_style'] = 2; }
        if ($o['heteronym_as_list']) { $o['heteronym'] = true; }
        return $o;
    }

    function biyuanbo_pinyin_convert(string $text, array $options = []): array|string
    {
        $o = pinyin_options($options);
        if ($o['mode'] === 'permalink' && !in_array($o['separator'], ['_', '-', '.', ''], true)) {
            throw new \InvalidArgumentException("Delimiter must be one of: '_', '-', '', '.'");
        }
        if ($o['heteronym']) {
            return \BiyuanboFallback\Pinyin\Engine::coreHeteronym($text, $o);
        }
        if ($o['mode'] === 'chars') {
            return \BiyuanboFallback\Pinyin\Engine::coreChars($text, $o);
        }
        return \BiyuanboFallback\Pinyin\Engine::coreConvert($text, $o);
    }

    function biyuanbo_pinyin_sentence(string $text, mixed $toneStyle = 'symbol'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'sentence', 'toneStyle' => $s]);
    }

    function biyuanbo_pinyin_full_sentence(string $text, mixed $toneStyle = 'symbol'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'full_sentence', 'toneStyle' => $s]);
    }

    function biyuanbo_pinyin_phrase(string $text, mixed $toneStyle = 'symbol'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'phrase', 'toneStyle' => $s]);
    }

    function biyuanbo_pinyin_name(string $text, mixed $toneStyle = 'symbol'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'name', 'toneStyle' => $s]);
    }

    function biyuanbo_pinyin_passport_name(string $text, mixed $toneStyle = 'none'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'passport_name', 'toneStyle' => $s]);
    }

    function biyuanbo_pinyin_chars(string $text, mixed $toneStyle = 'symbol'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'chars', 'toneStyle' => $s]);
    }

    function biyuanbo_pinyin_heteronym(string $text, mixed $toneStyle = 'symbol', bool $asList = false): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'heteronym', 'toneStyle' => $s, 'asList' => $asList]);
    }

    function biyuanbo_pinyin_heteronym_as_list(string $text, mixed $toneStyle = 'symbol'): array
    {
        $s = is_object($toneStyle) ? $toneStyle->value : (string)$toneStyle;
        return biyuanbo_pinyin_convert($text, ['mode' => 'heteronym', 'toneStyle' => $s, 'asList' => true]);
    }

    function biyuanbo_pinyin_permalink(string $text, string $delimiter = '-'): string
    {
        return (string)biyuanbo_pinyin_convert($text, ['mode' => 'permalink', 'delimiter' => $delimiter]);
    }

    function biyuanbo_pinyin_abbr(string $text, bool $asName = false, bool $preserveEnglishWords = false): array
    {
        return biyuanbo_pinyin_convert($text, [
            'mode' => 'abbr', 'asName' => $asName, 'preserveEnglishWords' => $preserveEnglishWords,
        ]);
    }

    function biyuanbo_pinyin_name_abbr(string $text): array
    {
        return biyuanbo_pinyin_convert($text, ['mode' => 'name_abbr']);
    }

    function biyuanbo_pinyin_tk_convert(string $text, string $separator = ' ', bool $withTone = false, array|string $specialChar = []): string
    {
        return (string)biyuanbo_pinyin_convert($text, [
            'mode' => 'tk_convert', 'separator' => $separator,
            'withTone' => $withTone, 'specialChar' => $specialChar,
        ]);
    }

    function biyuanbo_pinyin_url_slug(string $text, string $separator = '-'): string
    {
        return (string)biyuanbo_pinyin_convert($text, [
            'mode' => 'tk_convert', 'separator' => $separator, 'specialChar' => 'delete',
        ]);
    }

    function biyuanbo_pinyin_add_custom(string $key, array|string $pinyin): bool
    {
        \BiyuanboFallback\Pinyin\Engine::init();
        $val = is_array($pinyin) ? implode(' ', array_map('strval', $pinyin)) : (string)$pinyin;
        if ($val === '') { return false; }
        \BiyuanboFallback\Pinyin\Engine::$custom[$key] = \BiyuanboFallback\Pinyin\Engine::normalizeSyllables($val);
        return true;
    }

    function biyuanbo_pinyin_clear_custom(): void
    {
        \BiyuanboFallback\Pinyin\Engine::$custom = [];
        \BiyuanboFallback\Pinyin\Engine::$extraCustom = [];
    }

    function biyuanbo_pinyin_to_simplified(string $text): string
    {
        return \BiyuanboFallback\Pinyin\Engine::convertScript($text, 1);
    }

    function biyuanbo_pinyin_to_traditional(string $text): string
    {
        return \BiyuanboFallback\Pinyin\Engine::convertScript($text, 2);
    }

    function biyuanbo_pinyin_is_chinese(string $text): bool
    {
        $cps = \BiyuanboFallback\Pinyin\Engine::decode($text);
        foreach ($cps as $c) {
            if (!\BiyuanboFallback\Pinyin\Engine::isChineseCp($c['cp'])) { return false; }
        }
        return count($cps) > 0;
    }

    function biyuanbo_pinyin_has_chinese(string $text): bool
    {
        foreach (\BiyuanboFallback\Pinyin\Engine::decode($text) as $c) {
            if (\BiyuanboFallback\Pinyin\Engine::isChineseCp($c['cp'])) { return true; }
        }
        return false;
    }

    function biyuanbo_pinyin_split_chars(string $text): array
    {
        $cps = \BiyuanboFallback\Pinyin\Engine::decode($text);
        return array_map(static fn ($c) => substr($text, $c['off'], $c['len']), $cps);
    }
    }
}
