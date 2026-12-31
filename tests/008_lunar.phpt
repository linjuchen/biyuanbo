--TEST--
Biyuanbo lunar calendar parity with 6tail/tyme4php 1.5.4
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
$cases = [
    [1900, 1, 1, 1899, 12, 1, '己亥', '丙子', '甲戌'],
    [2023, 3, 22, 2023, -2, 1, '癸卯', '乙卯', '己卯'],
    [2024, 2, 10, 2024, 1, 1, '甲辰', '丙寅', '甲辰'],
    [2025, 7, 25, 2025, -6, 1, '乙巳', '癸未', '乙未'],
    [2026, 12, 30, 2026, 11, 22, '丙午', '庚子', '戊寅'],
    [2100, 12, 31, 2100, 12, 1, '庚申', '戊子', '丁未'],
];
foreach ($cases as [$y, $m, $d, $ly, $lm, $ld, $ygz, $mgz, $dgz]) {
    $r = Biyuanbo::lunarFromSolar($y, $m, $d, 12, 0, 0);
    var_dump([$r['year'], $r['month'], $r['day'], $r['yearGanZhi'], $r['monthGanZhi'], $r['dayGanZhi']]);
    $s = Biyuanbo::solarFromLunar($ly, $lm, $ld, 12, 0, 0);
    var_dump([$s['solar'], $s['yearGanZhi'], $s['monthGanZhi'], $s['dayGanZhi']]);
}
var_dump(Biyuanbo::lunarFromSolar(2026, 2, 30));
var_dump(Biyuanbo::solarFromLunar(2026, 2, 30));
var_dump(Biyuanbo::lunarYearInfo(2025)['leapMonth']);
var_dump(Biyuanbo::lunarYearInfo(2025)['dayCount']);
var_dump(Biyuanbo::lunarYearInfo(2026)['leapMonth']);
$jq = Biyuanbo::jieQi(2026);
var_dump(count($jq), $jq['立春'], $jq['冬至']);
var_dump(biyuanbo_lunar_from_solar(2024, 2, 10)['monthInChinese']);
var_dump(biyuanbo_solar_from_lunar(2023, -2, 1)['solarYmd']);
?>
--EXPECT--
array(6) {
  [0]=>
  int(1899)
  [1]=>
  int(12)
  [2]=>
  int(1)
  [3]=>
  string(6) "己亥"
  [4]=>
  string(6) "丙子"
  [5]=>
  string(6) "甲戌"
}
array(4) {
  [0]=>
  string(19) "1900-01-01 12:00:00"
  [1]=>
  string(6) "己亥"
  [2]=>
  string(6) "丙子"
  [3]=>
  string(6) "甲戌"
}
array(6) {
  [0]=>
  int(2023)
  [1]=>
  int(-2)
  [2]=>
  int(1)
  [3]=>
  string(6) "癸卯"
  [4]=>
  string(6) "乙卯"
  [5]=>
  string(6) "己卯"
}
array(4) {
  [0]=>
  string(19) "2023-03-22 12:00:00"
  [1]=>
  string(6) "癸卯"
  [2]=>
  string(6) "乙卯"
  [3]=>
  string(6) "己卯"
}
array(6) {
  [0]=>
  int(2024)
  [1]=>
  int(1)
  [2]=>
  int(1)
  [3]=>
  string(6) "甲辰"
  [4]=>
  string(6) "丙寅"
  [5]=>
  string(6) "甲辰"
}
array(4) {
  [0]=>
  string(19) "2024-02-10 12:00:00"
  [1]=>
  string(6) "甲辰"
  [2]=>
  string(6) "丙寅"
  [3]=>
  string(6) "甲辰"
}
array(6) {
  [0]=>
  int(2025)
  [1]=>
  int(-6)
  [2]=>
  int(1)
  [3]=>
  string(6) "乙巳"
  [4]=>
  string(6) "癸未"
  [5]=>
  string(6) "乙未"
}
array(4) {
  [0]=>
  string(19) "2025-07-25 12:00:00"
  [1]=>
  string(6) "乙巳"
  [2]=>
  string(6) "癸未"
  [3]=>
  string(6) "乙未"
}
array(6) {
  [0]=>
  int(2026)
  [1]=>
  int(11)
  [2]=>
  int(22)
  [3]=>
  string(6) "丙午"
  [4]=>
  string(6) "庚子"
  [5]=>
  string(6) "戊寅"
}
array(4) {
  [0]=>
  string(19) "2026-12-30 12:00:00"
  [1]=>
  string(6) "丙午"
  [2]=>
  string(6) "庚子"
  [3]=>
  string(6) "戊寅"
}
array(6) {
  [0]=>
  int(2100)
  [1]=>
  int(12)
  [2]=>
  int(1)
  [3]=>
  string(6) "庚申"
  [4]=>
  string(6) "戊子"
  [5]=>
  string(6) "丁未"
}
array(4) {
  [0]=>
  string(19) "2100-12-31 12:00:00"
  [1]=>
  string(6) "庚申"
  [2]=>
  string(6) "戊子"
  [3]=>
  string(6) "丁未"
}
bool(false)
bool(false)
int(6)
int(384)
int(0)
int(24)
string(19) "2026-02-04 04:02:08"
string(19) "2026-12-22 04:50:14"
string(3) "正"
string(10) "2023-03-22"
