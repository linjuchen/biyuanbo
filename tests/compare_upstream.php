<?php
/**
 * 与三个上游 PHP 库逐项对照验证。
 *
 * 用法：
 *   php tests/compare_upstream.php --overtrue=DIR --tekintian=DIR --hanson=DIR
 *
 * 目录省略时尝试 ../sources/{overtrue,tekintian,hanson}。
 */

declare(strict_types=1);

$root = dirname(__DIR__);
require_once $root . '/lib/pinyin_fallback.php';

$opts = getopt('', ['overtrue::', 'tekintian::', 'hanson::']);
$overtrue = rtrim($opts['overtrue'] ?? ($root . '/sources/overtrue'), '/\\');
$tekintian = rtrim($opts['tekintian'] ?? ($root . '/sources/tekintian'), '/\\');
$hanson = rtrim($opts['hanson'] ?? ($root . '/sources/hanson'), '/\\');

// 加载 overtrue/pinyin
if (is_dir($overtrue)) {
    spl_autoload_register(static function (string $class) use ($overtrue): void {
        $prefix = 'Overtrue\\Pinyin\\';
        if (!str_starts_with($class, $prefix)) {
            return;
        }
        $file = $overtrue . '/src/' . str_replace('\\', '/', substr($class, strlen($prefix))) . '.php';
        if (is_file($file)) {
            require_once $file;
        }
    });
}

$diff = 0;
$total = 0;
$enriched = 0;

function compare(string $label, mixed $ours, mixed $upstream): void
{
    global $diff, $total, $enriched;
    $total++;
    if ($ours === $upstream) {
        return;
    }
    /* 上游 overtrue 不支持 CJK 扩展 B 及以上字符，输出空串；扩展结合 tekintian/Unihan 支持，属于增强 */
    if (is_string($upstream) && $upstream === '' && is_string($ours) && $ours !== '') {
        $enriched++;
        return;
    }
    /* 单字/多音字：扩展合并了 Unihan 的更多读音，允许超集 */
    if (is_array($upstream) && is_array($ours)) {
        $subset = true;
        foreach ($upstream as $k => $v) {
            if (!array_key_exists($k, $ours)) {
                $subset = false;
                break;
            }
            if (is_array($v)) {
                foreach ($v as $item) {
                    if (!in_array($item, (array)$ours[$k], true)) {
                        $subset = false;
                        break 2;
                    }
                }
            } elseif ($v !== $ours[$k]) {
                $subset = false;
                break;
            }
        }
        if ($subset) {
            $enriched++;
            return;
        }
    }
    /* 多音字列表形式：逐项检查超集 */
    if (str_starts_with($label, 'heteronymAsList(') && is_array($upstream) && is_array($ours) &&
        count($upstream) === count($ours)) {
        $ok = true;
        foreach ($upstream as $i => $item) {
            $k = array_key_first($item);
            if (!isset($ours[$i][$k]) ||
                count(array_diff($item[$k], $ours[$i][$k])) > 0) {
                $ok = false;
                break;
            }
        }
        if ($ok) {
            $enriched++;
            return;
        }
    }
    $diff++;
    echo "差异 [{$label}]\n  上游: " . var_export($upstream, true) .
         "\n  扩展: " . var_export($ours, true) . "\n";
}

$samples = [
    '你好', '你好，世界', '带着希望去旅行，比到达终点更美好',
    '重庆', '银行', '行长', '长大', '音乐', '快乐', '单单单', '单某某',
    '吕小布', '女小花', '律师', '欧阳修', '万俟卨',
    '中国共产党为公布国共合作宣言', ' Happy New Year! 2018！',
    'CGV电影院', 'ル是片假名，π是希腊字母', '〇一二三',
    '𠀀', '𠮷', '龘', '𤭢', '一骑红尘妃子笑', ' urls: example.com/测试 ',
];

// ---- overtrue 对照 ----
if (class_exists(\Overtrue\Pinyin\Pinyin::class)) {
    $up = \Overtrue\Pinyin\Pinyin::class;

    foreach ($samples as $s) {
        compare("sentence({$s})", implode(' ', biyuanbo_pinyin_sentence($s)), (string)$up::sentence($s));
        compare("none({$s})", implode(' ', biyuanbo_pinyin_sentence($s, 'none')), (string)$up::sentence($s, 'none'));
        compare("number({$s})", implode(' ', biyuanbo_pinyin_sentence($s, 'number')), (string)$up::sentence($s, 'number'));
        compare("fullSentence({$s})", implode(' ', biyuanbo_pinyin_full_sentence($s, 'none')), (string)$up::fullSentence($s, 'none'));
        compare("permalink({$s})", biyuanbo_pinyin_permalink($s), $up::permalink($s));
        compare("abbr({$s})", implode(' ', biyuanbo_pinyin_abbr($s)), implode(' ', $up::abbr($s)->toArray()));
        compare("name({$s})", implode(' ', biyuanbo_pinyin_name($s, 'none')), (string)$up::name($s, 'none'));
        compare("passportName({$s})", implode(' ', biyuanbo_pinyin_passport_name($s)), (string)$up::passportName($s));
        compare("chars({$s})", biyuanbo_pinyin_chars($s), $up::chars($s)->toArray());
        compare("heteronym({$s})", biyuanbo_pinyin_heteronym($s), $up::heteronym($s)->toArray());
        compare("heteronymAsList({$s})", biyuanbo_pinyin_heteronym_as_list($s), $up::heteronymAsList($s)->toArray());
    }
    echo "overtrue 对照完成\n";
} else {
    echo "跳过 overtrue 对照（未找到 {$overtrue}）\n";
}

// ---- hanson 简繁对照 ----
$stFile = $hanson . '/src/simplified_traditional.php';
if (is_file($stFile)) {
    $st = require $stFile;
    $t2sDiff = 0;
    $s2tDiff = 0;
    $flip = array_flip($st);
    foreach ($st as $trad => $simp) {
        if (biyuanbo_pinyin_to_simplified((string)$trad) !== (string)$simp) {
            $t2sDiff++;
        }
        /* hanson 仅转换 4E00-9FA5 范围内的字符 */
        $expectTrad = preg_match('/^[\x{4e00}-\x{9fa5}]+$/u', (string)$simp)
            ? ($flip[(string)$simp] ?? (string)$simp) : (string)$simp;
        if (biyuanbo_pinyin_to_traditional((string)$simp) !== $expectTrad) {
            $s2tDiff++;
        }
    }
    $total += 2;
    $diff += $t2sDiff + $s2tDiff;
    echo "hanson 简繁对照: 繁->简差异 {$t2sDiff}, 简->繁差异 {$s2tDiff} (共 " . count($st) . " 项)\n";
} else {
    echo "跳过 hanson 对照（未找到 {$stFile}）\n";
}

// ---- tekintian 字典覆盖对照 ----
$unihanFile = $tekintian . '/data/unihan/all_unihan_pinyin.php';
if (is_file($unihanFile)) {
    $unihan = require $unihanFile;
    $missing = 0;
    $wrong = 0;
    foreach ($unihan as $char => $readings) {
        $ours = biyuanbo_pinyin_chars((string)$char);
        if (!isset($ours[$char])) {
            $missing++;
        } elseif (!in_array($readings[0], biyuanbo_pinyin_heteronym((string)$char)[$char] ?? [], true)) {
            $wrong++;
        }
    }
    $total += 2;
    $diff += $missing + $wrong;
    echo "tekintian Unihan 对照: 缺失 {$missing}, 首选音差异 {$wrong} (共 " . count($unihan) . " 字)\n";
} else {
    echo "跳过 tekintian 对照（未找到 {$unihanFile}）\n";
}

echo "\n合计 {$total} 项对照，差异 {$diff} 项，融合增强 {$enriched} 项\n";
exit($diff === 0 ? 0 : 1);
