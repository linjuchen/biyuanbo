<?php
/**
 * 从 nicebooks/isbn 的 data/ranges.php + tools/isbn_group_zh.php 编译 ISBN 二进制数据。
 *
 * 用法：
 *   php tools/generate_isbn_data.php --nicebooks=/path/to/isbn --out=data/isbn_data.bin
 *
 * 二进制格式（PYIS v1，全部小端）：
 *   Header 64 bytes:
 *     magic(4)="ISBN", version(V)=1, header_size(V)=64, flags(V)=0,
 *     groups(V), rules(V), names(V), pool_size(V),
 *     group_count(V), valid_isbn_count(V), reserved(6*V)
 *   Group 记录 24 bytes（groups 条，按 ranges.php 原顺序）:
 *     ean_off(V), ident_off(V), name_en_off(V), name_zh_off(V),
 *     rule_start(V), rule_count(V)
 *   Rule 记录 12 bytes（rules 条）:
 *     length(V), start_off(V), end_off(V)
 *   字符串池：NUL 结尾 UTF-8 字符串，偏移相对池起始位置
 */

declare(strict_types=1);

$opts = [];
foreach (array_slice($argv, 1) as $arg) {
    if (preg_match('/^--([a-z-]+)=(.*)$/', $arg, $m)) {
        $opts[$m[1]] = $m[2];
    }
}
$src = $opts['nicebooks'] ?? '';
$out = $opts['out'] ?? __DIR__ . '/../data/isbn_data.bin';

if ($src === '' || !is_file("$src/data/ranges.php")) {
    fwrite(STDERR, "请通过 --nicebooks=DIR 指定 nicebooks/isbn 源码目录\n");
    exit(1);
}

/** @var list<array{string,string,string,list<array{int,string,string}>}> $ranges */
$ranges = require "$src/data/ranges.php";
$stats = require "$src/data/stats.php";
$zhMap = require __DIR__ . '/isbn_group_zh.php';

$pool = [];
$poolIndex = [];
$poolSize = 0;
$intern = static function (string $s) use (&$pool, &$poolIndex, &$poolSize): int {
    if (isset($poolIndex[$s])) {
        return $poolIndex[$s];
    }
    $off = $poolSize;
    $poolIndex[$s] = $off;
    $pool[] = $s;
    $poolSize += strlen($s) + 1;
    return $off;
};

$groupRecs = '';
$ruleRecs = '';
$ruleIndex = 0;
$names = [];
$maxRuleLen = 0;

foreach ($ranges as $g) {
    [$ean, $ident, $nameEn, $items] = $g;
    if (!isset($zhMap[$nameEn])) {
        fwrite(STDERR, "缺少中文翻译：{$nameEn}\n");
        exit(1);
    }
    $nameZh = $zhMap[$nameEn];
    $names[$nameEn] = true;

    $start = $ruleIndex;
    foreach ($items as $item) {
        [$len, $rStart, $rEnd] = $item;
        if (strlen($rStart) !== $len || strlen($rEnd) !== $len || strcmp($rStart, $rEnd) > 0) {
            fwrite(STDERR, "非法范围规则：{$ean}-{$ident} " . json_encode($item) . "\n");
            exit(1);
        }
        $maxRuleLen = max($maxRuleLen, $len);
        $ruleRecs .= pack('VVV', $len, $intern($rStart), $intern($rEnd));
        $ruleIndex++;
    }

    $groupRecs .= pack(
        'VVVVVV',
        $intern($ean),
        $intern($ident),
        $intern($nameEn),
        $intern($nameZh),
        $start,
        count($items)
    );
}

$header = pack(
    'a4VVVVVVVVVVVVVVV',
    'ISBN',
    1,
    64,
    0,
    count($ranges),
    $ruleIndex,
    count($names),
    $poolSize,
    (int) $stats['groupCount'],
    (int) $stats['validIsbnCount'],
    $maxRuleLen,
    0,
    0,
    0,
    0,
    0
);

$binary = $header . $groupRecs . $ruleRecs . implode("\0", $pool) . "\0";
if (!is_dir(dirname($out))) {
    mkdir(dirname($out), 0777, true);
}
file_put_contents($out, $binary);

printf(
    "已生成 %s：%d 组，%d 条范围规则，%d 个英文名（全部有中文翻译），字符串池 %d 字节，总大小 %d 字节\n",
    $out,
    count($ranges),
    $ruleIndex,
    count($names),
    $poolSize,
    strlen($binary)
);
