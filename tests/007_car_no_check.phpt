--TEST--
Biyuanbo::carNoCheck parity with the five original PCRE patterns
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
declare(strict_types=1);
$samples = [
    '粤B12345', '京A1234学', '粤B1234挂', '粤BD12345', '粤BF12345',
    '粤B12345D', '粤B12345F', '琼A12345', '琼I12345', '琼O12345',
    'WJ京A1234警', 'WJ粤B1234X', 'A123456',
    '粤I12345', '粤O12345', '粤B1I345', '粤B1234O',
    "粤B12345\n", "粤B12345\n\n", '粤b12345',
    '粤B1234', '粤B123456', '京A12345', '京A12345警', '',
    "\xFF\xFE", '粤B1234港', '粤B1234澳', '使A12345', '领A12345',
    "琼I12345\n",
];
foreach ($samples as $s) {
    echo var_export(Biyuanbo::carNoCheck($s), true), "\n";
}
$ref = '粤B12345'; $alias = &$ref;
var_dump(Biyuanbo::carNoCheck($alias));
var_dump(biyuanbo_car_no_check($alias) === Biyuanbo::carNoCheck('粤B12345'));
?>
--EXPECT--
true
true
true
true
true
true
true
true
true
true
true
true
false
false
false
false
false
true
false
false
false
false
true
false
false
false
true
true
true
true
true
bool(true)
bool(true)
