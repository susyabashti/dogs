#include "time.h"
#include "stdlib.h"

static int is_leap_year(int year)
{
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// Pure UTC epoch conversion (local timegm equivalent): computed directly from
// the struct tm fields, with no TZ environment manipulation, no globals and
// no tzset(), so it is safe to call from any request thread. tm_wday,
// tm_yday and tm_isdst are ignored.
time_t portable_timegm(struct tm *tm)
{
  static const int month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

  int year = tm->tm_year + 1900;

  long days = 0;
  for (int y = 1970; y < year; y++)
    days += is_leap_year(y) ? 366 : 365;
  for (int y = year; y < 1970; y++)
    days -= is_leap_year(y) ? 366 : 365;

  for (int m = 0; m < tm->tm_mon; m++)
    days += month_days[m];
  if (tm->tm_mon > 1 && is_leap_year(year))
    days++;

  days += tm->tm_mday - 1;

  return days * 86400L + tm->tm_hour * 3600L + tm->tm_min * 60L + tm->tm_sec;
}
