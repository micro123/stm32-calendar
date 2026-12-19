#include "render.h"
#include <stdio.h>
#include <string.h>

struct glyph { uint32_t key, offset; uint8_t size, w, h; };
#include "glyphs.inc"

#define RGB(c) ((((c) >> 8) & 0xf800) | (((c) >> 5) & 0x07e0) | (((c) >> 3) & 31))
enum {
	paper = RGB(0xfaf8ef), pine = RGB(0x113e40), ink = RGB(0x173c3a),
	jade = RGB(0x247564), fog = RGB(0x576e69), seal = RGB(0xc14a36),
	gold = RGB(0xf6d79a), line = RGB(0xdcded2), snow = RGB(0xfffef5),
	side = 310
};
static uint16_t *fb;

static void rect(int x, int y, int w, int h, uint16_t color)
{
	for (int j = y; j < y+h; j++)
		for (int i = x; i < x+w; i++) fb[j*WIDTH+i] = color;
}

static void disc(int x, int y, int r, uint16_t color)
{
	for (int j = -r; j <= r; j++) {
		int n = r;
		while (n*n+j*j > r*r) n--;
		rect(x-n, y+j, 2*n+1, 1, color);
	}
}

static uint16_t mix(uint16_t bg, uint16_t fg, unsigned a)
{
	a = (a+4) >> 3;
	unsigned b = 32-a;
	return (((fg&0xf81f)*a+(bg&0xf81f)*b)>>5 & 0xf81f) |
	       (((fg&0x07e0)*a+(bg&0x07e0)*b)>>5 & 0x07e0);
}

/* Only ASCII and three-byte CJK characters from the compiled atlas are used. */
static void text(int cx, int cy, int size, const char *str, uint16_t color)
{
	const struct glyph *run[32];
	int count = 0, width = 0;
	const uint8_t *s = (const uint8_t *)str;
	while (*s && count < 32) {
		uint32_t key = *s++;
		if (key >= 0xe0) {
			key = (key << 16) | (s[0] << 8) | s[1];
			s += 2;
		}
		for (unsigned i = 0; i < sizeof(glyphs)/sizeof(*glyphs); i++) {
			const struct glyph *g = &glyphs[i];
			if (g->size == size && g->key == key) {
				run[count++] = g;
				width += g->w;
				break;
			}
		}
	}
	int x = cx - width/2;
	for (int i = 0; i < count; i++) {
		const struct glyph *g = run[i];
		const uint8_t *alpha = masks + g->offset;
		for (int row = 0; row < g->h; row++) {
			uint16_t *dst = fb + (cy - g->h/2 + row)*WIDTH + x;
			for (int col = 0; col < g->w; col++) {
				unsigned a = *alpha++;
				if (a) dst[col] = mix(dst[col], color, a+1);
			}
		}
		x += g->w;
	}
}

static void landscape(void)
{
	static const int ridge[][12] = {
		{467,448,460,444,458,469,447,439,455,433,416,431},
		{461,469,485,477,472,489,493,480,470,467,451,462},
		{492,499,515,511,504,519,525,517,495,504,491,478},
		{506,521,534,549,552,561,559,544,538,532,515,504}
	};
	static const uint16_t colors[] = {
		RGB(0x5e9183), RGB(0x397670), RGB(0x235c59), RGB(0x0c3338)
	};
	disc(209, 448, 45, gold);
	for (int x = 0; x < side; x++) {
		int i = x/29, p = x%29;
		for (int k = 0; k < 4; k++) {
			int y = (ridge[k][i]*(29-p) + ridge[k][i+1]*p)/29;
			y += ((x*37 + k*11) % 17) / 7;
			rect(x,y,1,HEIGHT-y,colors[k]);
		}
	}
	for (int i = 0; i < 3; i++) {
		int x = 59 + i*31, y = 420 - (i%2)*15;
		for (int j = -9; j <= 9; j++) rect(x+j,y+(9-(j<0?-j:j))/3,1,2,gold);
	}
}

static const char *const weekdays[] = {"日","一","二","三","四","五","六"};
static const char *const months_cn[] = {"","正月","二月","三月","四月","五月","六月",
	"七月","八月","九月","十月","冬月","腊月"};
static const char *const days_cn[] = {"","初一","初二","初三","初四","初五","初六","初七","初八",
	"初九","初十","十一","十二","十三","十四","十五","十六","十七","十八","十九",
	"二十","廿一","廿二","廿三","廿四","廿五","廿六","廿七","廿八","廿九","三十"};

static void moon_month(char *s, struct date l)
{
	snprintf(s, 16, "%s%s", l.month < 0 ? "闰" : "", months_cn[l.month<0?-l.month:l.month]);
}

void draw_month(uint16_t *pixels, struct date focus, struct date today, bool preview)
{
	static const char *const stems[] = {"甲","乙","丙","丁","戊","己","庚","辛","壬","癸"};
	static const char *const branches[] = {"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
	static const char *const animals[] = {"鼠","牛","虎","兔","龙","蛇","马","羊","猴","鸡","狗","猪"};
	char s[64], month[16];
	fb = pixels;
	rect(0,0,WIDTH,HEIGHT,paper);
	rect(0,0,side,HEIGHT,pine);
	landscape();
	struct date l = lunar(focus);
	moon_month(month,l);
	int y = l.year-4;
	snprintf(s,sizeof(s),"星期%s", weekdays[weekday(focus)]);
	text(155,51,24,s,gold);
	snprintf(s,sizeof(s),"%02d",focus.day);
	text(155,143,118,s,snow);
	snprintf(s,sizeof(s),"农历%s%s",month,days_cn[l.day]);
	text(155,238,24,s,snow);
	snprintf(s,sizeof(s),"%s%s%s年",stems[y%10],branches[y%12],animals[y%12]);
	text(155,277,24,s,gold);
	snprintf(s,sizeof(s),"%d年%02d月",focus.year,focus.month);
	text(447,52,32,s,ink);
	const char *event = festival(focus,l);
	const char *term = solar_term(focus);
	if (preview) rect(882,32,88,40,jade);
	text(926,52,18,preview ? "回今天" : (valid_date(today) ? "今天" : "待校时"),preview?snow:fog);
	if (*event) text(827,52,18,event,seal);
	if (*term) text(748,52,18,term,jade);
	for (int col = 0; col < 7; col++)
		text(GRID_X+CELL_W/2+CELL_W*col,109,18,weekdays[(col+1)%7],col>=5?seal:fog);
	int first = (weekday((struct date){focus.year,focus.month,1})+6)%7;
	int n = days_in_month(focus.year,focus.month);
	int rows = (first+n+6)/7, height = GRID_H/rows;
	for (int i = 0; i < rows; i++) rect(GRID_X,GRID_Y+i*height,7*CELL_W,1,line);
	for (int day = 1; day <= n; day++) {
		struct date d = {focus.year,focus.month,day};
		struct date moon = lunar(d);
		int index = first+day-1, col = index%7;
		int x = GRID_X+CELL_W/2+CELL_W*col, cy = GRID_Y+(index/7)*height+height/2;
		bool selected = day==focus.day;
		if (selected) disc(x,cy,34,seal);
		else if (today.year==d.year && today.month==d.month && day==today.day)
			disc(x+26,cy-21,4,seal);
		snprintf(s,sizeof(s),"%d",day);
		text(x,cy-12,29,s,selected?snow:(col>=5?seal:ink));
		moon_month(month,moon);
		event = festival(d,moon);
		term = solar_term(d);
		const char *label = *event ? event : *term ? term : moon.day==1 ? month : days_cn[moon.day];
		text(x,cy+15,18,label,selected?snow:*event?seal:*term?jade:fog);
	}
}

void draw_clock(uint16_t *pixels, int hour, int minute, int second)
{
	char time[24] = "--:--:--";
	if (hour >= 0) snprintf(time,sizeof(time),"%02d:%02d:%02d",hour,minute,second);
	fb = pixels;
	rect(0,CLOCK_Y,side,CLOCK_H,pine);
	text(155,CLOCK_Y+CLOCK_H/2,46,time,snow);
}
