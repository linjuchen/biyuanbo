<?php
/**
 * 与 nicebooks/isbn 上游逐项对照（287 个注册组全覆盖 + 翻译完整性校验）。
 *
 * 用法：
 *   php tests/compare_isbn.php --nicebooks=DIR
 */

declare(strict_types=1);

$root = dirname(__DIR__);
require_once $root . '/lib/isbn_fallback.php';
require_once $root . '/lib/isbn_compat.php';

$opts = getopt('', ['nicebooks::']);
$nicebooks = rtrim($opts['nicebooks'] ?? ($root . '/sources/isbn'), '/\\');
if (!is_dir($nicebooks)) {
    fwrite(STDERR, "请通过 --nicebooks=DIR 指定 nicebooks/isbn 源码目录\n");
    exit(1);
}
spl_autoload_register(static function (string $class) use ($nicebooks): void {
    $prefix = 'Nicebooks\\Isbn\\';
    if (!str_starts_with($class, $prefix)) {
        return;
    }
    $file = $nicebooks . '/src/' . str_replace('\\', '/', substr($class, strlen($prefix))) . '.php';
    if (is_file($file)) {
        require_once $file;
    }
});

use Nicebooks\Isbn\Isbn as UpIsbn;
use Nicebooks\Isbn\Exception\IsbnException as UpIsbnException;
use Biyuanbo\Isbn\Isbn as OurIsbn;
use Biyuanbo\Isbn\IsbnException as OurIsbnException;
use Biyuanbo\Isbn\RegistrationGroup as OurGroup;
use Biyuanbo\Isbn\IsbnStats as OurStats;

function check13(string $s12): string
{
    $sum = 0;
    for ($i = 0; $i < 12; $i++) {
        $sum += (int)$s12[$i] * (1 + 2 * ($i % 2));
    }
    return (string)((10 - ($sum % 10)) % 10);
}

function check10(string $s9): string
{
    $sum = 0;
    for ($i = 0; $i < 9; $i++) {
        $sum += (int)$s9[$i] * (1 + $i);
    }
    $sum %= 11;
    return $sum === 10 ? 'X' : (string)$sum;
}

$diff = 0;
$total = 0;
function cmp(string $label, mixed $ours, mixed $up): void
{
    global $diff, $total;
    $total++;
    if ($ours !== $up) {
        $diff++;
        if ($diff <= 30) {
            echo "差异 [{$label}]\n  上游: " . var_export($up, true) .
                 "\n  本扩展: " . var_export($ours, true) . "\n";
        }
    }
}

/** @var list<array{string,string,string,list<array{int,string,string}>}> $ranges */
$ranges = require $nicebooks . '/data/ranges.php';
$stats = require $nicebooks . '/data/stats.php';

// 1. 为全部 287 组各构造两条合法 ISBN（区间起点与终点），外加真实样例与非法样例
$samples = [];
foreach ($ranges as [$ean, $ident, $name, $items]) {
    if ($items === []) {
        continue;
    }
    foreach ([$items[0], $items[count($items) - 1]] as $rule) {
        [$rlen, $rstart, $rend] = $rule;
        foreach ([$rstart, $rend] as $rv) {
            $body = substr($ident . $rv . str_repeat('0', 12), 0, 9);
            $samples[] = $ean . $body . check13($ean . $body);
            if ($ean === '978') {
                $samples[] = $body . check10($body);
            }
        }
    }
}
$samples = array_values(array_unique($samples));
$extra = [
    '978-1-338-87893-6', '1-338-87893-X', '978-0-399-16534-4', '0-399-16534-7',
    '978-7-111-54493-7', '978-7-302-40214-7', '978-962-14-6421-8', '978-986-342-123-4',
    '978-957-14-0001-6', '979-8-888-00000-0', '9781338878936', '133887893x',
    '123456789X', '1234567890', '9781234567890', '9791234567896', '', '你好',
    '978-1-338-87893-7', '1-338-87893-1', 'ISBN 978-1-338-87893-6',
];
$samples = array_merge($samples, $extra);

$zhMap = require $root . '/tools/isbn_group_zh.php';
$uniqueNames = [];
foreach ($ranges as $g) {
    $uniqueNames[$g[2]] = true;
}

foreach ($samples as $s) {
    try {
        $up = UpIsbn::of($s);
        $upErr = null;
    } catch (UpIsbnException $e) {
        $up = null;
        $upErr = get_class($e);
    }

    try {
        $ours = OurIsbn::of($s);
        $ourErr = null;
    } catch (OurIsbnException $e) {
        $ours = null;
        $ourErr = get_class($e);
    }

    $tag = 'of(' . $s . ')';
    // 异常类别映射
    $upKind = $upErr === null ? '' : basename(str_replace('\\', '/', $upErr));
    $ourKind = $ourErr === null ? '' : basename(str_replace('\\', '/', $ourErr));
    cmp("{$tag} err", $ourKind, $upKind);
    if ($up === null || $ours === null) {
        continue;
    }

    cmp("{$tag} toString", $ours->toString(), $up->toString());
    cmp("{$tag} formatted", $ours->toFormattedString(), $up->toFormattedString());
    cmp("{$tag} isValid", $ours->isValid(), $up->isValid());
    cmp("{$tag} groupValid", $ours->hasValidRegistrationGroup(), $up->hasValidRegistrationGroup());
    cmp("{$tag} is10", $ours->is10(), $up->is10());
    cmp("{$tag} is13", $ours->is13(), $up->is13());
    cmp("{$tag} to10able", $ours->isConvertibleTo10(), $up->isConvertibleTo10());
    cmp("{$tag} checkDigit", $ours->getCheckDigit(), $up->getCheckDigit());

    if ($ours->isValid()) {
        cmp("{$tag} parts", $ours->getParts(), $up->getParts());
        cmp("{$tag} publisher", $ours->getPublisherIdentifier(), $up->getPublisherIdentifier());
        cmp("{$tag} title", $ours->getTitleIdentifier(), $up->getTitleIdentifier());
    }
    if ($ours->hasValidRegistrationGroup()) {
        $g = $ours->getRegistrationGroup();
        $ug = $up->getRegistrationGroup();
        cmp("{$tag} groupStr", $g->toString(), $ug->toString());
        cmp("{$tag} groupName", $g->name, $ug->name);
        cmp("{$tag} groupNameZh", $g->nameZh, $zhMap[$ug->name] ?? 'MISSING');
    }

    foreach (['to13' => 'to13', 'to10' => 'to10'] as $m => $um) {
        try {
            $a = $ours->$m()->toString();
        } catch (OurIsbnException $e) {
            $a = null;
        }
        try {
            $b = $up->$um()->toString();
        } catch (UpIsbnException $e) {
            $b = null;
        }
        cmp("{$tag} {$m}", $a, $b);
    }
}

// 2. 全局函数与兼容层一致性、中文翻译完整性
cmp('stats groupCount', OurStats::getGroupCount(), $stats['groupCount']);
cmp('stats validIsbnCount', OurStats::getValidIsbnCount(), $stats['validIsbnCount']);
cmp('groups count', count(OurGroup::all()), count($ranges));
foreach ($uniqueNames as $name => $_) {
    cmp("zh({$name})", \biyuanbo_isbn_group_name_zh($name), $zhMap[$name] ?? 'MISSING');
}
$sample979 = '979888800000' . check13('979888800000');
foreach (['9781338878936', '133887893X', $sample979] as $s) {
    $p = \biyuanbo_isbn_parse($s);
    $up = UpIsbn::of($s);
    cmp("parse({$s}) group_name", $p['registration_group_name'] ?? null,
        $up->hasValidRegistrationGroup() ? $up->getRegistrationGroup()->name : null);
    cmp("parse({$s}) group_name_zh", $p['registration_group_name_zh'] ?? null,
        $up->hasValidRegistrationGroup() ? ($zhMap[$up->getRegistrationGroup()->name] ?? 'MISSING') : null);
    cmp("parse({$s}) equal", \biyuanbo_isbn_equal($s, $up->to13()->toString()), true);
}
cmp('equal 10/13', \biyuanbo_isbn_equal('978-0-399-16534-4', '0-399-16534-7'), true);

echo "\n合计 {$total} 项 ISBN 对照，差异 {$diff} 项；样例 " . count($samples) .
     " 个，英文组名 " . count($uniqueNames) . " 个全部有中文译名\n";
exit($diff === 0 ? 0 : 1);
