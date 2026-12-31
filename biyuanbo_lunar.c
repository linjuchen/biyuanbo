/*
  +----------------------------------------------------------------------+
  | biyuanbo PHP extension                                               |
  +----------------------------------------------------------------------+
  | Lunar calendar core ported from 6tail/lunar-php (MIT License)        |
  | https://github.com/6tail/lunar-php                                   |
  +----------------------------------------------------------------------+
  | Ported algorithms: ShouXingUtil (astronomical ephemeris),            |
  | LunarYear::compute, Solar/Lunar date conversion, GanZhi / ShengXiao.  |
  +----------------------------------------------------------------------+
*/

#include <math.h>
#include <string.h>

#include "biyuanbo_lunar.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define J2000 BIYUANBO_LUNAR_J2000
#define ONE_THIRD BIYUANBO_LUNAR_ONE_THIRD
#define SECOND_PER_DAY BIYUANBO_LUNAR_SECOND_PER_DAY
#define SECOND_PER_RAD BIYUANBO_LUNAR_SECOND_PER_RAD

/* --------------------------- solar calendar --------------------------- */

static int is_leap_year(int y)
{
    return ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 1 : 0;
}

static int days_in_month(int y, int m)
{
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) {
        return 0;
    }
    if (m == 2 && is_leap_year(y)) {
        return 29;
    }
    return days[m - 1];
}

double biyuanbo_solar_julian_day(int y, int m, int d, int h, int min, int s)
{
    double day = (double) d + (((double) s / 60.0 + (double) min) / 60.0 + (double) h) / 24.0;
    int n = 0;
    int gregorian = 0;
    long yy, mm;

    if (y * 372 + m * 31 + (int) day >= 588829) {
        gregorian = 1;
    }
    if (m <= 2) {
        m += 12;
        y--;
    }
    yy = (long) y;
    mm = (long) m;
    if (gregorian) {
        n = (int) (yy / 100);
        n = 2 - n + (int) (n / 4);
    }
    return (double) ((long) (365.25 * (yy + 4716)) + (long) (30.6001 * (mm + 1))) + day + (double) n - 1524.5;
}

void biyuanbo_solar_from_julian_day(double jd, int *y, int *m, int *d,
                                    int *h, int *min, int *s)
{
    long dd = (long) (jd + 0.5);
    double f = jd + 0.5 - (double) dd;
    long year, month, day;
    int hour, minute, second;

    if (dd >= 2299161) {
        long c = (long) (((double) dd - 1867216.25) / 36524.25);
        dd += 1 + c - c / 4;
    }
    dd += 1524;
    year = (long) (((double) dd - 122.1) / 365.25);
    dd -= (long) (365.25 * (double) year);
    month = (long) ((double) dd / 30.601);
    dd -= (long) (30.601 * (double) month);
    day = dd;
    if (month > 13) {
        month -= 13;
        year -= 4715;
    } else {
        month -= 1;
        year -= 4716;
    }

    f *= 24;
    hour = (int) f;
    f -= hour;
    f *= 60;
    minute = (int) f;
    f -= minute;
    f *= 60;
    second = (int) floor(f + 0.5);

    if (second > 59) {
        second -= 60;
        minute++;
    }
    if (minute > 59) {
        minute -= 60;
        hour++;
    }
    if (hour > 23) {
        hour -= 24;
        day++;
        if (day > days_in_month((int) year, (int) month)) {
            day = 1;
            month++;
            if (month > 12) {
                month = 1;
                year++;
            }
        }
    }

    *y = (int) year;
    *m = (int) month;
    *d = (int) day;
    *h = hour;
    *min = minute;
    *s = second;
}

int biyuanbo_solar_xing_zuo(int month, int day)
{
    int y = month * 100 + day;
    if (y >= 321 && y <= 419) return 0;
    if (y >= 420 && y <= 520) return 1;
    if (y >= 521 && y <= 621) return 2;
    if (y >= 622 && y <= 722) return 3;
    if (y >= 723 && y <= 822) return 4;
    if (y >= 823 && y <= 922) return 5;
    if (y >= 923 && y <= 1023) return 6;
    if (y >= 1024 && y <= 1122) return 7;
    if (y >= 1123 && y <= 1221) return 8;
    if (y >= 1222 || y <= 119) return 9;
    if (y <= 218) return 10;
    return 11;
}

/* --------------------- ShouXingUtil astronomy ------------------------- */

static double nutation_lon2(double t)
{
    double a = -1.742 * t;
    double t2 = t * t;
    double dl = 0;
    size_t i;
    for (i = 0; i < 50; i += 5) {
        dl += (biyuanbo_lunar_nut_b[i + 3] + a) *
              sin(biyuanbo_lunar_nut_b[i] + biyuanbo_lunar_nut_b[i + 1] * t +
                  biyuanbo_lunar_nut_b[i + 2] * t2);
        a = 0;
    }
    return dl / 100.0 / SECOND_PER_RAD;
}

static double e_lon(double t, int n)
{
    double v = 0;
    double tn = 1;
    size_t pn = 1;
    double m0 = biyuanbo_lunar_xl0[pn + 1] - biyuanbo_lunar_xl0[pn];
    double t2;
    int i;

    t /= 10;
    for (i = 0; i < 6; i++, tn *= t) {
        long n1 = (long) biyuanbo_lunar_xl0[pn + (size_t) i];
        long n2 = (long) biyuanbo_lunar_xl0[pn + 1 + (size_t) i];
        long n0 = n2 - n1;
        long m;
        long j;
        double c = 0;
        if (n0 == 0) {
            continue;
        }
        if (n < 0) {
            m = n2;
        } else {
            m = (long) (3.0 * (double) n * (double) n0 / m0 + 0.5) + n1;
            if (i != 0) {
                m += 3;
            }
            if (m > n2) {
                m = n2;
            }
        }
        for (j = n1; j < m; j += 3) {
            c += biyuanbo_lunar_xl0[(size_t) j] *
                 cos(biyuanbo_lunar_xl0[(size_t) j + 1] + t * biyuanbo_lunar_xl0[(size_t) j + 2]);
        }
        v += c * tn;
    }
    v /= biyuanbo_lunar_xl0[0];
    t2 = t * t;
    v += (-0.0728 - 2.7702 * t - 1.1019 * t2 - 0.0996 * t2 * t) / SECOND_PER_RAD;
    return v;
}

static double m_lon(double t, int n)
{
    const double *ob = biyuanbo_lunar_xl1;
    double obl = (double) biyuanbo_lunar_xl1_lens[0];
    double tn = 1;
    double v = 0;
    double t2 = t * t;
    double t3 = t2 * t;
    double t4 = t3 * t;
    double t5 = t4 * t;
    double tx = t - 10;
    size_t i;

    v += (3.81034409 + 8399.684730072 * t - 3.319e-05 * t2 + 3.11e-08 * t3 - 2.033e-10 * t4) * SECOND_PER_RAD;
    v += 5028.792262 * t + 1.1124406 * t2 + 0.00007699 * t3 - 0.000023479 * t4 - 0.0000000178 * t5;
    if (tx > 0) {
        v += -0.866 + 1.43 * tx + 0.054 * tx * tx;
    }
    t2 /= 1e4;
    t3 /= 1e8;
    t4 /= 1e8;

    n *= 6;
    if (n < 0) {
        n = (int) obl;
    }
    for (i = 0; i < biyuanbo_lunar_xl1_count; i++, tn *= t) {
        size_t off = (size_t) biyuanbo_lunar_xl1_offsets[i];
        size_t l = (size_t) biyuanbo_lunar_xl1_lens[i];
        size_t m = (size_t) ((double) n * (double) l / obl + 0.5);
        size_t j;
        double c = 0;
        if (i > 0) {
            m += 6;
        }
        if (m >= l) {
            m = l;
        }
        for (j = 0; j < m; j += 6) {
            c += ob[off + j] * cos(ob[off + j + 1] + t * ob[off + j + 2] +
                                   t2 * ob[off + j + 3] + t3 * ob[off + j + 4] +
                                   t4 * ob[off + j + 5]);
        }
        v += c * tn;
    }
    v /= SECOND_PER_RAD;
    return v;
}

static double gxc_sun_lon(double t)
{
    double t2 = t * t;
    double v = -0.043126 + 628.301955 * t - 0.000002732 * t2;
    double e = 0.016708634 - 0.000042037 * t - 0.0000001267 * t2;
    return -20.49552 * (1 + e * cos(v)) / SECOND_PER_RAD;
}

static double ev(double t)
{
    double f = 628.307585 * t;
    return 628.332 + 21 * sin(1.527 + f) + 0.44 * sin(1.48 + f * 2) +
           0.129 * sin(5.82 + f) * t + 0.00055 * sin(4.21 + f) * t * t;
}

static double sa_lon(double t, int n)
{
    return e_lon(t, n) + nutation_lon2(t) + gxc_sun_lon(t) + M_PI;
}

static double dt_ext(double y, double jsd)
{
    double dy = (y - 1820) / 100;
    return -20 + jsd * dy * dy;
}

static double dt_calc(double y)
{
    size_t size = 152;
    double y0 = biyuanbo_lunar_dt_at[size - 2];
    double t0 = biyuanbo_lunar_dt_at[size - 1];
    double t1, t2, t3;
    size_t i;

    if (y >= y0) {
        double jsd = 31;
        if (y > y0 + 100) {
            return dt_ext(y, jsd);
        }
        return dt_ext(y, jsd) - (dt_ext(y0, jsd) - t0) * (y0 + 100 - y) / 100;
    }
    for (i = 0; i < size; i += 5) {
        if (y < biyuanbo_lunar_dt_at[i + 5]) {
            break;
        }
    }
    t1 = (y - biyuanbo_lunar_dt_at[i]) / (biyuanbo_lunar_dt_at[i + 5] - biyuanbo_lunar_dt_at[i]) * 10;
    t2 = t1 * t1;
    t3 = t2 * t1;
    return biyuanbo_lunar_dt_at[i + 1] + biyuanbo_lunar_dt_at[i + 2] * t1 +
           biyuanbo_lunar_dt_at[i + 3] * t2 + biyuanbo_lunar_dt_at[i + 4] * t3;
}

static double dt_t(double t)
{
    return dt_calc(t / 365.2425 + 2000) / SECOND_PER_DAY;
}

static double mv(double t)
{
    double t2 = t * t;
    double v = 8399.71 - 914 * sin(0.7848 + 8328.691425 * t + 0.0001523 * t2);
    v -= 179 * sin(2.543 + 15542.7543 * t) + 160 * sin(0.1874 + 7214.0629 * t) +
         62 * sin(3.14 + 16657.3828 * t) + 34 * sin(4.827 + 16866.9323 * t) +
         22 * sin(4.9 + 23871.4457 * t) + 12 * sin(2.59 + 14914.4523 * t) +
         7 * sin(0.23 + 6585.7609 * t) + 5 * sin(0.9 + 25195.624 * t) +
         5 * sin(2.32 - 7700.3895 * t) + 5 * sin(3.88 + 8956.9934 * t) +
         5 * sin(0.49 + 7771.3771 * t);
    return v;
}

static double sa_lon_t(double w)
{
    double v = 628.3319653318;
    double t = (w - 1.75347 - M_PI) / v;
    v = ev(t);
    t += (w - sa_lon(t, 10)) / v;
    v = ev(t);
    t += (w - sa_lon(t, -1)) / v;
    return t;
}

static double sa_lon_t2(double w)
{
    double v = 628.3319653318;
    double t = (w - 1.75347 - M_PI) / v;
    t -= (0.000005297 * t * t + 0.0334166 * cos(4.669257 + 628.307585 * t) +
          0.0002061 * cos(2.67823 + 628.307585 * t) * t) / v;
    t += (w - e_lon(t, 8) - M_PI +
          (20.5 + 17.2 * sin(2.1824 - 33.75705 * t)) / SECOND_PER_RAD) / v;
    return t;
}

static double msa_lon(double t, int mn, int sn)
{
    return m_lon(t, mn) + (-3.4E-6) - (e_lon(t, sn) + gxc_sun_lon(t) + M_PI);
}

static double msa_lon_t(double w)
{
    double v = 7771.37714500204;
    double t = (w + 1.08472) / v;
    t += (w - msa_lon(t, 3, 3)) / v;
    v = mv(t) - ev(t);
    t += (w - msa_lon(t, 20, 10)) / v;
    t += (w - msa_lon(t, -1, 60)) / v;
    return t;
}

static double msa_lon_t2(double w)
{
    double v = 7771.37714500204;
    double t = (w + 1.08472) / v;
    double t2 = t * t;
    double l;
    t -= (-0.00003309 * t2 +
          0.10976 * cos(0.784758 + 8328.6914246 * t + 0.000152292 * t2) +
          0.02224 * cos(0.18740 + 7214.0628654 * t - 0.00021848 * t2) -
          0.03342 * cos(4.669257 + 628.307585 * t)) / v;
    l = m_lon(t, 20) - (4.8950632 + 628.3319653318 * t + 0.000005297 * t * t +
          0.0334166 * cos(4.669257 + 628.307585 * t) +
          0.0002061 * cos(2.67823 + 628.307585 * t) * t +
          0.000349 * cos(4.6261 + 1256.61517 * t) - 20.5 / SECOND_PER_RAD);
    v = 7771.38 - 914 * sin(0.7848 + 8328.691425 * t + 0.0001523 * t * t) -
        179 * sin(2.543 + 15542.7543 * t) - 160 * sin(0.1874 + 7214.0629 * t);
    t += (w - l) / v;
    return t;
}

static double qi_high(double w)
{
    double t = sa_lon_t2(w) * 36525;
    t = t - dt_t(t) + ONE_THIRD;
    /* Faithful to upstream: intval($t + 0.5) % 1 is always 0, so branch is always taken. */
    if (1) {
        t = sa_lon_t(w) * 36525 - dt_t(t) + ONE_THIRD;
    }
    return t;
}

static double shuo_high(double w)
{
    double t = msa_lon_t2(w) * 36525;
    t = t - dt_t(t) + ONE_THIRD;
    if (1) {
        t = msa_lon_t(w) * 36525 - dt_t(t) + ONE_THIRD;
    }
    return t;
}

static double qi_low(double w)
{
    double v = 628.3319653318;
    double t = (w - 4.895062166) / v;
    double n;
    t -= (53 * t * t + 334116 * cos(4.67 + 628.307585 * t) +
          2061 * cos(2.678 + 628.3076 * t) * t) / v / 10000000;
    n = 48950621.66 + 6283319653.318 * t + 53 * t * t +
        334166 * cos(4.669257 + 628.307585 * t) +
        3489 * cos(4.6261 + 1256.61517 * t) +
        2060.6 * cos(2.67823 + 628.307585 * t) * t -
        994 - 834 * sin(2.1824 - 33.75705 * t);
    t -= (n / 10000000 - w) / 628.332 + (32 * (t + 1.8) * (t + 1.8) - 20) / SECOND_PER_DAY / 36525;
    return t * 36525 + ONE_THIRD;
}

static double shuo_low(double w)
{
    double v = 7771.37714500204;
    double t = (w + 1.08472) / v;
    t -= (-0.0000331 * t * t + 0.10976 * cos(0.785 + 8328.6914 * t) +
          0.02224 * cos(0.187 + 7214.0629 * t) -
          0.03342 * cos(4.669 + 628.3076 * t)) / v +
         (32 * (t + 1.8) * (t + 1.8) - 20) / SECOND_PER_DAY / 36525;
    return t * 36525 + ONE_THIRD;
}

static double calc_shuo(double jd)
{
    const double pc = 14;
    const double f1 = biyuanbo_lunar_shuo_kb[0] - pc;
    const double f2 = biyuanbo_lunar_shuo_kb[22] - pc;
    const double f3 = 2436935;
    double d = 0;
    size_t i;

    jd += J2000;
    if (jd < f1 || jd >= f3) {
        d = floor(shuo_high(floor((jd + pc - 2451551) / 29.5306) * M_PI * 2) + 0.5);
    } else if (jd >= f1 && jd < f2) {
        for (i = 0; i + 2 < 23; i += 2) {
            if (jd + pc < biyuanbo_lunar_shuo_kb[i + 2]) {
                break;
            }
        }
        d = biyuanbo_lunar_shuo_kb[i] + biyuanbo_lunar_shuo_kb[i + 1] *
            floor((jd + pc - biyuanbo_lunar_shuo_kb[i]) / biyuanbo_lunar_shuo_kb[i + 1]);
        d = floor(d + 0.5);
        if (d == 1683460) {
            d++;
        }
        d -= J2000;
    } else if (jd >= f2 && jd < f3) {
        size_t from;
        char n;
        d = floor(shuo_low(floor((jd + pc - 2451551) / 29.5306) * M_PI * 2) + 0.5);
        from = (size_t) ((jd - f2) / 29.5306);
        n = (from < strlen(biyuanbo_lunar_sb)) ? biyuanbo_lunar_sb[from] : '\0';
        if (n == '1') {
            d += 1;
        } else if (n == '2') {
            d -= 1;
        }
    }
    return d;
}

static double calc_qi(double jd)
{
    const double pc = 7;
    const double f1 = biyuanbo_lunar_qi_kb[0] - pc;
    const double f2 = biyuanbo_lunar_qi_kb[70] - pc;
    const double f3 = 2436935;
    double d = 0;
    size_t i;

    jd += J2000;
    if (jd < f1 || jd >= f3) {
        d = floor(qi_high(floor((jd + pc - 2451259) / 365.2422 * 24) * M_PI / 12) + 0.5);
    } else if (jd >= f1 && jd < f2) {
        for (i = 0; i + 2 < 71; i += 2) {
            if (jd + pc < biyuanbo_lunar_qi_kb[i + 2]) {
                break;
            }
        }
        d = biyuanbo_lunar_qi_kb[i] + biyuanbo_lunar_qi_kb[i + 1] *
            floor((jd + pc - biyuanbo_lunar_qi_kb[i]) / biyuanbo_lunar_qi_kb[i + 1]);
        d = floor(d + 0.5);
        if (d == 1683460) {
            d++;
        }
        d -= J2000;
    } else if (jd >= f2 && jd < f3) {
        size_t from;
        char n;
        d = floor(qi_low(floor((jd + pc - 2451259) / 365.2422 * 24) * M_PI / 12) + 0.5);
        from = (size_t) ((jd - f2) / 365.2422 * 24);
        n = (from < strlen(biyuanbo_lunar_qb)) ? biyuanbo_lunar_qb[from] : '\0';
        if (n == '1') {
            d += 1;
        } else if (n == '2') {
            d -= 1;
        }
    }
    return d;
}

static double qi_accurate(double w)
{
    double t = sa_lon_t(w) * 36525;
    return t - dt_t(t) + ONE_THIRD;
}

static double qi_accurate2(double jd)
{
    double d = M_PI / 12;
    double w = floor((jd + 293) / 365.2422 * 24) * d;
    double a = qi_accurate(w);
    if (a - jd > 5) {
        return qi_accurate(w - d);
    }
    if (a - jd < -5) {
        return qi_accurate(w + d);
    }
    return a;
}

/* --------------------------- LunarYear -------------------------------- */

static int in_int_array(int v, const int *arr, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++) {
        if (arr[i] == v) {
            return 1;
        }
    }
    return 0;
}

int biyuanbo_lunar_build_year(int lunar_year, biyuanbo_lunar_year_t *out)
{
    double jd, w, jq[26], hs[16];
    int day_counts[15], months[15];
    int leap_index;
    int fm = -1, index = -1, y;
    int i;

    memset(out, 0, sizeof(*out));
    out->year = lunar_year;
    i = lunar_year - 4;
    out->ganIndex = (i % 10 < 0) ? (i % 10 + 10) : (i % 10);
    out->zhiIndex = (i % 12 < 0) ? (i % 12 + 12) : (i % 12);

    jd = floor((lunar_year - 2000) * 365.2422 + 180);
    w = floor((jd - 355 + 183) / 365.2422) * 365.2422 + 355;
    if (calc_qi(w) > jd) {
        w -= 365.2422;
    }
    for (i = 0; i < 26; i++) {
        jq[i] = calc_qi(w + 15.2184 * i);
    }
    for (i = 0; i < 31; i++) {
        double d;
        if (i == 0) {
            d = qi_accurate2(jq[0] - 15.2184);
        } else if (i <= 26) {
            d = qi_accurate2(jq[i - 1]);
        } else {
            d = qi_accurate2(jq[25] + 15.2184 * (i - 26));
        }
        out->jieQiJulianDays[i] = d + J2000;
    }

    w = calc_shuo(jq[0]);
    if (w > jq[0]) {
        w -= 29.53;
    }
    for (i = 0; i < 16; i++) {
        hs[i] = calc_shuo(w + 29.5306 * i);
    }
    for (i = 0; i < 15; i++) {
        day_counts[i] = (int) (hs[i + 1] - hs[i]);
        months[i] = i;
    }

    leap_index = 16;
    if (in_int_array(lunar_year, biyuanbo_lunar_leap_11, biyuanbo_lunar_leap_11_count)) {
        leap_index = 13;
    } else if (in_int_array(lunar_year, biyuanbo_lunar_leap_12, biyuanbo_lunar_leap_12_count)) {
        leap_index = 14;
    } else if (hs[13] <= jq[24]) {
        i = 1;
        while (hs[i + 1] > jq[2 * i] && i < 13) {
            i++;
        }
        leap_index = i;
    }
    for (i = leap_index; i < 15; i++) {
        months[i] -= 1;
    }

    y = lunar_year - 1;
    for (i = 0; i < 15; i++) {
        double dm = hs[i] + J2000;
        int v2 = months[i];
        int mc = biyuanbo_lunar_ymc[v2 % 12];
        if (1724360 <= dm && dm < 1729794) {
            mc = biyuanbo_lunar_ymc[(v2 + 1) % 12];
        } else if (1807724 <= dm && dm < 1808699) {
            mc = biyuanbo_lunar_ymc[(v2 + 1) % 12];
        } else if (dm == 1729794 || dm == 1808699) {
            mc = 12;
        }
        if (fm == -1) {
            fm = mc;
            index = mc;
        }
        if (mc < fm) {
            y += 1;
            index = 1;
        }
        fm = mc;
        if (i == leap_index) {
            mc = -mc;
        } else if (dm == 1729794 || dm == 1808699) {
            mc = -11;
        }
        out->months[i].year = y;
        out->months[i].month = mc;
        out->months[i].dayCount = day_counts[i];
        out->months[i].firstJulianDay = hs[i] + J2000;
        out->months[i].index = index;
        if (y == lunar_year) {
            out->dayCount += day_counts[i];
            if (mc < 0) {
                out->leapMonth = -mc;
            }
        }
        index++;
    }
    out->monthCount = 15;
    return 1;
}

/* ----------------------------- Lunar ---------------------------------- */

static long ymd_key(int y, int m, int d)
{
    return (long) y * 10000 + m * 100 + d;
}

static long long ymdhms_key(int y, int m, int d, int h, int min, int s)
{
    return (long long) y * 10000000000LL + (long long) m * 100000000LL +
           (long long) d * 1000000LL + (long long) h * 10000LL +
           (long long) min * 100LL + s;
}

static void copy_name(const char *src, char *buf, size_t len)
{
    size_t n = strlen(src);
    if (n >= len) {
        n = len - 1;
    }
    memcpy(buf, src, n);
    buf[n] = '\0';
}

void convert_jie_qi_name(const char *key, char *buf, size_t len)
{
    size_t i;
    for (i = 0; i < 24; i++) {
        if (strcmp(biyuanbo_lunar_jie_qi[i], key) == 0) {
            copy_name(key, buf, len);
            return;
        }
    }
    if (strcmp("DONG_ZHI", key) == 0) copy_name("\xE5\x86\xAC\xE8\x87\xB3", buf, len);
    else if (strcmp("DA_HAN", key) == 0) copy_name("\xE5\xA4\xA7\xE5\xAF\x92", buf, len);
    else if (strcmp("XIAO_HAN", key) == 0) copy_name("\xE5\xB0\x8F\xE5\xAF\x92", buf, len);
    else if (strcmp("LI_CHUN", key) == 0) copy_name("\xE7\xAB\x8B\xE6\x98\xA5", buf, len);
    else if (strcmp("DA_XUE", key) == 0) copy_name("\xE5\xA4\xA7\xE9\x9B\xAA", buf, len);
    else if (strcmp("YU_SHUI", key) == 0) copy_name("\xE9\x9B\xA8\xE6\xB0\xB4", buf, len);
    else if (strcmp("JING_ZHE", key) == 0) copy_name("\xE6\x83\x8A\xE8\x9B\xB0", buf, len);
    else copy_name(key, buf, len);
}

static void compute_lunar_details(biyuanbo_lunar_t *l, const biyuanbo_lunar_year_t *ly,
                                  int solar_year, int solar_month, int solar_day,
                                  int hour, int minute, int second)
{
    int i, index, offset, g, z, g_exact, z_exact;
    int li_y, li_m, li_d, li_h, li_mi, li_s;
    long ymd, li_ymd;
    long long ymdhms, li_ymdhms;
    double noon_jd;
    int day_offset;
    int hm;

    memcpy(l->jieQiJulianDays, ly->jieQiJulianDays, sizeof(l->jieQiJulianDays));

    /* computeYear: year pillar starts from the first day of lunar January */
    offset = l->year - 4;
    l->yearGanIndex = (offset % 10 < 0) ? (offset % 10 + 10) : (offset % 10);
    l->yearZhiIndex = (offset % 12 < 0) ? (offset % 12 + 12) : (offset % 12);
    g = l->yearGanIndex;
    z = l->yearZhiIndex;
    g_exact = g;
    z_exact = z;

    ymd = ymd_key(solar_year, solar_month, solar_day);
    ymdhms = ymdhms_key(solar_year, solar_month, solar_day, hour, minute, second);
    biyuanbo_solar_from_julian_day(l->jieQiJulianDays[4], &li_y, &li_m, &li_d, &li_h, &li_mi, &li_s);
    if (li_y != solar_year) {
        biyuanbo_solar_from_julian_day(l->jieQiJulianDays[28], &li_y, &li_m, &li_d, &li_h, &li_mi, &li_s);
    }
    li_ymd = ymd_key(li_y, li_m, li_d);
    li_ymdhms = ymdhms_key(li_y, li_m, li_d, li_h, li_mi, li_s);

    if (l->year == solar_year) {
        if (ymd < li_ymd) { g--; z--; }
        if (ymdhms < li_ymdhms) { g_exact--; z_exact--; }
    } else if (l->year < solar_year) {
        if (ymd >= li_ymd) { g++; z++; }
        if (ymdhms >= li_ymdhms) { g_exact++; z_exact++; }
    }
    l->yearGanIndexByLiChun = (g < 0 ? g + 10 : g) % 10;
    l->yearZhiIndexByLiChun = (z < 0 ? z + 12 : z) % 12;
    l->yearGanIndexExact = (g_exact < 0 ? g_exact + 10 : g_exact) % 10;
    l->yearZhiIndexExact = (z_exact < 0 ? z_exact + 12 : z_exact) % 12;

    /* computeMonth: index -3 before DaXue, -2 between DaXue/XiaoHan,
     * -1 between XiaoHan/LiChun, 0 after LiChun */
    index = -3;
    {
        int start_y = 0, start_m = 0, start_d = 0, start_h = 0, start_mi = 0, start_s = 0;
        int has_start = 0;
        for (i = 0; i < 31; i += 2) {
            int end_y, end_m, end_d, eh, emi, es;
            long symd = has_start ? ymd_key(start_y, start_m, start_d) : ymd;
            biyuanbo_solar_from_julian_day(l->jieQiJulianDays[i], &end_y, &end_m, &end_d, &eh, &emi, &es);
            if (ymd >= symd && ymd < ymd_key(end_y, end_m, end_d)) {
                break;
            }
            start_y = end_y; start_m = end_m; start_d = end_d;
            start_h = eh; start_mi = emi; start_s = es;
            has_start = 1;
            index++;
        }
        offset = (((l->yearGanIndexByLiChun + (index < 0 ? 1 : 0)) % 5 + 1) * 2) % 10;
        l->monthGanIndex = ((index < 0 ? index + 10 : index) + offset) % 10;
        l->monthZhiIndex = ((index < 0 ? index + 12 : index) + BIYUANBO_LUNAR_BASE_MONTH_ZHI_INDEX) % 12;

        has_start = 0;
        index = -3;
        for (i = 0; i < 31; i += 2) {
            int end_y, end_m, end_d, eh, emi, es;
            long long stime = has_start ? ymdhms_key(start_y, start_m, start_d, start_h, start_mi, start_s) : ymdhms;
            biyuanbo_solar_from_julian_day(l->jieQiJulianDays[i], &end_y, &end_m, &end_d, &eh, &emi, &es);
            if (ymdhms >= stime && ymdhms < ymdhms_key(end_y, end_m, end_d, eh, emi, es)) {
                break;
            }
            start_y = end_y; start_m = end_m; start_d = end_d;
            start_h = eh; start_mi = emi; start_s = es;
            has_start = 1;
            index++;
        }
        offset = (((l->yearGanIndexExact + (index < 0 ? 1 : 0)) % 5 + 1) * 2) % 10;
        l->monthGanIndexExact = ((index < 0 ? index + 10 : index) + offset) % 10;
        l->monthZhiIndexExact = ((index < 0 ? index + 12 : index) + BIYUANBO_LUNAR_BASE_MONTH_ZHI_INDEX) % 12;
    }

    /* computeDay */
    noon_jd = biyuanbo_solar_julian_day(solar_year, solar_month, solar_day, 12, 0, 0);
    day_offset = (int) noon_jd - 11;
    l->dayGanIndex = day_offset % 10;
    l->dayZhiIndex = day_offset % 12;
    l->dayGanIndexExact2 = l->dayGanIndex;
    l->dayZhiIndexExact2 = l->dayZhiIndex;

    hm = hour * 100 + minute;
    if (hm >= 2300 && hm <= 2359) {
        l->dayGanIndexExact = (l->dayGanIndex + 1) % 10;
        l->dayZhiIndexExact = (l->dayZhiIndex + 1) % 12;
    } else {
        l->dayGanIndexExact = l->dayGanIndex;
        l->dayZhiIndexExact = l->dayZhiIndex;
    }

    /* computeTime */
    l->timeZhiIndex = (hour == 23) ? 0 : (hour + 1) / 2;
    l->timeGanIndex = (l->dayGanIndexExact % 5 * 2 + l->timeZhiIndex) % 10;

    /* computeWeek */
    l->weekIndex = ((int) (biyuanbo_solar_julian_day(solar_year, solar_month, solar_day, hour, minute, second) + 0.5) + 7000001) % 7;
}

int biyuanbo_lunar_from_solar(int year, int month, int day, int hour, int minute, int second,
                              biyuanbo_lunar_t *out, biyuanbo_lunar_year_t *ly)
{
    double solar_jd;
    long day_num;
    int i;

    memset(out, 0, sizeof(*out));
    if (!biyuanbo_lunar_build_year(year, ly)) {
        return 0;
    }
    solar_jd = biyuanbo_solar_julian_day(year, month, day, 0, 0, 0);
    day_num = (long) floor(solar_jd + 0.5);
    for (i = 0; i < ly->monthCount; i++) {
        long first = (long) floor(ly->months[i].firstJulianDay + 0.5);
        long days = day_num - first;
        if (days < ly->months[i].dayCount) {
            out->year = ly->months[i].year;
            out->month = ly->months[i].month;
            out->day = (int) days + 1;
            break;
        }
    }
    if (out->year == 0) {
        return 0;
    }
    out->hour = hour;
    out->minute = minute;
    out->second = second;
    compute_lunar_details(out, ly, year, month, day, hour, minute, second);
    return 1;
}

int biyuanbo_lunar_from_ymd(int year, int month, int day, int hour, int minute, int second,
                            biyuanbo_lunar_t *out, biyuanbo_lunar_year_t *ly,
                            int *solar_y, int *solar_m, int *solar_d)
{
    int sy, sm, sd, sh, smi, ss;
    int i;

    memset(out, 0, sizeof(*out));
    if (!biyuanbo_lunar_build_year(year, ly)) {
        return 0;
    }
    for (i = 0; i < ly->monthCount; i++) {
        if (ly->months[i].year == year && ly->months[i].month == month) {
            break;
        }
    }
    if (i >= ly->monthCount || day < 1 || day > ly->months[i].dayCount) {
        return 0;
    }
    biyuanbo_solar_from_julian_day(ly->months[i].firstJulianDay + day - 1,
                                   &sy, &sm, &sd, &sh, &smi, &ss);
    if (sy != year) {
        biyuanbo_lunar_build_year(sy, ly);
    }
    out->year = year;
    out->month = month;
    out->day = day;
    out->hour = hour;
    out->minute = minute;
    out->second = second;
    *solar_y = sy;
    *solar_m = sm;
    *solar_d = sd;
    compute_lunar_details(out, ly, sy, sm, sd, hour, minute, second);
    return 1;
}
