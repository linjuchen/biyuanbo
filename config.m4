dnl biyuanbo is enabled by default; use --disable-biyuanbo only to opt out.
PHP_ARG_ENABLE([biyuanbo],
  [whether to enable biyuanbo support],
  [AS_HELP_STRING([--enable-biyuanbo], [Enable biyuanbo support (ID card, vehicle plate, etc.)])],
  [yes])

if test "$PHP_BIYUANBO" != "no"; then
  AC_DEFINE([HAVE_BIYUANBO], [1], [Whether biyuanbo support is enabled])
  PHP_NEW_EXTENSION([biyuanbo], [biyuanbo.c biyuanbo_data.c biyuanbo_lunar.c biyuanbo_lunar_data.c biyuanbo_pinyin.c biyuanbo_pinyin_data.c biyuanbo_isbn_data.c], [$ext_shared],, [-DZEND_ENABLE_STATIC_TSRMLS_CACHE=1])
fi
