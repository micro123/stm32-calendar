#include "render.h"
#include <stdio.h>
#include <stdlib.h>
static uint16_t pixels[WIDTH*HEIGHT];
int main(int argc, char **argv)
{
	struct date today = {2026, 12, 19};
	if (argc == 4) today = (struct date){atoi(argv[1]),atoi(argv[2]),atoi(argv[3])};
	if (!valid_date(today)) return 1;
	draw_month(pixels,today,today,false);
	draw_clock(pixels,11,35,29);
	fwrite(pixels,sizeof(pixels),1,stdout);
}
