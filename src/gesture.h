#pragma once
#include "calendar.h"

struct point {
	int x, y;
};
/* A zero date resumes live display. Unchanged gestures return false. */
bool gesture(struct point from, struct point to, struct date focus, struct date *result);
struct date preview_for(struct date selection, struct date today);
