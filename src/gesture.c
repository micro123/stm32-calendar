#include "gesture.h"
#include "render.h"
#include <stdlib.h>

bool gesture(struct point from, struct point to, struct date focus, struct date *result)
{
	int dx = to.x - from.x, dy = to.y - from.y;
	if (!valid_date(focus)) {
		return false;
	}
	if (abs(dx) >= 78 && abs(dx) > 2 * abs(dy)) {
		int index = focus.year * 12 + focus.month - 1 + (dx < 0 ? 1 : -1);
		struct date next = {index / 12, index % 12 + 1, focus.day};
		int last = days_in_month(next.year, next.month);
		if (next.day > last) {
			next.day = last;
		}
		if (!valid_date(next)) {
			return false;
		}
		*result = next;
		return true;
	}
	if (abs(dx) > 22 || abs(dy) > 22) {
		return false;
	}
	if (to.x < 310 || (to.x >= 850 && to.y < 92)) {
		*result = (struct date){0};
		return true;
	}
	if (to.x < GRID_X || to.x >= GRID_X + CELL_W * 7 || to.y < GRID_Y) {
		return false;
	}
	int first = (weekday((struct date){focus.year, focus.month, 1}) + 6) % 7;
	int n = days_in_month(focus.year, focus.month);
	int rows = (first + n + 6) / 7;
	int col = (to.x - GRID_X) / CELL_W, row = (to.y - GRID_Y) / (GRID_H / rows);
	int day = row * 7 + col + 1 - first;
	if (day < 1 || day > n) {
		return false;
	}
	*result = (struct date){focus.year, focus.month, day};
	return true;
}

struct date preview_for(struct date selection, struct date today)
{
	if (selection.year == today.year && selection.month == today.month &&
	    selection.day == today.day) {
		return (struct date){0};
	}
	return selection;
}

