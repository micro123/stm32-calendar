#include "gesture.h"
#include "render.h"
#include <assert.h>

int main(void)
{
	struct date d = {2024, 1, 31}, out;
	struct date today = {2026, 12, 19};
	assert(!preview_for(today, today).year);
	assert(preview_for((struct date){2026, 11, 19}, today).month == 11);
	assert(preview_for((struct date){2025, 12, 19}, today).year == 2025);
	assert(preview_for((struct date){2026, 12, 18}, today).day == 18);
	struct point a = {900, 327}, b = {680, 324};
	assert(gesture(a, b, d, &out) && out.month == 2 && out.day == 29);
	assert(gesture(b, a, d, &out) && out.year == 2023 && out.month == 12 && out.day == 31);
	assert(!gesture(a, b, (struct date){2099, 12, 31}, &out));
	assert(!gesture(b, a, (struct date){2000, 1, 1}, &out));
	assert(gesture((struct point){122, 234}, (struct point){121, 230}, d, &out) && !out.year);
	for (int y = 2000; y <= 2099; y++) {
		for (int m = 1; m <= 12; m++) {
			d = (struct date){y, m, 1};
			int first = (weekday(d) + 6) % 7, days = days_in_month(y, m);
			int rows = (days + first + 6) / 7;
			for (int i = 0; i < rows * 7; i++) {
				struct point p = {GRID_X + CELL_W * (i % 7) + CELL_W / 2,
						  GRID_Y + (i / 7) * (GRID_H / rows) +
							  (GRID_H / rows) / 2};
				bool valid = i >= first && i < first + days;
				assert(gesture(p, p, d, &out) == valid);
				if (valid) {
					assert(out.year == y && out.month == m &&
					       out.day == i - first + 1);
				}
			}
		}
	}
}
