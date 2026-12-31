--TEST--
Biyuanbo::fakeId
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
$ok = true;
for ($i = 0; $i < 1000; $i++) {
    if (!Biyuanbo::isValidIdCard(Biyuanbo::fakeId())) {
        $ok = false;
    }
}
var_dump($ok);
$cases = [
    [false, null, null, null],
    [true, '上海市', '2000', 1],
    [true, '黄浦区', '2001', 0],
    [true, '江苏省', '200001', 1],
    [true, '南京市', '2002', 0],
    [true, '秦淮区', '2003', 0],
    [true, '台湾省', '20181010', 0],
    [true, '香港特别行政区', '20181010', 1],
    [true, '澳门特别行政区', '20181111', 0],
];
foreach ($cases as $args) {
    $id = Biyuanbo::fakeId(...$args);
    $info = Biyuanbo::getIdCardInfo($id);
    var_dump(is_string($id) && is_array($info) && $info['length'] === ($args[0] ? 18 : 15));
}
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
