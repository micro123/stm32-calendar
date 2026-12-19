#pragma once
#include <stdbool.h>

struct date {
	int year, month, day;
};
/* Negative month numbers denote an intercalary lunar month. */
struct date lunar(struct date d);
int days_in_month(int year, int month);
bool valid_date(struct date d);
int weekday(struct date d); /* Sunday = 0 */
const char *festival(struct date d, struct date moon);
const char *solar_term(struct date d);
int days_between(struct date from, struct date to);
struct date add_days(struct date d, int delta);
struct date next_lunar(struct date origin, struct date from);
