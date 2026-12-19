#include "calendar.h"
#include <stdint.h>

static const struct {
	int32_t start;
	int16_t year;
	int8_t month;
} months[] = {
#include "months.inc"
};

int days_in_month(int year, int month)
{
	static const int n[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	if (month < 1 || month > 12) {
		return 0;
	}
	return n[month] + (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
}

bool valid_date(struct date d)
{
	return d.year >= 2000 && d.year <= 2099 && d.day >= 1 &&
	       d.day <= days_in_month(d.year, d.month);
}

static int offset(struct date d)
{
	int years = d.year - 2000;
	int n = years * 365 + (years + 3) / 4 + d.day - 1;
	for (int m = 1; m < d.month; m++) {
		n += days_in_month(d.year, m);
	}
	return n;
}

int weekday(struct date d)
{
	return (offset(d) + 6) % 7;
}

static int month_at(int day)
{
	int lo = 0, hi = sizeof(months) / sizeof(months[0]);
	while (lo + 1 < hi) {
		int mid = (lo + hi) / 2;
		if (months[mid].start <= day) {
			lo = mid;
		} else {
			hi = mid;
		}
	}
	return lo;
}

struct date lunar(struct date d)
{
	if (!valid_date(d)) {
		return (struct date){0};
	}
	int n = offset(d), i = month_at(n);
	return (struct date){months[i].year, months[i].month, n - months[i].start + 1};
}

const char *festival(struct date d, struct date moon)
{
	if (moon.month == 12 && moon.day >= 29 && months[month_at(offset(d) + 1)].month == 1) {
		return "除夕";
	}
	switch (moon.month * 100 + moon.day) {
	case 101:
		return "春节";
	case 115:
		return "元宵";
	case 505:
		return "端午";
	case 707:
		return "七夕";
	case 815:
		return "中秋";
	case 909:
		return "重阳";
	case 1208:
		return "腊八";
	}
	switch (d.month * 100 + d.day) {
	case 101:
		return "元旦";
	case 501:
		return "劳动节";
	case 1001:
		return "国庆";
	}
	return "";
}

const char *solar_term(struct date d)
{
	static const char *const names[] = {"小寒", "大寒", "立春", "雨水", "惊蛰", "春分",
					    "清明", "谷雨", "立夏", "小满", "芒种", "夏至",
					    "小暑", "大暑", "立秋", "处暑", "白露", "秋分",
					    "寒露", "霜降", "立冬", "小雪", "大雪", "冬至"};
	static const uint8_t terms[][24] = {
#include "terms.inc"
	};
	if (!valid_date(d)) {
		return "";
	}
	int index = (d.month - 1) * 2 + (d.day > 15);
	return terms[d.year - 2000][index] == d.day ? names[index] : "";
}
