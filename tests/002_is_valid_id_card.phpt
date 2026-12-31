--TEST--
Biyuanbo::isValidIdCard
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) die('skip biyuanbo extension not loaded'); ?>
--FILE--
<?php
$cases = [
    ['44030819990110', false, false],
    ['111111199901101512', false, false],
    ['440308199902301512', false, false],
    ['440308199901101513', false, false],
    ['610104620932690', false, false],
    ['11010119900307867X', false, false],
    ['500154199301135886', true, false],
    ['500154199301135886', false, true],
    ['110101199003078670', false, true],
    ['440308199901101512', false, true],
    ['500154199804106120', false, true],
    ['411082198901010002', true, false],
    ['411082198901010002', false, true],
    ['610104620927690', false, true],
    ['810000199408230021', false, true],
    ['830000199201300022', false, true],
    ['44040119580101000X', false, true],
    ['140120197901010008', false, true],
    ['441282198101011230', false, true],
];
foreach ($cases as [$id, $strict, $expected]) {
    $actual = Biyuanbo::isValidIdCard($id, $strict);
    if ($actual !== $expected) {
        echo "FAIL: $id strict=" . (int)$strict . " expected=" . (int)$expected . " actual=" . (int)$actual . "\n";
    }
}
echo "done\n";
?>
--EXPECT--
done
