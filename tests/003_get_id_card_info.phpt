--TEST--
Biyuanbo::getIdCardInfo
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
var_export(Biyuanbo::getIdCardInfo('440308199901101512'));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('362324198001010014'));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('610104620927690'));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('44040119580101000X'));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('140120197901010008'));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('411082198901010002'));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('411082198901010002', true));
echo "\n";
var_export(Biyuanbo::getIdCardInfo('440308199901101513'));
echo "\n";
?>
--EXPECT--
array (
  'addressCode' => '440308',
  'abandoned' => 0,
  'address' => '广东省深圳市盐田区',
  'addressTree' => 
  array (
    0 => '广东省',
    1 => '深圳市',
    2 => '盐田区',
  ),
  'birthdayCode' => '1999-01-10',
  'constellation' => '摩羯座',
  'chineseZodiac' => '卯兔',
  'sex' => 1,
  'length' => 18,
  'checkBit' => '2',
)
array (
  'addressCode' => '362324',
  'abandoned' => 1,
  'address' => '江西省宜春地区丰城县',
  'addressTree' => 
  array (
    0 => '江西省',
    1 => '宜春地区',
    2 => '丰城县',
  ),
  'birthdayCode' => '1980-01-01',
  'constellation' => '摩羯座',
  'chineseZodiac' => '申猴',
  'sex' => 1,
  'length' => 18,
  'checkBit' => '4',
)
array (
  'addressCode' => '610104',
  'abandoned' => 0,
  'address' => '陕西省西安市莲湖区',
  'addressTree' => 
  array (
    0 => '陕西省',
    1 => '西安市',
    2 => '莲湖区',
  ),
  'birthdayCode' => '1962-09-27',
  'constellation' => '天秤座',
  'chineseZodiac' => '寅虎',
  'sex' => 0,
  'length' => 15,
  'checkBit' => '',
)
array (
  'addressCode' => '440401',
  'abandoned' => 1,
  'address' => '广东省珠海市市辖区',
  'addressTree' => 
  array (
    0 => '广东省',
    1 => '珠海市',
    2 => '市辖区',
  ),
  'birthdayCode' => '1958-01-01',
  'constellation' => '摩羯座',
  'chineseZodiac' => '戌狗',
  'sex' => 0,
  'length' => 18,
  'checkBit' => 'X',
)
array (
  'addressCode' => '140120',
  'abandoned' => 1,
  'address' => '山西省太原市市区',
  'addressTree' => 
  array (
    0 => '山西省',
    1 => '太原市',
    2 => '市区',
  ),
  'birthdayCode' => '1979-01-01',
  'constellation' => '摩羯座',
  'chineseZodiac' => '未羊',
  'sex' => 0,
  'length' => 18,
  'checkBit' => '8',
)
array (
  'addressCode' => '411082',
  'abandoned' => 0,
  'address' => '河南省许昌市长葛市',
  'addressTree' => 
  array (
    0 => '河南省',
    1 => '许昌市',
    2 => '长葛市',
  ),
  'birthdayCode' => '1989-01-01',
  'constellation' => '摩羯座',
  'chineseZodiac' => '巳蛇',
  'sex' => 0,
  'length' => 18,
  'checkBit' => '2',
)
false
false
