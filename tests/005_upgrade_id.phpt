--TEST--
Biyuanbo::upgradeId
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
var_dump(Biyuanbo::upgradeId('610104620927690'));
var_dump(Biyuanbo::upgradeId('440308199901101513'));
var_dump(Biyuanbo::upgradeId('123'));
?>
--EXPECT--
string(18) "610104196209276908"
bool(false)
bool(false)
