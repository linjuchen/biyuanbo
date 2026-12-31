# biyuanbo PHP 扩展方法参考（API）

> 扩展版本：`1.4.1`（常量 `BIYUANBO_VERSION`）  
> 加载方式：`extension=biyuanbo`，验证：`php --ri biyuanbo` 或 `php -m | grep biyuanbo`  
> 导出总数：**47 个过程函数** + **主类 `Biyuanbo` 的 11 个静态方法** + **1 个常量**  
> 源码依据：`biyuanbo.stub.php`、`biyuanbo_arginfo.h`、`biyuanbo.c`、`biyuanbo_pinyin.c`

## 目录

- [命名约定](#命名约定)
- [一、主类 Biyuanbo 方法总览](#一主类-biyuanbo-方法总览)
- [二、身份证 / 居住证与证号校验](#二身份证--居住证与证号校验)
- [三、农历与节气](#三农历与节气)
- [四、拼音过程函数（biyuanbo_pinyin_*）](#四拼音过程函数biyuanbo_pinyin_)
- [五、ISBN 过程函数（biyuanbo_isbn_*）](#五isbn-过程函数biyuanbo_isbn_)
- [六、版本、常量与 INI 配置](#六版本常量与-ini-配置)
- [七、兼容类与纯 PHP 回退](#七兼容类与纯-php-回退)
- [八、快速示例](#八快速示例)

## 命名约定

| 类型 | 命名规则 | 示例 |
| --- | --- | --- |
| 主类静态方法 | camelCase | `Biyuanbo::isValidIdCard()`、`Biyuanbo::lunarFromSolar()` |
| 核心过程函数 | `biyuanbo_` + snake_case | `biyuanbo_is_valid_id_card()`、`biyuanbo_lunar_from_solar()` |
| 拼音过程函数 | `biyuanbo_pinyin_` 前缀 | `biyuanbo_pinyin_sentence()` |
| ISBN 过程函数 | `biyuanbo_isbn_` 前缀 | `biyuanbo_isbn_parse()` |
| 常量 | 全大写 | `BIYUANBO_VERSION` |

`Biyuanbo` 为 `final class`，类名不区分大小写；11 个方法均为 `public static`，也可在实例上调用。核心的 11 个类方法与 11 个同名过程函数一一对应（参数、返回值完全一致）。入参非法、日期不存在或号码不合法时，按签名返回 `false` / `null`。

---

## 一、主类 Biyuanbo 方法总览

| # | 类方法 | 对应过程函数 | 返回类型 | 功能 |
| --- | --- | --- | --- | --- |
| 1 | `Biyuanbo::isValidIdCard(string $id, bool $strictMode = false)` | `biyuanbo_is_valid_id_card()` | `bool` | 校验居民身份证/居住证 |
| 2 | `Biyuanbo::getIdCardInfo(string $id, bool $strictMode = false)` | `biyuanbo_get_id_card_info()` | `array\|false` | 解析身份证/居住证信息 |
| 3 | `Biyuanbo::fakeId(bool $isEighteen = true, ?string $address = null, string\|int\|null $birthday = null, ?int $sex = null)` | `biyuanbo_fake_id()` | `string` | 生成可通过校验的测试号码 |
| 4 | `Biyuanbo::upgradeId(string $id)` | `biyuanbo_upgrade_id()` | `string\|false` | 15 位身份证升级为 18 位 |
| 5 | `Biyuanbo::version()` | `biyuanbo_version()` | `string` | 返回扩展版本 |
| 6 | `Biyuanbo::carNoCheck(string $car_no)` | `biyuanbo_car_no_check()` | `bool` | 机动车号牌格式校验 |
| 7 | `Biyuanbo::isBankCard(string $card_number)` | `biyuanbo_is_bank_card()` | `bool` | 银行卡号 Luhn 校验 |
| 8 | `Biyuanbo::lunarFromSolar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0)` | `biyuanbo_lunar_from_solar()` | `array\|false` | 公历转农历 |
| 9 | `Biyuanbo::solarFromLunar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0)` | `biyuanbo_solar_from_lunar()` | `array\|false` | 农历转公历 |
| 10 | `Biyuanbo::lunarYearInfo(int $year)` | `biyuanbo_lunar_year_info()` | `array\|false` | 农历年信息 |
| 11 | `Biyuanbo::jieQi(int $year)` | `biyuanbo_jie_qi()` | `array\|false` | 公历年内 24 节气精确时刻 |

---

## 二、身份证 / 居住证与证号校验

### `Biyuanbo::isValidIdCard()` / `biyuanbo_is_valid_id_card()`

```php
public static function isValidIdCard(string $id, bool $strictMode = false): bool
function biyuanbo_is_valid_id_card(string $id, bool $strictMode = false): bool
```

校验中华人民共和国居民身份证（15/18 位）及中国香港、中国澳门、中国台湾居民居住证（18 位）的合法性：地址码、出生日期、顺序码、ISO 7064:1983 MOD 11-2 校验位。

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `$id` | 必填 | 身份证号码；18 位校验位接受数字或大小写 `X` |
| `$strictMode` | `false` | `true` 时额外校验地址码正式启用年份与出生年份一致；默认兼容晚报户口等历史情形 |

### `Biyuanbo::getIdCardInfo()` / `biyuanbo_get_id_card_info()`

```php
public static function getIdCardInfo(string $id, bool $strictMode = false): array|false
function biyuanbo_get_id_card_info(string $id, bool $strictMode = false): array|false
```

号码合法时返回解析结果，否则返回 `false`。字段如下：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `addressCode` | string | 6 位行政区划代码 |
| `abandoned` | int | 地址码是否已废弃（`0`/`1`） |
| `address` | string | 完整地址名称 |
| `addressTree` | array | `[省, 市, 区]` 三级地址树（可不足 3 级） |
| `birthdayCode` | string | `YYYY-MM-DD` 出生日期 |
| `constellation` | string | 星座 |
| `chineseZodiac` | string | 生肖，如 `卯兔` |
| `sex` | int | `1` 男、`0` 女（顺序码末位奇男偶女） |
| `length` | int | `15` 或 `18` |
| `checkBit` | string | 18 位校验位（15 位为计算得出的补位） |

### `Biyuanbo::fakeId()` / `biyuanbo_fake_id()`

```php
public static function fakeId(bool $isEighteen = true, ?string $address = null, string|int|null $birthday = null, ?int $sex = null): string
function biyuanbo_fake_id(bool $isEighteen = true, ?string $address = null, string|int|null $birthday = null, ?int $sex = null): string
```

生成可通过 `isValidIdCard()` 的测试用号码。

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `$isEighteen` | `true` | `true` 生成 18 位，`false` 生成 15 位 |
| `$address` | `null` | 地址名称或 6 位地址码，如 `'上海市'` |
| `$birthday` | `null` | 生日，支持年份整数（如 `2000`）或 `YYYY-MM-DD` / `YYYYMMDD` 字符串 |
| `$sex` | `null` | `1` 男、`0` 女 |

### `Biyuanbo::upgradeId()` / `biyuanbo_upgrade_id()`

```php
public static function upgradeId(string $id): string|false
function biyuanbo_upgrade_id(string $id): string|false
```

将 15 位居民身份证升级为 18 位（补 `'19'` 世纪位并重算校验位）；输入非法时返回 `false`。复刻上游 `_generateShortType()` 取前 15 位的行为。

### `Biyuanbo::carNoCheck()` / `biyuanbo_car_no_check()`

```php
public static function carNoCheck(string $car_no): bool
function biyuanbo_car_no_check(string $car_no): bool
```

纯 C 逐码点匹配等价复刻 5 条 `/u` PCRE 规则：普通蓝牌、海南宽松发牌机关、新能源、武警及挂学警港澳等特殊号牌。要求整串为合法 UTF-8，不自动转大写，发牌机关不含 `I`/`O`。

### `Biyuanbo::isBankCard()` / `biyuanbo_is_bank_card()`

```php
public static function isBankCard(string $card_number): bool
function biyuanbo_is_bank_card(string $card_number): bool
```

银行卡号 Luhn 校验。

---

## 三、农历与节气

以 `6tail/tyme4php` v1.5.4 为基准，纯 C 移植寿星天文历算法。支持范围主要为 1900–2100 年；节气切换按**精确交节时刻**（秒级）判定，而非交节当天 00:00:00。

### `Biyuanbo::lunarFromSolar()` / `biyuanbo_lunar_from_solar()`

```php
public static function lunarFromSolar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false
function biyuanbo_lunar_from_solar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false
```

公历转农历；日期不存在或超出支持范围返回 `false`。返回约 50 个字段：

| 分类 | 字段 |
| --- | --- |
| 农历年月日时分秒 | `year`、`month`（闰月为负数）、`day`、`hour`、`minute`、`second` |
| 中文日期 | `monthInChinese`（如 `闰二`）、`dayInChinese`（如 `初一`）、`season` |
| 年干支/生肖（三套口径） | `yearGan`、`yearZhi`、`yearGanZhi`；`yearGanByLiChun`、`yearZhiByLiChun`、`yearGanZhiByLiChun`、`yearShengXiaoByLiChun`；`yearGanExact`、`yearZhiExact`、`yearGanZhiExact`、`yearShengXiaoExact`；`yearShengXiao` |
| 月干支/生肖 | `monthGan`、`monthZhi`、`monthGanZhi`、`monthGanZhiExact`、`monthShengXiao` |
| 日干支/生肖 | `dayGan`、`dayZhi`、`dayGanZhi`、`dayGanZhiExact`、`dayGanZhiExact2`、`dayShengXiao` |
| 时干支/生肖 | `timeGan`、`timeZhi`、`timeGanZhi`、`timeShengXiao` |
| 节气（精确时刻口径） | `jieQi`、`jie`（节）、`qi`（气）；非交节日为空串 |
| 星期/星座 | `week`（0–6）、`weekInChinese`、`xingZuo` |
| 公历与年信息 | `solarYmd`（`Y-m-d`）、`solar`（`Y-m-d H:i:s`）、`leapMonth`（闰几月，0 为无闰）、`yearDayCount` |

### `Biyuanbo::solarFromLunar()` / `biyuanbo_solar_from_lunar()`

```php
public static function solarFromLunar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false
function biyuanbo_solar_from_lunar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array|false
```

农历转公历。`$month` 为负数表示闰月（如 `-2` 表示闰二月）；返回结构与 `lunarFromSolar()` 相同，非法日期返回 `false`。

### `Biyuanbo::lunarYearInfo()` / `biyuanbo_lunar_year_info()`

```php
public static function lunarYearInfo(int $year): array|false
function biyuanbo_lunar_year_info(int $year): array|false
```

返回指定农历年信息：

| 字段 | 说明 |
| --- | --- |
| `year` | 农历年 |
| `ganZhi` | 年干支 |
| `leapMonth` | 闰月月份（`0` 表示无闰月） |
| `dayCount` | 全年天数 |
| `months` | 12/13 个月数组，每项含 `year`、`month`、`dayCount`、`index`、`firstJulianDay`（儒略日） |
| `jieQi` | 31 个节气名 => `Y-m-d H:i:s` 精确时刻 |

### `Biyuanbo::jieQi()` / `biyuanbo_jie_qi()`

```php
public static function jieQi(int $year): array|false
function biyuanbo_jie_qi(int $year): array|false
```

返回指定**公历年**内发生的 24 个节气，格式为 `['节气名' => 'Y-m-d H:i:s']`。若需 tyme4php `SolarTerm::fromIndex($year, $index)` 的「冬至岁首」年份归属，取 `$year - 1` 年的冬至。

---

## 四、拼音过程函数（`biyuanbo_pinyin_*`）

### 声调与通用参数

`$toneStyle` 支持：

| 值 | 含义 |
| --- | --- |
| `'symbol'` 或整数 `0` | 声调符号（默认），如 `dài` |
| `'none'` 或整数 `1` | 无声调，如 `dai` |
| `'number'` 或整数 `2` | 数字声调，如 `dai4` |
| `Biyuanbo\ToneStyle` 枚举 | 读取其 `value` 属性（兼容类） |

> 注：`biyuanbo_pinyin_split_chars()` 的 stub 虽声明了 `$toneStyle`，实际实现只解析第一个参数并按 UTF-8 码点拆字。

### 1. 版本与词典信息

```php
function biyuanbo_pinyin_version(): string
function biyuanbo_pinyin_info(): array
```

- `biyuanbo_pinyin_version()`：返回扩展版本 `1.4.1`。
- `biyuanbo_pinyin_info()`：返回 `version`、`loaded`、`data_file`；`loaded` 为真时还包含 `words`（73500）、`chars`（44116）、`surnames`（84）、`custom_words`、`polyphone_chars`、`polyphone_rules`、`simplified_to_traditional`、`traditional_to_simplified`、`data_size`。

### 2. 转换入口

| 函数签名 | 返回 | 说明 |
| --- | --- | --- |
| `biyuanbo_pinyin_sentence(string $text, $toneStyle = 'symbol'): array` | `array` | 句子模式：按词切分并保留标点，如 `['dài', 'zhe', ...]` |
| `biyuanbo_pinyin_full_sentence(string $text, $toneStyle = 'symbol'): array` | `array` | 全量单字模式：逐字转换、不清理 |
| `biyuanbo_pinyin_phrase(string $text, $toneStyle = 'symbol'): array` | `array` | 词组模式，不保留标点 |
| `biyuanbo_pinyin_name(string $text, $toneStyle = 'symbol'): array` | `array` | 姓名模式：姓氏读音优先（如 `单` → `shàn`） |
| `biyuanbo_pinyin_passport_name(string $text, $toneStyle = 'symbol'): array` | `array` | 护照姓名模式：姓与名分块、全大写、`ü→yu`（如 `吕小布` → `LYU XIAO BU`） |
| `biyuanbo_pinyin_chars(string $text, $toneStyle = 'symbol'): array` | `array` | 逐字返回 `['汉字' => '拼音']` 映射 |
| `biyuanbo_pinyin_heteronym(string $text, $toneStyle = 'symbol', bool $asList = false): array` | `array` | 多音字所有读音；`$asList = false` 返回 `['重' => ['zhòng','chóng','tóng']]`，`true` 返回列表形式 |
| `biyuanbo_pinyin_heteronym_as_list(string $text, $toneStyle = 'symbol'): array` | `array` | 等价于 `heteronym(..., asList: true)` |
| `biyuanbo_pinyin_abbr(string $text, bool $asName = false, bool $preserveEnglishWords = false): array` | `array` | 首字母缩写数组；`$asName` 启用姓氏优先，`$preserveEnglishWords` 保留英文单词首字母 |
| `biyuanbo_pinyin_name_abbr(string $text): array` | `array` | 等价于 `abbr($text, asName: true)`，如 `单单单` → `['s','d','d']` |

### 3. 字符串形式与通用转换

```php
function biyuanbo_pinyin_permalink(string $text, string $delimiter = '-'): string
function biyuanbo_pinyin_tk_convert(string $text, string $separator = ' ', bool $withTone = false, $specialChar = []): string
function biyuanbo_pinyin_url_slug(string $text, string $separator = '-'): string
function biyuanbo_pinyin_convert(string $text, $options = []): array|string
```

| 函数 | 说明 |
| --- | --- |
| `permalink()` | URL 友好连接：无声调、`ü→v`、去除标点；`$delimiter` 仅允许 `'-'`、`'_'`、`'.'`、`''`，否则抛 `InvalidArgumentException` |
| `tk_convert()` | tekintian 风格字符串转换；`$specialChar` 支持 `'keep'` / `'delete'` / `'replace'` 或 `['mode' => 'replace', 'map' => ['$' => 'dollar']]` |
| `url_slug()` | tekintian 风格 URL slug（默认 `-` 分隔、无声调） |
| `convert()` | 通用入口，默认句子模式返回数组；按 `$options` 可切换任意模式或返回字符串 |

`biyuanbo_pinyin_convert()` 支持的 `$options`（同时兼容 snake_case 别名）：

| 键 | 说明 |
| --- | --- |
| `mode` | `sentence` / `full_sentence`（`fullSentence`）/ `phrase` / `name` / `passport_name`（`passportName`）/ `chars` / `heteronym` / `heteronym_as_list` / `permalink` / `abbr` / `name_abbr` / `tk_convert`（`convert`） |
| `toneStyle` / `tone_style` | `'symbol'` / `'none'` / `'number'` 或 `0/1/2`、枚举对象 |
| `yuTo` / `yu_to` | `ü` 的处理方式，如 `'v'`、`'yu'`、`'u'` |
| `delimiter` / `separator` | 分隔符字符串 |
| `script` / `convertScript` | `'simplified'`（转简体）或 `'traditional'`（转繁体）后再转拼音 |
| `returnString` / `return_string` | 返回拼接字符串而非数组 |
| `heteronymAsList` / `asList` | 多音字以列表形式返回 |
| `withTone` / `noTone` / `useNumberTone` | 声调开关快捷选项 |
| `specialChar` / `special_char` | 特殊字符处理策略（同 `tk_convert`） |
| `polyphoneTempMap` / `custom` | 临时自定义多音字/词语映射数组 |
| `surname` / `asSurname`、`preserveEnglishWords` / `preserve_english` | 姓氏优先、保留英文单词 |
| `noWords`、`noPunctuation`、`noAlpha`、`noNumber`、`noCleanup`、`onlyHans` | 转换细节控制 |

### 4. 自定义映射、简繁与中文判定

```php
function biyuanbo_pinyin_add_custom(string $key, $pinyin): bool
function biyuanbo_pinyin_clear_custom(): void
function biyuanbo_pinyin_to_simplified(string $text): string
function biyuanbo_pinyin_to_traditional(string $text): string
function biyuanbo_pinyin_is_chinese(string $text): bool
function biyuanbo_pinyin_has_chinese(string $text): bool
function biyuanbo_pinyin_split_chars(string $text, $toneStyle = 'symbol'): array
```

| 函数 | 说明 |
| --- | --- |
| `add_custom()` | 添加**请求级**自定义映射（支持多字词）；`$pinyin` 可为字符串或拼音数组（空格拼接）；仅接受 string/array，其余返回 `false` |
| `clear_custom()` | 清空当前请求的自定义映射（RSHUTDOWN 自动释放） |
| `to_simplified()` / `to_traditional()` | 繁↔简转换，保留非汉字字符 |
| `is_chinese()` | 文本是否**全部**为汉字 |
| `has_chinese()` | 文本是否**包含**汉字 |
| `split_chars()` | 按 UTF-8 码点拆为单字符数组 |

---

## 五、ISBN 过程函数（`biyuanbo_isbn_*`）

基于 `nicebooks/isbn` 0.8.x 范围数据（287 个注册组、1717 条范围规则），支持 ISBN-10/13 校验、互转与注册组中文翻译。除特别说明外，非法输入返回 `null` 或 `false`。

### 解析与校验

```php
function biyuanbo_isbn_parse(string $isbn): ?array
function biyuanbo_isbn_validate(string $isbn): bool
function biyuanbo_isbn_validate_format(string $isbn): bool
```

`biyuanbo_isbn_validate()` 同时校验**注册组范围**与校验位；`validate_format()` 仅校验格式与校验位（不检查范围）。

`biyuanbo_isbn_parse()` 成功时返回字段：

| 字段 | 说明 |
| --- | --- |
| `valid` / `valid_registration_group` | 格式与校验位是否有效 / 是否命中注册组 |
| `is10` / `is13` / `convertible_to10` | 版本标识与是否可转 ISBN-10（979 前缀不可转） |
| `isbn` / `formatted` | 去分隔符的原始串 / 按注册组连字符格式化的串 |
| `isbn10` / `isbn13` | 对应的 10/13 位表示（不可转时 `isbn10` 为空串） |
| `check_digit` | 校验位字符 |
| `parts` | 分段数组，非法时为 `null` |
| `publisher_identifier` / `title_identifier` | 出版者标识 / 书名标识 |
| `registration_group` | 注册组详情数组（`prefix`、`identifier`、`code`、`name`、`name_zh`），未知时为 `null` |
| `registration_group_name` / `registration_group_name_zh` | 英文组名 / 中文组名 |

### 格式化与互转

```php
function biyuanbo_isbn_normalize(string $isbn): ?string   // 去分隔符，返回 10/13 位纯串
function biyuanbo_isbn_format(string $isbn): ?string      // 按注册组规则加连字符
function biyuanbo_isbn_to10(string $isbn): ?string        // 转 ISBN-10；979 或非法返回 null
function biyuanbo_isbn_to13(string $isbn): ?string        // 转 ISBN-13；非法返回 null
function biyuanbo_isbn_equal(string $a, string $b): bool  // 规范化为 ISBN-13 后比较
```

### 分段、注册组与统计

```php
function biyuanbo_isbn_parts(string $isbn): ?array          // 分段数组
function biyuanbo_isbn_group(string $isbn): ?array          // 注册组详情（含 name_zh）
function biyuanbo_isbn_group_name_zh(string $name): string  // 英文组名译中文；未命中则原样返回
function biyuanbo_isbn_groups(): array                      // 全部 287 个注册组
function biyuanbo_isbn_info(): array                        // 内嵌数据集统计
```

`biyuanbo_isbn_info()` 返回 `data_file`、`groups`、`rules`、`names`、`group_count`、`valid_isbn_count`。

---

## 六、版本、常量与 INI 配置

```php
Biyuanbo::version(): string          // 同 biyuanbo_version()、biyuanbo_pinyin_version()
BIYUANBO_VERSION                     // 值为 '1.4.1'
```

词典默认内嵌于 `.so`/`.dll`（`php --ri biyuanbo` 显示 `(embedded)`），可在 `php.ini` 覆盖：

```ini
biyuanbo.pinyin_data_file=/path/to/pinyin_data.bin
biyuanbo.isbn_data_file=/path/to/isbn_data.bin
```

两项均为 `PHP_INI_SYSTEM`，需在启动时设置。

---

## 七、兼容类与纯 PHP 回退

`lib/` 提供上游 API 兼容层与未加载 C 扩展时的纯 PHP 回退（`examples/demo.php`、`tests/run.php` 可自动在两种模式下运行）：

| 文件 | 提供的命名空间/类 |
| --- | --- |
| `lib/pinyin_compat.php` | `Biyuanbo\ToneStyle`（枚举）、`Biyuanbo\Collection`、`Biyuanbo\Pinyin`、`Biyuanbo\Converter`、`Biyuanbo\Chinese` |
| `lib/pinyin_fallback.php` | `BiyuanboFallback\Pinyin\Engine` |
| `lib/isbn_compat.php` | `Biyuanbo\Isbn\{Isbn, Isbn10, Isbn13, RegistrationGroup, IsbnStats}` 及异常接口/类 |
| `lib/isbn_fallback.php` | `BiyuanboFallback\Isbn` |

---

## 八、快速示例

```php
use Biyuanbo;

// 身份证 / 居住证
var_dump(Biyuanbo::isValidIdCard('440308199901101512'));      // true
var_dump(Biyuanbo::isValidIdCard('610104620927690'));         // true (15 位)
var_dump(Biyuanbo::isValidIdCard('810000199408230021'));      // true (中国香港居民居住证)
$info = Biyuanbo::getIdCardInfo('440308199901101512');
echo $info['address'], ' / ', $info['birthdayCode'], ' / ', $info['constellation'], "\n";
var_dump(Biyuanbo::upgradeId('610104620927690'));             // '610104196209276908'
var_dump(Biyuanbo::fakeId(true, '上海市', '2000', 1));

// 车牌 / 银行卡
var_dump(Biyuanbo::carNoCheck('粤BD12345'));                   // true (新能源)
var_dump(Biyuanbo::isBankCard('6222021234567890128'));     // true (Luhn)

// 农历 / 节气
$lunar = Biyuanbo::lunarFromSolar(2023, 3, 22);
echo $lunar['monthInChinese'], $lunar['dayInChinese'], ' / ', $lunar['yearGanZhi'], "\n";
var_dump(Biyuanbo::solarFromLunar(2023, -2, 1)['solarYmd']);  // '2023-03-22'
var_dump(Biyuanbo::lunarYearInfo(2025)['leapMonth']);         // 6
var_dump(Biyuanbo::jieQi(2026)['立春']);                      // '2026-02-04 04:02:08'

// 拼音
echo implode(' ', biyuanbo_pinyin_sentence('带着希望去旅行')), "\n"; // dài zhe xī wàng qù lǚ xíng
echo biyuanbo_pinyin_permalink('带着希望去旅行'), "\n";              // dai-zhe-xi-wang-qu-lv-xing
var_dump(biyuanbo_pinyin_heteronym('重庆'));
var_dump(biyuanbo_pinyin_to_traditional('中国人'));                  // '中國人'
biyuanbo_pinyin_add_custom('亜', ['yà']);
echo implode(' ', biyuanbo_pinyin_convert('亜')), "\n";
biyuanbo_pinyin_clear_custom();

// ISBN
var_dump(biyuanbo_isbn_format('9781338878936'));                    // '978-1-338-87893-6'
var_dump(biyuanbo_isbn_to10('9781338878936'));                      // '133887893X'
var_dump(biyuanbo_isbn_parse('9781338878936')['registration_group_name_zh']); // '英语'
var_dump(biyuanbo_isbn_equal('978-1-338-87893-6', '133887893X'));  // true
```
