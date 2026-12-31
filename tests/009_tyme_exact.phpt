--TEST--
Biyuanbo solar term switches at exact instant (tyme4php 1.5.4)
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
$cases = [
    [2020, 2, 4, 12, 34, 56],
    [2020, 2, 4, 17, 3, 18],
    [2020, 2, 4, 17, 3, 19],
    [1912, 11, 22, 23, 48, 7],
    [1912, 11, 22, 23, 48, 8],
    [2025, 2, 3, 22, 10, 27],
    [2025, 2, 3, 22, 10, 28],
];
foreach ($cases as [$y, $m, $d, $h, $i, $s]) {
    $r = Biyuanbo::lunarFromSolar($y, $m, $d, $h, $i, $s);
    printf("%04d-%02d-%02d %02d:%02d:%02d => %s %s %s %s\n",
        $y, $m, $d, $h, $i, $s,
        $r['jieQi'], $r['jie'] !== '' ? 'jie' : ($r['qi'] !== '' ? 'qi' : '-'),
        $r['yearGanZhiExact'], $r['monthGanZhiExact']);
}
?>
--EXPECT--
2020-02-04 12:34:56 => 大寒 qi 己亥 丁丑
2020-02-04 17:03:18 => 大寒 qi 己亥 丁丑
2020-02-04 17:03:19 => 立春 jie 庚子 戊寅
1912-11-22 23:48:07 => 立冬 jie 壬子 辛亥
1912-11-22 23:48:08 => 小雪 qi 壬子 辛亥
2025-02-03 22:10:27 => 大寒 qi 甲辰 丁丑
2025-02-03 22:10:28 => 立春 jie 乙巳 戊寅
