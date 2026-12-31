#!/usr/bin/env php
<?php
/**
 * 融合词典编译器：把三个上游项目的词典编译成扩展使用的紧凑二进制格式。
 *
 * 数据来源：
 *   - overtrue/pinyin  : 词语词典 data/words-*.php、单字/多音字 data/chars.php、姓氏 data/surnames.php
 *   - tekintian/pinyin : Unihan 字典 data/unihan/all_unihan_pinyin.php、rare/diy 字典、
 *                        自定义词条 data/custom_with_tone.php、多音字规则 data/polyphone_rules.php
 *   - hanson/chinese   : 简繁映射 src/simplified_traditional.php
 *
 * 用法：
 *   php tools/generate_data.php [--overtrue=DIR] [--tekintian=DIR] [--hanson=DIR] [--out=FILE]
 *
 * 二进制格式（小端序，magic = "PYDB"，version = 1，头部 64 字节）：
 *   0  magic[4]        4  version(V)      8  header_size(V)  12 flags(V)
 *   16 n_words(V)      20 n_chars(V)      24 n_surnames(V)   28 n_custom_words(V)
 *   32 n_poly_chars(V) 36 n_poly_rules(V) 40 n_s2t(V)        44 n_t2s(V)
 *   48 pool_size(V)    52 max_word_bytes(V) 56 max_custom_bytes(V) 60 reserved(V)
 *
 *   随后为定长 16 字节记录数组（全部为 4 个小端 uint32：a, b, c, d），最后是 NUL 结尾的字符串池：
 *   word / surname / custom / s2t / t2s : a=key_off  b=val_off  c=key_len  d=flags
 *   char                                : a=key_off  b=val_off  c=(count<<16)|key_len  d=flags
 *   poly_char                           : a=key_off  b=rule_start  c=(rule_count<<16)|key_len  d=flags
 *   poly_rule                           : a=ctx_off  b=pinyin_off  c=(type<<8)|ctx_len  d=flags
 *
 *   char 的 val_off 指向 count 个连续的 NUL 结尾拼音（第一个为常用音）；
 *   word/custom 的 val_off 指向一段 NUL 结尾的空格分隔拼音；
 *   word/custom 按 (key_len, key) 升序排序，便于按字节长度分桶二分查找。
 */

declare(strict_types=1);

const HEADER_SIZE = 64;
const FORMAT_VERSION = 1;

$opts = getopt('', ['overtrue::', 'tekintian::', 'hanson::', 'out::']);
$root = dirname(__DIR__);
$overtrue = rtrim($opts['overtrue'] ?? ($root . '/sources/overtrue'), '/\\');
$tekintian = rtrim($opts['tekintian'] ?? ($root . '/sources/tekintian'), '/\\');
$hanson = rtrim($opts['hanson'] ?? ($root . '/sources/hanson'), '/\\');
$out = $opts['out'] ?? ($root . '/data/pinyin_data.bin');

foreach (['overtrue' => $overtrue, 'tekintian' => $tekintian, 'hanson' => $hanson] as $name => $dir) {
    if (!is_dir($dir)) {
        fwrite(STDERR, "缺少 {$name} 源码目录: {$dir}\n" .
            "请使用 --{$name}=DIR 指定，或克隆到 sources/{$name}\n");
        exit(1);
    }
}

/** 规范化带声调拼音（去首尾空白，去掉尾部数字声调标记） */
function normalize_syllable(string $s): string
{
    $s = trim($s);
    $s = preg_replace('/\d+$/', '', $s) ?? $s;
    return $s;
}

/** 把「\tzhōng\tguó\t」或「hù lián wǎng」规范化为空格分隔音节 */
function normalize_syllables(string $s): string
{
    $parts = preg_split('/[\s\t]+/u', trim($s), -1, PREG_SPLIT_NO_EMPTY) ?: [];
    $parts = array_map('normalize_syllable', $parts);
    return implode(' ', array_filter($parts, static fn (string $v): bool => $v !== ''));
}

function load_php_array(string $file): array
{
    if (!is_file($file)) {
        fwrite(STDERR, "缺少数据文件: {$file}\n");
        exit(1);
    }
    $data = require $file;
    if (!is_array($data)) {
        fwrite(STDERR, "数据文件未返回数组: {$file}\n");
        exit(1);
    }
    return $data;
}

// ---------------------------------------------------------------------------
// 1. 词语词典（overtrue）：长词优先，key 按 (字节长度, 字节序) 排序
// ---------------------------------------------------------------------------
$words = [];
$wordFiles = glob($overtrue . '/data/words-*.php') ?: [];
sort($wordFiles, SORT_NATURAL);
foreach ($wordFiles as $file) {
    foreach (load_php_array($file) as $word => $pinyin) {
        $word = (string) $word;
        $syllables = normalize_syllables((string) $pinyin);
        if ($word !== '' && $syllables !== '') {
            $words[$word] = $syllables;
        }
    }
}
$sortByLenThenKey = static fn (string $a, string $b): int => (strlen($a) <=> strlen($b)) ?: strcmp($a, $b);
uksort($words, $sortByLenThenKey);

// ---------------------------------------------------------------------------
// 2. 单字/多音字词典：overtrue 常用音优先，再合并 tekintian 的 Unihan/rare/diy
// ---------------------------------------------------------------------------
$chars = []; // char => [ordered unique syllables]
$addChar = static function (string $char, array $readings) use (&$chars): void {
    if ($char === '' || strlen($char) > 4) {
        return;
    }
    foreach ($readings as $r) {
        $r = normalize_syllable((string) $r);
        if ($r === '') {
            continue;
        }
        if (!isset($chars[$char])) {
            $chars[$char] = [];
        }
        if (!in_array($r, $chars[$char], true)) {
            $chars[$char][] = $r;
        }
    }
};

foreach (load_php_array($overtrue . '/data/chars.php') as $char => $readings) {
    $addChar((string) $char, (array) $readings);
}
foreach ([
    '/data/diy/all_with_tone.php',
    '/data/rare_with_tone.php',
    '/data/unihan/all_unihan_pinyin.php',
    '/data/common_with_tone.php',
    '/data/self_learn_with_tone.php',
] as $rel) {
    $file = $tekintian . $rel;
    if (is_file($file)) {
        foreach (load_php_array($file) as $char => $readings) {
            $addChar((string) $char, (array) $readings);
        }
    }
}
ksort($chars, SORT_STRING);

// ---------------------------------------------------------------------------
// 3. 姓氏（overtrue）与自定义词语（tekintian）
// ---------------------------------------------------------------------------
$surnames = [];
foreach (load_php_array($overtrue . '/data/surnames.php') as $surname => $pinyin) {
    $syllables = normalize_syllables((string) $pinyin);
    if ($surname !== '' && $syllables !== '') {
        $surnames[(string) $surname] = $syllables;
    }
}
uksort($surnames, static fn (string $a, string $b): int => (strlen($b) <=> strlen($a)) ?: strcmp($a, $b));

$custom = [];
foreach (load_php_array($tekintian . '/data/custom_with_tone.php') as $word => $pinyin) {
    $syllables = normalize_syllables(is_array($pinyin) ? implode(' ', $pinyin) : (string) $pinyin);
    if ($word !== '' && $syllables !== '') {
        $custom[(string) $word] = $syllables;
    }
}
uksort($custom, $sortByLenThenKey);

// ---------------------------------------------------------------------------
// 4. 多音字上下文规则（tekintian）
//    type: 1 = pre（目标字前有 context）, 2 = post（目标字后有 context）, 3 = word（包含目标字的词）
// ---------------------------------------------------------------------------
$polyChars = [];
foreach (load_php_array($tekintian . '/data/polyphone_rules.php') as $char => $rules) {
    $char = (string) $char;
    foreach ((array) $rules as $rule) {
        if (!is_array($rule)) {
            continue;
        }
        $type = match ($rule['type'] ?? '') {
            'pre' => 1,
            'post' => 2,
            'word' => 3,
            default => 0,
        };
        if ($type === 0) {
            continue;
        }
        $ctx = (string) ($rule['word'] ?? $rule['char'] ?? '');
        $py = normalize_syllable((string) ($rule['pinyin'] ?? ''));
        if ($ctx === '' || $py === '') {
            continue;
        }
        $polyChars[$char][] = ['type' => $type, 'ctx' => $ctx, 'pinyin' => $py];
    }
}
ksort($polyChars, SORT_STRING);

// ---------------------------------------------------------------------------
// 5. 简繁映射（hanson）：原表 traditional => simplified
// ---------------------------------------------------------------------------
$stTable = load_php_array($hanson . '/src/simplified_traditional.php');
$t2s = [];
$s2t = [];
foreach ($stTable as $trad => $simp) {
    $trad = (string) $trad;
    $simp = (string) $simp;
    if ($trad === '' || $simp === '' || strlen($trad) > 4 || strlen($simp) > 4) {
        continue;
    }
    if ($trad !== $simp) {
        $t2s[$trad] = $simp;
    }
    /* 与 hanson/chinese 的 array_flip 行为一致：后者覆盖前者 */
    if ($trad !== $simp) {
        $s2t[$simp] = $trad;
    }
}
ksort($t2s, SORT_STRING);
ksort($s2t, SORT_STRING);

// ---------------------------------------------------------------------------
// 6. 字符串池与记录编码
// ---------------------------------------------------------------------------
$pool = '';
$poolOff = [];
$intern = static function (string $s) use (&$pool, &$poolOff): int {
    if ($s === '') {
        return 0;
    }
    if (isset($poolOff[$s])) {
        return $poolOff[$s];
    }
    $off = strlen($pool);
    $pool .= $s . "\0";
    $poolOff[$s] = $off;
    return $off;
};

// 预分配各段，先构造记录二进制（偏移量在 intern 后才知道，故分两步）
$wordRecs = '';
$charRecs = '';
$surnameRecs = '';
$customRecs = '';
$polyCharRecs = '';
$polyRuleRecs = '';
$s2tRecs = '';
$t2sRecs = '';

$maxWordBytes = 0;
foreach ($words as $word => $syllables) {
    $len = strlen($word);
    $maxWordBytes = max($maxWordBytes, $len);
    $kOff = $intern((string) $word);
    $vOff = $intern($syllables);
    $wordRecs .= pack('VVVV', $kOff, $vOff, $len, 0);
}
foreach ($chars as $char => $readings) {
    $kOff = $intern((string) $char);
    $vOff = $intern(implode("\0", $readings)); // count 个连续 NUL 结尾的读音
    $charRecs .= pack('VVVV', $kOff, $vOff, (count($readings) << 16) | strlen((string) $char), 0);
}
foreach ($surnames as $surname => $syllables) {
    $surnameRecs .= pack('VVVV', $intern((string) $surname), $intern($syllables), strlen((string) $surname), 0);
}
$maxCustomBytes = 0;
foreach ($custom as $word => $syllables) {
    $len = strlen((string) $word);
    $maxCustomBytes = max($maxCustomBytes, $len);
    $customRecs .= pack('VVVV', $intern((string) $word), $intern($syllables), $len, 0);
}
$ruleIndex = 0;
foreach ($polyChars as $char => $rules) {
    $start = $ruleIndex;
    foreach ($rules as $rule) {
        $polyRuleRecs .= pack('VVVV', $intern($rule['ctx']), $intern($rule['pinyin']), ($rule['type'] << 8) | strlen($rule['ctx']), 0);
        $ruleIndex++;
    }
    $polyCharRecs .= pack('VVVV', $intern((string) $char), $start, (count($rules) << 16) | strlen((string) $char), 0);
}
foreach ($s2t as $key => $val) {
    $s2tRecs .= pack('VVVV', $intern((string) $key), $intern($val), strlen((string) $key), 0);
}
foreach ($t2s as $key => $val) {
    $t2sRecs .= pack('VVVV', $intern((string) $key), $intern($val), strlen((string) $key), 0);
}

$nWords = count($words);
$nChars = count($chars);
$nSurnames = count($surnames);
$nCustom = count($custom);
$nPolyChars = count($polyChars);
$nPolyRules = $ruleIndex;
$nS2t = count($s2t);
$nT2s = count($t2s);

$header = pack(
    'a4VVVVVVVVVVVVVVV',
    'PYDB',
    FORMAT_VERSION,
    HEADER_SIZE,
    0,
    $nWords,
    $nChars,
    $nSurnames,
    $nCustom,
    $nPolyChars,
    $nPolyRules,
    $nS2t,
    $nT2s,
    strlen($pool),
    $maxWordBytes,
    $maxCustomBytes,
    0
);

$blob = $header . $wordRecs . $charRecs . $surnameRecs . $customRecs
    . $polyCharRecs . $polyRuleRecs . $s2tRecs . $t2sRecs . $pool;

if (!is_dir(dirname($out))) {
    mkdir(dirname($out), 0777, true);
}
file_put_contents($out, $blob);

printf(
    "已生成 %s (%s bytes)\n" .
    "  词语: %d (最大 %d 字节) | 单字: %d | 姓氏: %d | 自定义词: %d\n" .
    "  多音字: %d 字 / %d 规则 | 简->繁: %d | 繁->简: %d | 字符串池: %d bytes\n",
    $out,
    number_format(strlen($blob)),
    $nWords,
    $maxWordBytes,
    $nChars,
    $nSurnames,
    $nCustom,
    $nPolyChars,
    $nPolyRules,
    $nS2t,
    $nT2s,
    strlen($pool)
);
