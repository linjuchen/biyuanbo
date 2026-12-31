--TEST--
pinyin: basic conversion, tone styles, names, heteronym, permalink, abbr, special chars and simplified/traditional
--SKIPIF--
<?php if (!extension_loaded('biyuanbo')) echo 'skip pinyin extension not loaded'; ?>
--FILE--
<?php
echo "info: ", biyuanbo_pinyin_info()['words'], " words, ", biyuanbo_pinyin_info()['chars'], " chars\n";
echo "sentence: ", implode(' ', biyuanbo_pinyin_sentence('带着希望去旅行，比到达终点更美好')), "\n";
echo "none: ", implode(' ', biyuanbo_pinyin_sentence('你好，世界', 'none')), "\n";
echo "number: ", implode(' ', biyuanbo_pinyin_sentence('你好', 'number')), "\n";
echo "full: ", implode(' ', biyuanbo_pinyin_full_sentence('ル是片假名，π是希腊字母', 'none')), "\n";
echo "permalink: ", biyuanbo_pinyin_permalink('带着希望去旅行'), "\n";
echo "abbr: ", implode('', biyuanbo_pinyin_abbr('Happy New Year! 2018！')), "\n";
echo "nameAbbr: ", implode('-', biyuanbo_pinyin_name_abbr('单单单')), "\n";
echo "name: ", implode('-', biyuanbo_pinyin_name('单某某', 'none')), "\n";
echo "passport: ", implode('-', biyuanbo_pinyin_passport_name('吕小布')), "\n";
echo "heteronym: ", json_encode(biyuanbo_pinyin_heteronym('重庆'), JSON_UNESCAPED_UNICODE), "\n";
echo "chars: ", json_encode(biyuanbo_pinyin_chars('重庆'), JSON_UNESCAPED_UNICODE), "\n";
echo "tk: ", biyuanbo_pinyin_tk_convert('你好，世界！'), "\n";
echo "tk tone: ", biyuanbo_pinyin_tk_convert('你好，世界！', ' ', true), "\n";
echo "tk keep: ", biyuanbo_pinyin_tk_convert('你好$世界', ' ', false, 'keep'), "\n";
echo "tk replace: ", biyuanbo_pinyin_tk_convert('你好$世界', ' ', false, ['mode' => 'replace', 'map' => ['$' => 'dollar']]), "\n";
echo "t2s: ", biyuanbo_pinyin_to_simplified('中國人123abc'), "\n";
echo "s2t: ", biyuanbo_pinyin_to_traditional('中国人123abc'), "\n";
echo "isChinese: ", var_export(biyuanbo_pinyin_is_chinese('你好'), true), "\n";
biyuanbo_pinyin_add_custom('亜', 'yà');
echo "custom: ", implode(' ', biyuanbo_pinyin_convert('亜', ['toneStyle' => 'symbol'])), "\n";
biyuanbo_pinyin_clear_custom();
echo "yuToYu: ", implode(' ', biyuanbo_pinyin_convert('旅行', ['toneStyle' => 'none', 'yuTo' => 'yu'])), "\n";
echo "script: ", implode(' ', biyuanbo_pinyin_convert('中國', ['script' => 'simplified'])), "\n";
?>
--EXPECT--
info: 73500 words, 44116 chars
sentence: dài zhe xī wàng qù lǚ xíng ， bǐ dào dá zhōng diǎn gèng měi hǎo
none: ni hao ， shi jie
number: ni3 hao3
full: ル shi pian jia ming ，π shi xi la zi mu
permalink: dai-zhe-xi-wang-qu-lv-xing
abbr: HNY2018
nameAbbr: s-d-d
name: shan-mou-mou
passport: lyu-xiao-bu
heteronym: {"重":["zhòng","chóng","tóng"],"庆":["qìng"]}
chars: {"重":"zhòng","庆":"qìng"}
tk: ni hao shi jie
tk tone: nǐ hǎo shì jiè
tk keep: ni hao $ shi jie
tk replace: ni hao dollar shi jie
t2s: 中国人123abc
s2t: 中國人123abc
isChinese: true
custom: yà
yuToYu: lyu xing
script: zhōng guó
