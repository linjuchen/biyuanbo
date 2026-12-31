/*
  +----------------------------------------------------------------------+
  | biyuanbo PHP extension                                               |
  +----------------------------------------------------------------------+
  | Lunar calendar core ported from 6tail/lunar-php (MIT License)        |
  +----------------------------------------------------------------------+
*/

#ifndef BIYUANBO_LUNAR_H
#define BIYUANBO_LUNAR_H

#include "biyuanbo_lunar_data.h"

typedef struct {
    int year;
    int month;       /* negative for leap month */
    int dayCount;
    int index;
    double firstJulianDay;
} biyuanbo_lunar_month_t;

typedef struct {
    int year;
    int ganIndex;
    int zhiIndex;
    int leapMonth;
    int dayCount;
    double jieQiJulianDays[31];
    biyuanbo_lunar_month_t months[15];
    int monthCount;
} biyuanbo_lunar_year_t;

typedef struct {
    int year;
    int month;       /* negative for leap month */
    int day;
    int hour;
    int minute;
    int second;
    int yearGanIndex;
    int yearZhiIndex;
    int yearGanIndexByLiChun;
    int yearZhiIndexByLiChun;
    int yearGanIndexExact;
    int yearZhiIndexExact;
    int monthGanIndex;
    int monthZhiIndex;
    int monthGanIndexExact;
    int monthZhiIndexExact;
    int dayGanIndex;
    int dayZhiIndex;
    int dayGanIndexExact;
    int dayZhiIndexExact;
    int dayGanIndexExact2;
    int dayZhiIndexExact2;
    int timeGanIndex;
    int timeZhiIndex;
    int weekIndex;
    double jieQiJulianDays[31];
} biyuanbo_lunar_t;

/* Solar calendar helpers: Julian Day <-> YMD HMS (proleptic Gregorian). */
double biyuanbo_solar_julian_day(int y, int m, int d, int h, int min, int s);
void biyuanbo_solar_from_julian_day(double jd, int *y, int *m, int *d,
                                    int *h, int *min, int *s);
int biyuanbo_solar_xing_zuo(int month, int day);
void convert_jie_qi_name(const char *key, char *buf, size_t len);

/* Lunar year computation (15 months, 31 jieqi julian days). */
int biyuanbo_lunar_build_year(int lunar_year, biyuanbo_lunar_year_t *out);

/* Lunar date from solar date, or from lunar YMD (negative month = leap). */
int biyuanbo_lunar_from_solar(int year, int month, int day, int hour, int minute, int second,
                              biyuanbo_lunar_t *out, biyuanbo_lunar_year_t *ly);
int biyuanbo_lunar_from_ymd(int year, int month, int day, int hour, int minute, int second,
                            biyuanbo_lunar_t *out, biyuanbo_lunar_year_t *ly,
                            int *solar_y, int *solar_m, int *solar_d);

#endif /* BIYUANBO_LUNAR_H */
