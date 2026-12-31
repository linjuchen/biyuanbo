<?php
/**
 * 统一测试脚本：扩展加载时测试 C 实现，否则测试纯 PHP 回退实现。
 * 用法：php tests/run.php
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
use Biyuanbo\Isbn\Isbn;
use Biyuanbo\Isbn\IsbnStats;
use Biyuanbo\Isbn\RegistrationGroup;

$pass = 0;
$fail = 0;

function check(string $name, mixed $actual, mixed $expected): void
{
    global $pass, $fail;
    if ($actual === $expected) {
        $pass++;
        return;
    }
    $fail++;
    echo "FAIL [{$name}]\n  期望: " . var_export($expected, true) .
         "\n  实际: " . var_export($actual, true) . "\n";
}

echo '运行模式: ' . (extension_loaded('biyuanbo') ? 'C 扩展' : '纯 PHP 回退') . "\n";

// ---- overtrue/pinyin API ----
check('sentence', Pinyin::sentence('带着希望去旅行，比到达终点更美好')->join(' '),
    'dài zhe xī wàng qù lǚ xíng ， bǐ dào dá zhōng diǎn gèng měi hǎo');
check('sentence none', Pinyin::sentence('你好，世界', 'none')->join(' '), 'ni hao ， shi jie');
check('sentence number', Pinyin::sentence('你好', 'number')->join(' '), 'ni3 hao3');
check('fullSentence', Pinyin::fullSentence('ル是片假名，π是希腊字母', 'none')->join(' '),
    'ル shi pian jia ming ，π shi xi la zi mu');
check('permalink', Pinyin::permalink('带着希望去旅行'), 'dai-zhe-xi-wang-qu-lv-xing');
check('permalink dot', Pinyin::permalink('带着希望去旅行', '.'), 'dai.zhe.xi.wang.qu.lv.xing');
check('abbr numeric', Pinyin::abbr('你好2018！')->join(''), 'nh2018');
check('abbr english', Pinyin::abbr('Happy New Year! 2018！')->join(''), 'HNY2018');
check('abbr preserve', Pinyin::abbr('CGV电影院', false, true)->join(''), 'CGVdyy');
check('nameAbbr', Pinyin::nameAbbr('单单单')->join('-'), 's-d-d');
check('name', Pinyin::name('单某某', 'none')->join('-'), 'shan-mou-mou');
check('passportName', Pinyin::passportName('吕小布')->join('-'), 'lyu-xiao-bu');
check('heteronym', Pinyin::heteronym('重庆')->toArray(),
    ['重' => ['zhòng', 'chóng', 'tóng'], '庆' => ['qìng']]);
check('heteronymAsList', Pinyin::heteronymAsList('重庆重庆')->toArray(),
    [['重' => ['zhòng', 'chóng', 'tóng']], ['庆' => ['qìng']],
     ['重' => ['zhòng', 'chóng', 'tóng']], ['庆' => ['qìng']]]);
check('chars', Pinyin::chars('重庆')->toArray(), ['重' => 'zhòng', '庆' => 'qìng']);
check('yuToYu', implode(' ', biyuanbo_pinyin_convert('旅行', ['toneStyle' => 'none', 'yuTo' => 'yu'])), 'lyu xing');
check('yuToU', implode(' ', biyuanbo_pinyin_convert('旅行', ['toneStyle' => 'none', 'yuTo' => 'u'])), 'lu xing');

// ---- tekintian/pinyin API ----
$tk = new Converter();
check('tk convert', $tk->convert('你好，世界！'), 'ni hao shi jie');
check('tk convert tone', $tk->convert('你好，世界！', ' ', true), 'nǐ hǎo shì jiè');
check('tk keep', $tk->convert('你好$世界', ' ', false, 'keep'), 'ni hao $ shi jie');
check('tk delete', $tk->convert('你好$世界', ' ', false, 'delete'), 'ni hao shi jie');
check('tk replace', $tk->convert('你好$世界', ' ', false, ['mode' => 'replace', 'map' => ['$' => 'dollar']]),
    'ni hao dollar shi jie');
check('tk slug', $tk->getUrlSlug('带着希望去旅行'), 'dai-zhe-xi-wang-qu-lv-xing');
check('tk custom', (function () use ($tk): string {
    $tk->addCustomPinyin('亜', 'yà');
    $res = $tk->convert('亜', ' ', true);
    $tk->clearCache();
    return $res;
})(), 'yà');

// ---- Unihan 生僻字覆盖（tekintian 补充） ----
check('unihan ext B', implode(' ', biyuanbo_pinyin_chars("\u{20000}")), 'hē');

// ---- hanson/chinese API ----
check('traditional', Chinese::traditional('中国人中国人123abc'), '中國人中國人123abc');
check('simplified', Chinese::simplified('中國人中国人123abc'), '中国人中国人123abc');
check('isChinese true', Chinese::isChinese('你好'), true);
check('isChinese false', Chinese::isChinese('你好123'), false);
check('hasChinese', Chinese::hasChinese('abc中国'), true);
check('toArray', Chinese::toArray('中A'), ['中', 'A']);

// ---- 三者联动：先简转繁再转拼音 ----
check('script + pinyin', implode(' ', biyuanbo_pinyin_convert('中國', ['script' => 'simplified'])),
    'zhōng guó');

// ---- 词典统计 ----
$info = biyuanbo_pinyin_info();
check('words >= 73000', $info['words'] >= 73000, true);
check('chars >= 44000', $info['chars'] >= 44000, true);
check('s2t > 1000', $info['simplified_to_traditional'] > 1000, true);

// ---- 异常 ----
$threw = false;
try {
    Pinyin::permalink('你好', '/');
} catch (InvalidArgumentException) {
    $threw = true;
}
check('invalid delimiter throws', $threw, true);

// ---- nicebooks/isbn API + 中文组名 ----
$parsed = biyuanbo_isbn_parse('978-1-338-87893-6');
check('isbn parse parts', $parsed['parts'], ['978', '1', '338', '87893', '6']);
check('isbn parse formatted', $parsed['formatted'], '978-1-338-87893-6');
check('isbn parse name (en)', $parsed['registration_group_name'], 'English language');
check('isbn parse name_zh', $parsed['registration_group_name_zh'], '英语');
check('isbn group name_zh', $parsed['registration_group']['name_zh'], '英语');
check('isbn to10', biyuanbo_isbn_to10('978-1-338-87893-6'), '133887893X');
check('isbn to13', biyuanbo_isbn_to13('1-338-87893-X'), '9781338878936');
check('isbn equal 10/13', biyuanbo_isbn_equal('978-0-399-16534-4', '0-399-16534-7'), true);
check('isbn validate bad check', biyuanbo_isbn_validate('978-1-338-87893-7'), false);
check('isbn 979 not to10', biyuanbo_isbn_to10('9791000000008'), null);
check('isbn invalid non-ascii', biyuanbo_isbn_parse('978-1-338-87893-你好'), null);
check('isbn group name zh lookup', biyuanbo_isbn_group_name_zh('English language'), '英语');
check('isbn groups count', count(biyuanbo_isbn_groups()), 287);
check('isbn stats groupCount', IsbnStats::getGroupCount(), 287);
check('isbn stats validIsbnCount', IsbnStats::getValidIsbnCount(), 1029040060);
$book = Isbn::of('9781338878936');
check('isbn class valid', $book->isValid(), true);
check('isbn class formatted', $book->toFormattedString(), '978-1-338-87893-6');
check('isbn class group en', $book->getRegistrationGroup()->name, 'English language');
check('isbn class group zh', $book->getRegistrationGroup()->nameZh, '英语');
check('isbn class publisher', $book->getPublisherIdentifier(), '338');
check('isbn class title', $book->getTitleIdentifier(), '87893');
check('isbn class to10', $book->to10()->toString(), '133887893X');
check('registration group all', count(RegistrationGroup::all()), 287);
$zhNotFound = biyuanbo_isbn_group_name_zh('Unknown group');
check('isbn unknown group name passthrough', $zhNotFound, 'Unknown group');
$threw = false;
try {
    Isbn::of('9781338878937');
} catch (\Biyuanbo\Isbn\InvalidIsbnException) {
    $threw = true;
}
check('isbn invalid throws', $threw, true);

echo "\n结果: {$pass} 通过, {$fail} 失败\n";
exit($fail === 0 ? 0 : 1);
