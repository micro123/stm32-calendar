#include "agenda.h"
#include "alarm.h"
#include "control.h"
#include "state.h"
#include "state_codec.h"
#include "text_format.h"
#include "todo.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

bool agenda_writable = true;
static bool save_ok = true;
static int saved_agenda, saved_alarms, saved_settings, saved_todos;

bool title_glyph(uint32_t cp)
{
	return cp >= 0x4e00 && cp <= 0x9fff;
}

bool state_save_agenda(const struct agenda *a)
{
	(void)a;
	saved_agenda++;
	return save_ok;
}

bool state_save_alarms(const struct alarm *a)
{
	(void)a;
	saved_alarms++;
	return save_ok;
}

bool state_save_settings(const struct settings *s)
{
	(void)s;
	saved_settings++;
	return save_ok;
}

bool state_save_todos(const struct todo *t)
{
	(void)t;
	saved_todos++;
	return save_ok;
}

static void test_calendar(void)
{
	assert(days_between((struct date){2026, 12, 19}, (struct date){2026, 12, 20}) == 1);
	assert(days_between((struct date){2024, 2, 28}, (struct date){2024, 3, 1}) == 2);
	assert(days_between((struct date){2025, 12, 31}, (struct date){2026, 1, 1}) == 1);
	struct date added = add_days((struct date){2024, 2, 28}, 2);
	assert(valid_date(added) && added.year == 2024 && added.month == 3 && added.day == 1);
	added = add_days((struct date){2025, 12, 31}, 1);
	assert(added.year == 2026 && added.month == 1 && added.day == 1);
	assert(!add_days((struct date){2099, 12, 31}, 1).year);
	assert(!add_days((struct date){2000, 1, 1}, -1).year);

	struct date origin = {2026, 2, 17}; /* lunar 2026-01-01 */
	struct date next = next_lunar(origin, (struct date){2026, 12, 19});
	assert(valid_date(next) && days_between((struct date){2026, 12, 19}, next) >= 0);
	struct date moon = lunar(next);
	assert(moon.year == 2027 && moon.month == 1 && moon.day == 1);
	next = next_lunar(origin, (struct date){2026, 1, 1});
	assert(!memcmp(&next, &origin, sizeof(origin)));

	/* A leap-month origin uses the ordinary month in later years. */
	struct date leap = {2025, 7, 25};
	moon = lunar(leap);
	assert(moon.year == 2025 && moon.month == -6 && moon.day == 1);
	next = next_lunar(leap, (struct date){2025, 8, 1});
	assert(valid_date(next));
	moon = lunar(next);
	assert(moon.month == 6 && moon.day == 1 && moon.year > 2025);
	/* The origin day itself still counts. */
	next = next_lunar(leap, (struct date){2025, 7, 1});
	assert(!memcmp(&next, &leap, sizeof(leap)));
}

static void test_events(void)
{
	char buf[192];
	struct date today = {2026, 12, 19};
	agenda = (struct agenda){0};
	assert(agenda_command("EVENT ADD 2026-12-20 ONCE 考试", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 1"));
	assert(saved_agenda == 1);
	assert(event_matches(&agenda.items[0], (struct date){2026, 12, 20}));
	assert(!event_matches(&agenda.items[0], (struct date){2027, 12, 20}));
	assert(!agenda_command("EVENT ADD 2026-12-20 ONCE 考试", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR DUPLICATE"));
	assert(agenda_command("EVENT ADD 2026-12-21 YEAR 纪念日", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 2"));
	assert(event_matches(&agenda.items[1], (struct date){2027, 12, 21}));
	assert(!event_matches(&agenda.items[1], (struct date){2027, 12, 22}));
	assert(agenda_command("EVENT ADD 2026-02-17 LUNAR 生日", today, buf, sizeof(buf)));
	assert(event_matches(&agenda.items[2], (struct date){2026, 2, 17}));
	assert(event_matches(&agenda.items[2], (struct date){2027, 2, 6}));

	assert(!agenda_command("EVENT ADD 2026-12-22 ONCE  bad", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR TITLE"));
	assert(!agenda_command("EVENT ADD 2026-02-30 ONCE 考试", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR INPUT"));
	assert(!agenda_command("EVENT ADD 2026-12-22 ONCE aaaaaaaaaaaaaaaaa", today, buf,
			       sizeof(buf)));
	assert(!strcmp(buf, "ERR TITLE"));

	assert(!agenda_command("EVENT LIST", today, buf, sizeof(buf)));
	assert(!strncmp(buf, "OK READY COUNT 3 IDS 1 2 3", 26));
	assert(!agenda_command("EVENT GET 3", today, buf, sizeof(buf)));
	assert(strstr(buf, "OK 3 2026-02-17 LUNAR DUE 2027-02-06 DAYS 49 TITLE 生日"));
	const char *titles[4];
	assert(agenda_matches((struct date){2026, 12, 20}, titles, 4) == 1);
	assert(!strcmp(titles[0], "考试"));

	save_ok = false;
	assert(!agenda_command("EVENT DEL 1", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR STORAGE"));
	assert(agenda.items[0].year == 2026);
	save_ok = true;
	assert(agenda_command("EVENT DEL 1", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "OK"));
	assert(!agenda.items[0].year);
	assert(!agenda_command("EVENT DEL 1", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR MISSING"));
	assert(!agenda_command("EVENT GET 1", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR MISSING"));
	assert(agenda_command("EVENT CLEAR", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "OK"));
	assert(!agenda.items[0].year && !agenda.items[1].year && !agenda.items[2].year);
	assert(!agenda_command("EVENT CLEAR", today, buf, sizeof(buf)));
	assert(!strcmp(buf, "OK"));
}

static void test_alarms(void)
{
	char buf[192];
	agenda_writable = true;
	memset(alarms, 0, sizeof(alarms));
	assert(alarm_command("ALARM ADD 07:30 0111110 起床", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 1"));
	assert(alarms[0].mask == 0x3e && alarms[0].enabled);
	assert(alarm_command("ALARM ADD 07:30 DAILY 会议", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 2"));
	assert(alarms[1].mask == 0x7f);
	assert(!alarm_command("ALARM ADD 24:00 DAILY 会议", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR INPUT"));
	assert(!alarm_command("ALARM ADD 08:00 0000000 会议", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR INPUT"));
	assert(!alarm_command("ALARM ADD 07:30 0111110 起床", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR DUPLICATE"));

	struct date monday = {2026, 12, 21};
	assert(weekday(monday) == 1);
	assert(alarm_poll(monday, 7, 29) == -1);
	assert(alarm_poll(monday, 7, 30) == 0);
	assert(alarm_poll(monday, 7, 30) == -1);
	assert(alarm_poll(monday, 7, 31) == -1);
	struct date sunday = {2026, 12, 20};
	assert(weekday(sunday) == 0);
	assert(alarm_poll(sunday, 7, 30) == 1);
	assert(alarm_poll((struct date){2026, 12, 27}, 7, 30) == 1);

	assert(!alarm_command("ALARM GET 2", buf, sizeof(buf)));
	assert(strstr(buf, "OK 2 07:30 MASK 1111111 ENABLED 1 TITLE 会议"));
	assert(alarm_command("ALARM OFF 1", buf, sizeof(buf)));
	assert(!alarms[0].enabled);
	assert(alarm_poll((struct date){2026, 12, 28}, 7, 30) == 1);
	assert(!alarm_command("ALARM LIST", buf, sizeof(buf)));
	assert(strstr(buf, "OK READY COUNT 2"));
	assert(alarm_command("ALARM DEL 2", buf, sizeof(buf)));
	assert(alarm_empty(&alarms[1]));
	assert(!alarm_command("ALARM DEL 2", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR MISSING"));
	assert(!alarm_command("ALARM LIST", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK READY COUNT 1 IDS 1"));
	assert(alarm_command("ALARM CLEAR", buf, sizeof(buf)));
	assert(!alarm_due_count());
	assert(!alarm_command("ALARM CLEAR", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK"));
}

static void test_todos(void)
{
	char buf[192];
	memset(todos, 0, sizeof(todos));
	assert(todo_command("TODO ADD 买药", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 1"));
	assert(agenda_writable);
	assert(!todo_command("TODO ADD 买药", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR DUPLICATE"));
	assert(todo_command("TODO ADD 生日蛋糕", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 2"));
	assert(todo_pending() == 2);
	assert(!todo_command("TODO LIST", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK READY COUNT 2 PENDING 2 IDS 1 2"));
	assert(todo_command("TODO DONE 1", buf, sizeof(buf)));
	assert(todos[0].done && todo_pending() == 1);
	assert(!todo_command("TODO GET 1", buf, sizeof(buf)));
	assert(!strcmp(buf, "OK 1 DONE 1 TITLE 买药"));
	assert(todo_command("TODO UNDO 1", buf, sizeof(buf)));
	assert(!todos[0].done);
	assert(todo_command("TODO TOGGLE 2", buf, sizeof(buf)));
	assert(todos[1].done);
	assert(todo_command("TODO DEL 2", buf, sizeof(buf)));
	assert(todo_empty(&todos[1]));
	assert(!todo_command("TODO GET 2", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR MISSING"));
	save_ok = false;
	assert(!todo_command("TODO DONE 1", buf, sizeof(buf)));
	assert(!strcmp(buf, "ERR STORAGE"));
	assert(!todos[0].done);
	save_ok = true;
	assert(todo_command("TODO CLEAR", buf, sizeof(buf)));
	assert(!todo_count());
	assert(!todo_command("TODO CLEAR", buf, sizeof(buf)));
}

static void test_text_format(void)
{
	struct app_state st;
	memset(&st, 0, sizeof(st));
	st.settings = (struct settings){.brightness = 7,
					.idle_seconds = 60,
					.reminder_enabled = 1,
					.reminder_hour = 8,
					.reminder_minute = 30};
	st.agenda.items[0] = (struct event){2026, 12, 20, ONCE, "考试"};
	st.alarms[0] = (struct alarm){.hour = 7, .minute = 30, .mask = 0x7f, .enabled = 1,
				      .title = "起床"};
	st.todos[0] = (struct todo){.done = 0, .title = "买药"};
	st.todos[1] = (struct todo){.done = 1, .title = "读书"};
	char text[4096];
	size_t len = text_format_export(text, sizeof(text), &st);
	assert(len > 0 && len < sizeof(text));
	struct app_state parsed;
	memset(&parsed, 0, sizeof(parsed));
	assert(text_format_parse(text, len, &parsed));
	assert(parsed.settings.brightness == 7 && parsed.settings.idle_seconds == 60);
	assert(parsed.settings.reminder_enabled == 1 && parsed.settings.reminder_hour == 8 &&
	       parsed.settings.reminder_minute == 30);
	assert(parsed.agenda.items[0].year == 2026 && parsed.agenda.items[0].repeat == ONCE);
	assert(!strcmp(parsed.agenda.items[0].title, "考试"));
	assert(parsed.alarms[0].hour == 7 && parsed.alarms[0].mask == 0x7f);
	assert(!strcmp(parsed.alarms[0].title, "起床"));
	assert(!parsed.todos[0].done && !strcmp(parsed.todos[0].title, "买药"));
	assert(parsed.todos[1].done && !strcmp(parsed.todos[1].title, "读书"));
	assert(text_format_export(text, 10, &st) == 0);
	const char *bad = "EVENT 2026-02-30 ONCE 考试\n";
	assert(!text_format_parse(bad, strlen(bad), &parsed));
	const char *bad2 = "UNKNOWN line\n";
	assert(!text_format_parse(bad2, strlen(bad2), &parsed));
	const char *minimal = "LIGHT 5\r\nTODO 1 买药\r\n";
	assert(text_format_parse(minimal, strlen(minimal), &parsed));
	assert(parsed.settings.brightness == 5 && parsed.todos[0].done);
	assert(parsed.settings.reminder_enabled == 0);
}

static void test_codec(void)
{
	struct app_state st;
	memset(&st, 0, sizeof(st));
	st.settings = (struct settings){.brightness = 6,
					.idle_seconds = 120,
					.reminder_enabled = 1,
					.reminder_hour = 7,
					.reminder_minute = 45};
	struct event *e = &st.agenda.items[0];
	e->year = 2026;
	e->month = 12;
	e->day = 20;
	e->repeat = LUNAR;
	strcpy(e->title, "生日");
	struct alarm *a = &st.alarms[0];
	a->hour = 7;
	a->minute = 30;
	a->mask = 0x7f;
	a->enabled = 1;
	strcpy(a->title, "起床");
	st.todos[0] = (struct todo){.done = 1, .title = "买药"};

	uint8_t buf[STATE_RECORD_MAX];
	size_t n = state_encode(buf, sizeof(buf), 42, &st);
	assert(n > 0 && n <= STATE_RECORD_MAX);
	assert(state_encode(buf, n - 1, 42, &st) == 0);
	struct app_state out;
	uint32_t seq = 0;
	assert(state_decode(buf, n, &out, &seq));
	assert(seq == 42);
	assert(out.settings.brightness == 6 && out.settings.idle_seconds == 120);
	assert(out.settings.reminder_enabled == 1 && out.settings.reminder_hour == 7 &&
	       out.settings.reminder_minute == 45);
	assert(out.todos[0].done == 1 && !strcmp(out.todos[0].title, "买药"));
	assert(out.agenda.items[0].year == 2026 && out.agenda.items[0].repeat == LUNAR);
	assert(!strcmp(out.agenda.items[0].title, "生日"));
	assert(out.alarms[0].hour == 7 && out.alarms[0].minute == 30);
	assert(!strcmp(out.alarms[0].title, "起床"));
	assert(state_decode(buf, sizeof(buf), &out, &seq));

	buf[n / 2] ^= 1;
	assert(!state_decode(buf, n, &out, &seq));
	buf[n / 2] ^= 1;
	assert(!state_decode(buf, n - 1, &out, &seq));
	buf[4] = 3;
	assert(!state_decode(buf, n, &out, &seq));
	buf[4] = 2;
	buf[15] = 0; /* invalid brightness */
	assert(!state_decode(buf, n, &out, &seq));

	assert(parse("LIGHT LEVEL 4").action == CMD_LIGHT_LEVEL &&
	       parse("LIGHT LEVEL 4").value == 4);
	assert(parse("LIGHT LEVEL 0").action == CMD_INVALID);
	assert(parse("LIGHT LEVEL 11").action == CMD_INVALID);
	assert(parse("LIGHT TIMEOUT 0").action == CMD_LIGHT_TIMEOUT);
	assert(parse("LIGHT TIMEOUT 3600").value == 3600);
	assert(parse("LIGHT TIMEOUT 3601").action == CMD_INVALID);
	assert(parse("SETTINGS").action == CMD_SETTINGS);
	assert(parse("PROTO").action == CMD_PROTO);
}

int main(void)
{
	test_calendar();
	test_events();
	test_alarms();
	test_todos();
	test_text_format();
	test_codec();
	puts("State, agenda, alarm and calendar tests passed");
	return 0;
}
