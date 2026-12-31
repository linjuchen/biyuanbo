--TEST--
Procedural API parity
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
var_dump(biyuanbo_is_valid_id_card('440308199901101512'));
var_dump(biyuanbo_get_id_card_info('440308199901101512') === Biyuanbo::getIdCardInfo('440308199901101512'));
var_dump(biyuanbo_upgrade_id('610104620927690'));
var_dump(is_string(biyuanbo_fake_id()));
var_dump(biyuanbo_version() === BIYUANBO_VERSION);
var_dump(biyuanbo_car_no_check('粤B12345') === Biyuanbo::carNoCheck('粤B12345'));
?>
--EXPECT--
bool(true)
bool(true)
string(18) "610104196209276908"
bool(true)
bool(true)
bool(true)
