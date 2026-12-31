--TEST--
isbn: validation, conversion, grouping, formatting and Chinese group name translation
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) echo 'skip pinyin extension not loaded'; ?>
--FILE--
<?php
echo "info: ", biyuanbo_isbn_info()['groups'], " groups, ", biyuanbo_isbn_info()['rules'], " rules, ", biyuanbo_isbn_info()['names'], " names\n";
$p = biyuanbo_isbn_parse('978-1-338-87893-6');
echo "valid: ", var_export($p['valid'], true), " formatted: ", $p['formatted'], "\n";
echo "parts: ", implode('|', $p['parts']), "\n";
echo "name: ", $p['registration_group_name'], " / ", $p['registration_group_name_zh'], "\n";
echo "to10: ", biyuanbo_isbn_to10('978-1-338-87893-6'), " to13: ", biyuanbo_isbn_to13('1-338-87893-X'), "\n";
echo "equal: ", var_export(biyuanbo_isbn_equal('978-0-399-16534-4', '0-399-16534-7'), true), "\n";
echo "bad: ", var_export(biyuanbo_isbn_validate('978-1-338-87893-7'), true), "\n";
echo "979to10: ", var_export(biyuanbo_isbn_to10('9791000000008'), true), "\n";
echo "zh: ", biyuanbo_isbn_group_name_zh('Hong Kong, China'), " / ", biyuanbo_isbn_group_name_zh('Taiwan'), "\n";
echo "zhUnknown: ", biyuanbo_isbn_group_name_zh('Unknown'), "\n";
echo "groups: ", count(biyuanbo_isbn_groups()), "\n";
?>
--EXPECT--
info: 287 groups, 1717 rules, 144 names
valid: true formatted: 978-1-338-87893-6
parts: 978|1|338|87893|6
name: English language / 英语
to10: 133887893X to13: 9781338878936
equal: true
bad: false
979to10: NULL
zh: 中国香港 / 中国台湾
zhUnknown: Unknown
groups: 287
