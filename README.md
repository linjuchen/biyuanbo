# biyuanbo

PHP 原生 C 扩展，提供居民身份证/居住证校验解析、机动车号牌校验、农历/节气换算、中文拼音与 ISBN 校验：

- 身份证部分基于 [jxlwqq/id-validator](https://github.com/jxlwqq/id-validator) 移植，支持中华人民共和国居民身份证（15/18 位）及中国香港、中国澳门、中国台湾居民居住证（18 位）的校验、解析、生成与升级
- 车牌部分以纯 C 逐码点匹配等价复刻 5 条 `/u` PCRE 规则（普通蓝牌、海南宽松发牌机关、新能源、武警及挂学警港澳等特殊号牌）
- 农历部分以 [6tail/tyme4php](https://github.com/6tail/tyme4php)（v1.5.4，Lunar 的升级版）为基准，纯 C 移植寿星天文历算法与数据表，实现公历↔农历、闰月、干支、生肖、节气精确时刻、星期与星座换算
- 拼音/简繁部分融合 [overtrue/pinyin](https://packagist.org/packages/overtrue/pinyin)、[tekintian/pinyin](https://packagist.org/packages/tekintian/pinyin)（Unihan 大字库与多音字规则）、[hanson/chinese](https://packagist.org/packages/hanson/chinese)（简繁互转）的词典与规则，纯 C 实现句子/词语/姓名/护照姓名/首字母/声调/多音字/permalink/URL slug/简繁转换及运行时自定义映射
- ISBN 部分基于 [nicebooks/isbn](https://packagist.org/packages/nicebooks/isbn) 0.8.x 的范围数据与校验规则，支持 ISBN-10/13 校验、互转、分段、注册组查询与英文组名中文翻译
- 扩展名：`biyuanbo`
- 主类：`Biyuanbo`（PHP 类名不区分大小写）；另在 `lib/` 提供 `Biyuanbo\Pinyin` / `Converter` / `Chinese` / `Isbn\*` 兼容类与纯 PHP 回退实现
- 数据全部内嵌于 C 静态表/只读字节数组：3209 条现行行政区划代码、8110 条行政区划变更时间线、寿星天文级数与闰月/节气修正表、73500 条拼音词语、44116 个单字、84 个姓氏、1296 组简繁映射、287 个 ISBN 注册组与 1717 条范围规则，无运行时外部文件依赖（可用 INI 覆盖词典路径）
- 支持 PHP 8.3+（NTS / ZTS），上游数据均遵循 MIT 协议

## 编译与安装

所有功能默认启用，`configure` 无需 `--enable-biyuanbo`（仅在需要显式关闭时才传 `--disable-biyuanbo`）。数据全部内嵌于 C 静态表，无运行时外部文件依赖，安装后只需在 `php.ini` 加一行 `extension=biyuanbo`，无需任何 `[biyuanbo]` 配置。

### 使用 PIE 安装（推荐）

```bash
pie install linjuchen/biyuanbo
```

如需直接从 GitHub 安装（不经 Packagist），先在项目 `pie.json` 的 `repositories` 中声明 VCS 仓库：

```json
{
  "repositories": {
    "linjuchen/biyuanbo": { "type": "vcs", "url": "https://github.com/linjuchen/biyuanbo" }
  }
}
```

PIE 1.5+ 若检测到同版本、同 configure 选项的扩展已安装（`installed.json` + `extension_dir` 校验通过），会跳过重新编译。因此**修改源码后需要先卸载再安装**，不要直接用 `--force`（该选项会让 Composer 忽略平台需求，可能触发 `ERROR_DEPENDENCY_RESOLUTION_FAILED`）：

```bash
pie uninstall linjuchen/biyuanbo
pie install --no-cache -j1 linjuchen/biyuanbo
```

卸载会同时移除旧的 `.so`、INI 加载项与 PIE 安装记录，随后重新安装才会真正编译新代码。用 `php --ri biyuanbo` 确认 `Version` 与 `Upstream data` 已更新。

> 从旧扩展 `biyuanboIdValidator`（包名 `biyuanbo/id-validator-ext`）或本地 path 包名 `biyuanbo/ext` 升级过来时，先执行 `pie uninstall biyuanbo/id-validator-ext` / `pie uninstall biyuanbo/ext` 卸掉旧包，再安装 `linjuchen/biyuanbo`。

### Linux / macOS 一键脚本

```bash
./install.sh
```

或手工编译：

```bash
phpize
./configure
make -j"$(nproc)"
make test
sudo make install
# 在 php.ini 中添加 extension=biyuanbo
```

### Windows（PHP SDK + Visual Studio）

设置 `PHP_SDK` 指向 PHP SDK 目录后运行 `install.bat`，或手工执行：

```bat
call "C:\path\to\php\sdk\phpize.bat"
configure.js
nmake
```

将生成的 `x64\Release_TS\php_biyuanbo.dll`（路径随构建配置不同）复制到 PHP 的 `ext` 目录，并在 `php.ini` 中添加 `extension=biyuanbo`。

验证：`php -m | grep biyuanbo` 或 `php --ri biyuanbo`。

## API

类静态方法（也可在实例上调用）与同名过程函数成对提供：

| 类方法 | 过程函数 | 说明 |
| --- | --- | --- |
| `Biyuanbo::isValidIdCard(string $id, bool $strictMode = false): bool` | `biyuanbo_is_valid_id_card()` | 校验居民身份证/居住证号码合法性 |
| `Biyuanbo::getIdCardInfo(string $id, bool $strictMode = false): array\|false` | `biyuanbo_get_id_card_info()` | 合法时返回地区、生日、星座、生肖、性别等信息，否则返回 `false` |
| `Biyuanbo::fakeId(bool $isEighteen = true, ?string $address = null, string\|int\|null $birthday = null, ?int $sex = null): string` | `biyuanbo_fake_id()` | 生成可通过校验的测试数据 |
| `Biyuanbo::upgradeId(string $id): string\|false` | `biyuanbo_upgrade_id()` | 15 位升级为 18 位（复刻上游 `_generateShortType()` 取前 15 位的行为） |
| `Biyuanbo::version(): string` | `biyuanbo_version()` | 返回扩展版本；常量 `BIYUANBO_VERSION` 同值 |
| `Biyuanbo::carNoCheck(string $car_no): bool` | `biyuanbo_car_no_check()` | 校验机动车号牌格式（等价复刻 5 条原始 PCRE 规则） |
| `Biyuanbo::isBankCard(string $card_number): bool` | `biyuanbo_is_bank_card()` | 银行卡号 Luhn 校验 |
| `Biyuanbo::lunarFromSolar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array\|false` | `biyuanbo_lunar_from_solar()` | 公历转农历，返回农历年月日、闰月、干支、生肖、节气（按精确交节时刻判定）、星期、星座等 50 个字段 |
| `Biyuanbo::solarFromLunar(int $year, int $month, int $day, int $hour = 0, int $minute = 0, int $second = 0): array\|false` | `biyuanbo_solar_from_lunar()` | 农历转公历（`$month` 为负数表示闰月），返回同上结构 |
| `Biyuanbo::lunarYearInfo(int $year): array\|false` | `biyuanbo_lunar_year_info()` | 农历年信息：干支、闰月、全年天数、15 个月首日儒略日与 31 个节气时刻 |
| `Biyuanbo::jieQi(int $year): array\|false` | `biyuanbo_jie_qi()` | 指定公历年内发生的 24 个节气精确时刻（节气名 => `Y-m-d H:i:s`）；若需 tyme4php `SolarTerm::fromIndex($year, $index)` 的"冬至岁首"年份归属，取 `$year - 1` 年的冬至 |

> 命名约定：类方法统一使用 camelCase（`Biyuanbo::lunarFromSolar`、`jieQi`），过程函数统一使用 `biyuanbo_` 前缀的 snake_case（`biyuanbo_lunar_from_solar`、`biyuanbo_jie_qi`）；拼音/ISBN 过程函数分别使用 `biyuanbo_pinyin_*` / `biyuanbo_isbn_*` 前缀；常量为 `BIYUANBO_VERSION`。入参非法或日期不存在时返回 `false`。

### 拼音过程函数（`biyuanbo_pinyin_*`）

| 函数 | 说明 |
| --- | --- |
| `biyuanbo_pinyin_version()` / `biyuanbo_pinyin_info()` | 版本与内嵌词典统计信息 |
| `biyuanbo_pinyin_sentence(string $text, $toneStyle = 'symbol'): array` | 句子模式（按词切分） |
| `biyuanbo_pinyin_full_sentence(string $text, $toneStyle = 'symbol'): array` | 全量单字模式 |
| `biyuanbo_pinyin_phrase(string $text, $toneStyle = 'symbol'): array` | 词组模式 |
| `biyuanbo_pinyin_name(string $text, $toneStyle = 'symbol'): array` | 姓名模式（姓氏优先） |
| `biyuanbo_pinyin_passport_name(string $text, $toneStyle = 'symbol'): array` | 护照姓名模式（姓与名分块、全大写） |
| `biyuanbo_pinyin_chars(string $text, $toneStyle = 'symbol'): array` | 逐字返回 `[汉字 => 拼音]` |
| `biyuanbo_pinyin_heteronym(string $text, $toneStyle = 'symbol', bool $asList = false): array` / `biyuanbo_pinyin_heteronym_as_list(...)` | 多音字所有读音 |
| `biyuanbo_pinyin_permalink(string $text, string $delimiter = '-'): string` | URL 友好连接（无声调、ü→v） |
| `biyuanbo_pinyin_abbr(string $text, bool $asName = false, bool $preserveEnglishWords = false): array` / `biyuanbo_pinyin_name_abbr(string $text): array` | 首字母缩写 |
| `biyuanbo_pinyin_convert(string $text, $options = []): array\|string` | 通用转换入口（`mode`、`toneStyle`、`heteronym`、`script`、`returnString`、`separator`、`yuTo` 等选项） |
| `biyuanbo_pinyin_tk_convert(...)` / `biyuanbo_pinyin_url_slug(...)` | tekintian 风格转换与 URL slug |
| `biyuanbo_pinyin_add_custom(string $key, mixed $pinyin): bool` / `biyuanbo_pinyin_clear_custom(): void` | 请求级自定义映射（支持多字词） |
| `biyuanbo_pinyin_to_simplified(string $text): string` / `biyuanbo_pinyin_to_traditional(string $text): string` | 简↔繁转换 |
| `biyuanbo_pinyin_is_chinese(string $text): bool` / `biyuanbo_pinyin_has_chinese(string $text): bool` / `biyuanbo_pinyin_split_chars(string $text, $toneStyle = 'symbol'): array` | 中文判定与拆字 |

`$toneStyle` 支持 `'symbol'`（声调符号）、`'none'`（无声调）、`'number'`（数字声调）、`ToneStyle` 枚举或整数 `0/1/2`。

### ISBN 过程函数（`biyuanbo_isbn_*`）

| 函数 | 说明 |
| --- | --- |
| `biyuanbo_isbn_parse(string $isbn): ?array` | 解析并校验（含注册组/分段/格式化/中文组名），非法返回 `null` |
| `biyuanbo_isbn_validate(string $isbn): bool` / `biyuanbo_isbn_validate_format(string $isbn): bool` | 范围+校验位验证 / 仅格式与校验位验证 |
| `biyuanbo_isbn_normalize(string $isbn): ?string` / `biyuanbo_isbn_format(string $isbn): ?string` | 去分隔符规范化 / 按注册组连字符格式化 |
| `biyuanbo_isbn_to10(string $isbn): ?string` / `biyuanbo_isbn_to13(string $isbn): ?string` | ISBN-10/13 互转（979 不可转 10） |
| `biyuanbo_isbn_parts(string $isbn): ?array` / `biyuanbo_isbn_group(string $isbn): ?array` | 分段数组 / 注册组详情（含 `name_zh`） |
| `biyuanbo_isbn_group_name_zh(string $name): string` / `biyuanbo_isbn_groups(): array` / `biyuanbo_isbn_info(): array` | 英文组名译中文 / 全部注册组 / 统计信息 |
| `biyuanbo_isbn_equal(string $a, string $b): bool` | 规范化后等价比较 |

### INI 配置（可选）

词典已内嵌于 `.so`/`.dll`，默认无需配置；如需替换为外部词典，可在 `php.ini` 设置：

```ini
biyuanbo.pinyin_data_file=/path/to/pinyin_data.bin
biyuanbo.isbn_data_file=/path/to/isbn_data.bin
```

`php --ri biyuanbo` 会显示 `Pinyin dictionary file` 与 `ISBN data file`（内嵌时为 `(embedded)`）。

示例：

```php
use Biyuanbo;

var_dump(Biyuanbo::isValidIdCard('440308199901101512')); // true
var_dump(Biyuanbo::isValidIdCard('610104620927690'));    // true (15 位)
var_dump(Biyuanbo::isValidIdCard('810000199408230021')); // true (中国香港居民居住证)
var_dump(Biyuanbo::isValidIdCard('830000199201300022')); // true (中国台湾居民居住证)

$info = Biyuanbo::getIdCardInfo('440308199901101512');
// ['addressCode' => '440308', 'abandoned' => 0, 'address' => '广东省深圳市盐田区',
//  'addressTree' => ['广东省', '深圳市', '盐田区'], 'birthdayCode' => '1999-01-10',
//  'constellation' => '摩羯座', 'chineseZodiac' => '卯兔', 'sex' => 1,
//  'length' => 18, 'checkBit' => '2']

$id = Biyuanbo::fakeId(true, '上海市', '2000', 1);
var_dump(Biyuanbo::upgradeId('610104620927690')); // '610104196209276908'

var_dump(Biyuanbo::carNoCheck('粤B12345'));    // true（普通蓝牌）
var_dump(Biyuanbo::carNoCheck('粤BD12345'));   // true（新能源）
var_dump(Biyuanbo::carNoCheck('WJ京A1234警')); // true（武警）
var_dump(Biyuanbo::carNoCheck('粤I12345'));    // false（发牌机关不含 I/O）

$lunar = Biyuanbo::lunarFromSolar(2023, 3, 22);
// ['year' => 2023, 'month' => -2, 'day' => 1, 'monthInChinese' => '闰二',
//  'yearGanZhi' => '癸卯', 'monthGanZhi' => '乙卯', 'dayGanZhi' => '己卯', ...]

var_dump(Biyuanbo::solarFromLunar(2023, -2, 1)['solarYmd']); // '2023-03-22'
var_dump(Biyuanbo::lunarYearInfo(2025)['leapMonth']);        // 6（闰六月）
var_dump(Biyuanbo::jieQi(2026)['立春']);                     // '2026-02-04 04:02:08'

var_dump(implode(' ', biyuanbo_pinyin_sentence('带着希望去旅行'))); // 'dài zhe xī wàng qù lǚ xíng'
var_dump(biyuanbo_pinyin_permalink('带着希望去旅行'));              // 'dai-zhe-xi-wang-qu-lv-xing'
var_dump(biyuanbo_pinyin_to_traditional('中国人'));                // '中國人'
var_dump(biyuanbo_isbn_format('9781338878936'));                 // '978-1-338-87893-6'
var_dump(biyuanbo_isbn_to10('9781338878936'));                   // '133887893X'
var_dump(biyuanbo_isbn_parse('9781338878936')['registration_group_name_zh']); // '英语'
```

`strictMode = true` 时会额外检查地址码正式启用年份与出生年份是否一致；默认 `false` 兼容晚报户口等历史情形。

## 与上游实现的差异

1. 输入号码的 6 位地址码、8 位出生日期码、3 位顺序码强制要求为 ASCII 数字；18 位校验位接受数字或 `X`（大小写不敏感）。上游正则 `.` 允许顺序码含非数字字符，本扩展收紧以避免脏数据通过。
2. 生肖索引对 1800–1899 年出生年份使用正数取模，避免上游在年份早于 1900 时出现的负数组下标。
3. 其余校验、严格模式时间线、历史遗留地址码后缀（20/01/02/11）、地址码废弃标记、生成与升级逻辑均与上游保持一致。
4. `carNoCheck()` 与传入的 5 条 PHP `/u` 正则完全等价，包括 PCRE `$` 默认允许末尾单个 `\n`、要求整串为合法 UTF-8、不自动转大写的行为；未做额外收紧。
5. 农历算法与天文数据表以 `6tail/tyme4php` v1.5.4 为准（含 `qiHigh`/`shuoHigh` 的上游取整行为），完整保留其 1.3.7/1.5.4 对交节精确时刻的修复：`lunarFromSolar()` 的 `jieQi`/`jie`/`qi` 与 `yearGanZhiExact`/`monthGanZhiExact` 均在**精确交节秒**切换，而非交节当天的 00:00:00。1900–2100 年共 73414 个公历日、73412 个农历日、201 个农历年及 4824 个节气精确时刻与 tyme4php 逐项比对零差异。
6. `jieQi($year)` 过滤的是**公历年内**发生的节气；tyme4php `SolarTerm::fromIndex($year, $index)` 采用"冬至岁首"归属（`$year` 年的冬至在前一年 12 月），二者仅年份归属口径不同，精确时刻完全一致。

## 数据更新

如需同步上游最新行政区划数据：

```bash
python tools/gen_data.py
```

脚本会从 `https://github.com/jxlwqq/id-validator/tree/master/data` 拉取数据到 `tools/upstream-data/`，并重新生成 `biyuanbo_data.h` 与 `biyuanbo_data.c`（UTF-8 以十六进制转义写入，避免 MSVC 代码页问题）。也可使用 `--data-dir` 指定本地数据目录。

同步农历数据表时，天文级数与 SB/QB 修正串以 `6tail/tyme4php` 为准，闰月/中文名称表取自 `6tail/lunar-php`：

```bash
TYME4PHP_SRC=/path/to/tyme4php/src LUNAR_PHP_SRC=/path/to/lunar-php/src php tools/gen_lunar_data.php
```

两库的天文数据表数值完全一致。脚本通过反射提取并生成 `biyuanbo_lunar_data.h` 与 `biyuanbo_lunar_data.c`（超长字符串自动按 4KB 拆分以兼容 MSVC 64KB 字面量限制）。

拼音与 ISBN 词典由 `tools/generate_data.php` / `tools/generate_isbn_data.php` 从上游 PHP 源码生成 `data/pinyin_data.bin` 与 `data/isbn_data.bin`，再用下面的脚本内嵌为只读 C 字节数组（无需运行时外部文件，保留上述 INI 覆盖能力）：

```bash
python tools/embed_data.py --pinyin data/pinyin_data.bin --isbn data/isbn_data.bin
```

生成 `biyuanbo_pinyin_data.h/.c` 与 `biyuanbo_isbn_data.h/.c`。

## 测试

```bash
make test
# 或
php run-tests.php -q -d extension=biyuanbo tests/
php tests/run.php                  # 61 项功能断言（C 扩展 / 纯 PHP 回退自适应）
php examples/demo.php              # 功能演示
# 有上游源码时可做逐项对照：
php tests/compare_upstream.php --overtrue=DIR --tekintian=DIR --hanson=DIR
php tests/compare_isbn.php --nicebooks=DIR
```

## 协议

MIT，保留上游 jxlwqq/id-validator、6tail/tyme4php、6tail/lunar-php、overtrue/pinyin、tekintian/pinyin、hanson/chinese、nicebooks/isbn 版权声明，详见 [LICENSE](LICENSE)。
