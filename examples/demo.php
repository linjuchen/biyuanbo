<?php
/**
 * 示例：同时演示四个上游项目的兼容 API 与联动用法。
 * 用法：php examples/demo.php
 */

declare(strict_types=1);

$root = dirname(__DIR__);
require_once $root . '/lib/pinyin_fallback.php';
require_once $root . '/lib/isbn_fallback.php';
require_once $root . '/lib/pinyin_compat.php';
require_once $root . '/lib/isbn_compat.php';

use Biyuanbo\Chinese;
use Biyuanbo\Converter;
use Biyuanbo\Pinyin;
use Biyuanbo\ToneStyle;
use Biyuanbo\Isbn\Isbn;

echo "=== 词典信息 ===\n";
print_r(biyuanbo_pinyin_info());
echo "=== ISBN 数据信息 ===\n";
print_r(biyuanbo_isbn_info());

echo "\n=== 1. overtrue/pinyin 兼容 API ===\n";
echo 'sentence: ' . Pinyin::sentence('带着希望去旅行，比到达终点更美好') . "\n";
echo 'number: ' . Pinyin::sentence('你好', ToneStyle::NUMBER) . "\n";
echo 'permalink: ' . Pinyin::permalink('带着希望去旅行', '.') . "\n";
echo 'name: ' . Pinyin::name('单某某', 'none')->join('-') . "\n";
echo 'heteronym: ' . json_encode(Pinyin::heteronym('重庆')->toArray(), JSON_UNESCAPED_UNICODE) . "\n";

echo "\n=== 2. tekintian/pinyin 兼容 API ===\n";
$tk = new Converter();
echo 'convert: ' . $tk->convert('你好，世界！') . "\n";
echo 'with tone: ' . $tk->convert('你好，世界！', ' ', true) . "\n";
echo 'replace: ' . $tk->convert('你好$世界', ' ', false, ['mode' => 'replace', 'map' => ['$' => 'dollar']]) . "\n";
echo 'url slug: ' . $tk->getUrlSlug('带着希望去旅行') . "\n";
echo 'Unihan 扩展 B 生僻字: ' . implode(' ', biyuanbo_pinyin_chars("\u{20000}")) . "\n";

echo "\n=== 3. hanson/chinese 简繁互转 ===\n";
echo 'traditional: ' . Chinese::traditional('中国人中国人123abc') . "\n";
echo 'simplified: ' . Chinese::simplified('中國人中国人123abc') . "\n";
echo 'isChinese: ' . var_export(Chinese::isChinese('你好'), true) . "\n";

echo "\n=== 4. 三者联动：繁体原文 -> 简体 -> 拼音/链接 ===\n";
$traditional = '帶著希望去旅行，比到達終點更美好';
$simplified = Chinese::simplified($traditional);
echo '简体: ' . $simplified . "\n";
echo '拼音: ' . Pinyin::sentence($simplified) . "\n";
echo 'Slug: ' . Pinyin::permalink($simplified) . "\n";

echo "\n=== 5. 运行时自定义映射 ===\n";
biyuanbo_pinyin_add_custom('亜', ['yà']);
echo 'custom: ' . implode(' ', biyuanbo_pinyin_sentence('亜')) . "\n";
biyuanbo_pinyin_clear_custom();

echo "\n=== 6. nicebooks/isbn 兼容 API（英文组名 + 中文翻译字段） ===\n";
$result = biyuanbo_isbn_parse('978-1-338-87893-6');
echo '英文组名: ' . $result['registration_group_name'] . "\n";
echo '中文组名: ' . $result['registration_group_name_zh'] . "\n";
echo '格式化:   ' . $result['formatted'] . "\n";
echo 'ISBN-10:  ' . biyuanbo_isbn_to10('978-1-338-87893-6') . "\n";
echo 'ISBN-13:  ' . biyuanbo_isbn_to13('1-338-87893-X') . "\n";
$book = Isbn::of('9781338878936');
echo '面向对象: ' . $book->getRegistrationGroup()->name . ' / ' .
     $book->getRegistrationGroup()->nameZh . "\n";
echo '中国香港组(978-962): ' . biyuanbo_isbn_group_name_zh('Hong Kong, China') . "\n";
echo '中国台湾组(978-957): ' . biyuanbo_isbn_group_name_zh('Taiwan') . "\n";
