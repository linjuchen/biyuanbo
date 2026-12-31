<?php
/**
 * Verify biyuanbo lunar API against 6tail/tyme4php (authoritative, v1.5.4).
 * Requires the extension to be loaded and tyme4php sources available:
 *
 *   TYME4PHP_SRC=/path/to/tyme4php/src php -d extension=biyuanbo tools/verify_tyme.php [startYear] [endYear]
 */

declare(strict_types=1);

if (!extension_loaded('biyuanbo')) {
    fwrite(STDERR, "biyuanbo extension is not loaded\n");
    exit(1);
}

$root = dirname(__DIR__);
$src = getenv('TYME4PHP_SRC') ?: ($root . '/.tmp/tyme4php-probe/src');
if (!is_dir($src)) {
    fwrite(STDERR, "tyme4php sources not found at {$src}; set TYME4PHP_SRC\n");
    exit(1);
}

spl_autoload_register(function (string $class) use ($src): void {
    $prefix = 'com\\tyme\\';
    if (str_starts_with($class, $prefix)) {
        $file = $src . '/' . str_replace('\\', '/', substr($class, strlen($prefix))) . '.php';
        if (is_file($file)) {
            require $file;
        }
    }
});

use com\tyme\solar\SolarDay;
use com\tyme\solar\SolarTerm;
use com\tyme\solar\SolarTime;

$start = (int) ($argv[1] ?? 1900);
$end = (int) ($argv[2] ?? 2100);
$days = 0;
$terms = 0;
$diffs = ['date' => 0, 'term' => 0, 'exact_time' => 0, 'switch' => 0];
$samples = [];

for ($y = $start; $y <= $end; $y++) {
    $cjq = Biyuanbo::jieQi($y);
    $prevCjq = Biyuanbo::jieQi($y - 1);
    foreach (SolarTerm::$NAMES as $i => $name) {
        $terms++;
        $st = SolarTerm::fromIndex($y, $i);
        $exact = $st->getJulianDay()->getSolarTime();
        $sd = $exact->getSolarDay();
        $ts = sprintf('%04d-%02d-%02d %s', $sd->getYear(), $sd->getMonth(), $sd->getDay(), $exact->getName());
        // tyme4php SolarTerm::fromIndex($y, 0) is the DongZhi of $y-1 (winter-solstice year start)
        $cv = ($i === 0 ? ($prevCjq[$name] ?? null) : ($cjq[$name] ?? null));
        if ($cv === null || substr($cv, 0, 10) !== substr($ts, 0, 10) || substr($cv, 11) !== substr($ts, 11)) {
            $diffs['exact_time']++;
            if (count($samples['exact_time'] ?? []) < 5) {
                $samples['exact_time'][] = "$y $name: C=" . ($cv ?? 'NULL') . " tyme=$ts";
            }
        }
        // 交节前后 1 秒，检查节气切换是否按精确时刻
        $t = new DateTimeImmutable($ts);
        foreach ([-1, 0] as $delta) {
            $dt = $t->modify("{$delta} second");
            $yy = (int) $dt->format('Y'); $mm = (int) $dt->format('n'); $dd = (int) $dt->format('j');
            $hh = (int) $dt->format('G'); $mi = (int) $dt->format('i'); $ss = (int) $dt->format('s');
            $c = Biyuanbo::lunarFromSolar($yy, $mm, $dd, $hh, $mi, $ss);
            $tymeTerm = SolarTime::fromYmdHms($yy, $mm, $dd, $hh, $mi, $ss)->getTerm()->getName();
            if ($c['jieQi'] !== $tymeTerm) {
                $diffs['switch']++;
                if (count($samples['switch'] ?? []) < 5) {
                    $samples['switch'][] = "$yy-$mm-$dd $hh:$mi:$ss ($delta s of $name): C={$c['jieQi']} tyme=$tymeTerm";
                }
            }
        }
    }
    for ($m = 1; $m <= 12; $m++) {
        $dim = (int) date('t', mktime(0, 0, 0, $m, 1, $y));
        for ($d = 1; $d <= $dim; $d++) {
            $days++;
            $c = Biyuanbo::lunarFromSolar($y, $m, $d, 12, 34, 56);
            $ld = SolarDay::fromYmd($y, $m, $d)->getLunarDay();
            $lm = $ld->getLunarMonth();
            $exp = [$lm->getYear(), $lm->getMonthValue(), $ld->getDay()];
            $act = [$c['year'], $c['month'], $c['day']];
            if ($exp !== $act) {
                $diffs['date']++;
                if (count($samples['date'] ?? []) < 5) {
                    $samples['date'][] = "$y-$m-$d: " . implode('/', $act) . ' vs ' . implode('/', $exp);
                }
            }
            $tymeTerm = SolarTime::fromYmdHms($y, $m, $d, 12, 34, 56)->getTerm()->getName();
            if ($c['jieQi'] !== $tymeTerm) {
                $diffs['term']++;
                if (count($samples['term'] ?? []) < 5) {
                    $samples['term'][] = "$y-$m-$d 12:34:56: C={$c['jieQi']} tyme=$tymeTerm";
                }
            }
        }
    }
}

printf("tyme4php parity %d-%d: days=%d terms=%d\n", $start, $end, $days, $terms);
foreach ($diffs as $k => $v) {
    echo "  {$k}: {$v}\n";
    foreach ($samples[$k] ?? [] as $s) {
        echo "    - {$s}\n";
    }
}
