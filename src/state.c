#include "state.h"
#include "state_codec.h"
#include "storage.h"
#include "text_format.h"
#include <errno.h>
#include <ff.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/fs/fs.h>

#define SECTOR_SIZE 4096
#define SD_MOUNT "/SD:"
#define SD_FILE "/SD:/CALENDAR.DAT"
#define SD_TEXT_FILE "/SD:/CALENDAR.TXT"
#define SD_TEXT_MAX 4096

bool agenda_writable;
static uint8_t active_slot;
static uint32_t sequence;
static uint32_t slot_offset[2];
static FATFS fatfs;

static struct app_state snapshot(void)
{
	struct app_state st;
	memset(&st, 0, sizeof(st));
	st.agenda = agenda;
	memcpy(st.alarms, alarms, sizeof(st.alarms));
	memcpy(st.todos, todos, sizeof(st.todos));
	st.settings = settings;
	return st;
}

static void apply(const struct app_state *st)
{
	agenda = st->agenda;
	memcpy(alarms, st->alarms, sizeof(alarms));
	memcpy(todos, st->todos, sizeof(todos));
	settings = st->settings;
}

static bool write_state(const struct app_state *st)
{
	if (!agenda_writable) {
		return false;
	}
	uint8_t record[STATE_RECORD_MAX], verify[STATE_RECORD_MAX];
	uint32_t next = sequence + 1;
	size_t len = state_encode(record, sizeof(record), next, st);
	uint8_t target = 1 - active_slot;
	uint32_t offset = slot_offset[target];
	if (!len || !ext_flash_erase_sector(offset) ||
	    !ext_flash_program(offset, record, len) ||
	    !ext_flash_read(offset, verify, len) || memcmp(record, verify, len)) {
		return false;
	}
	struct app_state check;
	uint32_t check_seq;
	if (!state_decode(verify, len, &check, &check_seq) || check_seq != next) {
		return false;
	}
	active_slot = target;
	sequence = next;
	return true;
}

bool state_init(void)
{
	memset(&agenda, 0, sizeof(agenda));
	memset(alarms, 0, sizeof(alarms));
	memset(todos, 0, sizeof(todos));
	settings.brightness = BRIGHTNESS_MAX;
	settings.idle_seconds = 0;
	settings.reminder_enabled = 0;
	settings.reminder_hour = 9;
	settings.reminder_minute = 0;
	active_slot = 0;
	sequence = 0;
	agenda_writable = false;
	if (!ext_flash_init()) {
		return false;
	}
	uint32_t size = ext_flash_size();
	if (size < 2 * SECTOR_SIZE) {
		return false;
	}
	slot_offset[0] = size - 2 * SECTOR_SIZE;
	slot_offset[1] = size - SECTOR_SIZE;
	uint8_t buffer[STATE_RECORD_MAX];
	struct app_state best;
	bool found = false;
	uint32_t best_seq = 0;
	for (int i = 0; i < 2; i++) {
		struct app_state candidate;
		uint32_t candidate_seq;
		if (!ext_flash_read(slot_offset[i], buffer, sizeof(buffer)) ||
		    !state_decode(buffer, sizeof(buffer), &candidate, &candidate_seq)) {
			continue;
		}
		if (!found || candidate_seq > best_seq) {
			best = candidate;
			best_seq = candidate_seq;
			active_slot = i;
			found = true;
		}
	}
	if (found) {
		apply(&best);
		sequence = best_seq;
	}
	agenda_writable = true;
	return found;
}

bool state_save_agenda(const struct agenda *a)
{
	struct app_state st = snapshot();
	st.agenda = *a;
	return write_state(&st);
}

bool state_save_alarms(const struct alarm *a)
{
	struct app_state st = snapshot();
	memcpy(st.alarms, a, sizeof(st.alarms));
	return write_state(&st);
}

bool state_save_settings(const struct settings *s)
{
	struct app_state st = snapshot();
	st.settings = *s;
	return write_state(&st);
}

bool state_save_todos(const struct todo *t)
{
	struct app_state st = snapshot();
	memcpy(st.todos, t, sizeof(st.todos));
	return write_state(&st);
}

static bool sd_mount(struct fs_mount_t *mnt)
{
	memset(&fatfs, 0, sizeof(fatfs));
	*mnt = (struct fs_mount_t){
		.type = FS_FATFS,
		.mnt_point = SD_MOUNT,
		.fs_data = &fatfs,
		.flags = FS_MOUNT_FLAG_USE_DISK_ACCESS | FS_MOUNT_FLAG_NO_FORMAT,
	};
	return fs_mount(mnt) == 0;
}

bool state_backup_sd(char *buf, size_t size)
{
	struct fs_mount_t mnt;
	if (!sd_mount(&mnt)) {
		snprintf(buf, size, "ERR SD MOUNT");
		return false;
	}
	struct fs_file_t file;
	fs_file_t_init(&file);
	struct app_state st = snapshot();
	uint8_t record[STATE_RECORD_MAX];
	size_t len = state_encode(record, sizeof(record), sequence ? sequence : 1, &st);
	int rc = fs_open(&file, SD_FILE, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);
	if (!rc) {
		ssize_t written = fs_write(&file, record, len);
		if (written != (ssize_t)len) {
			rc = -EIO;
		}
		int close_rc = fs_close(&file);
		if (!rc) {
			rc = close_rc;
		}
	}
	int unmount_rc = fs_unmount(&mnt);
	if (rc) {
		snprintf(buf, size, "ERR SD WRITE %d", rc);
		return false;
	}
	if (unmount_rc) {
		snprintf(buf, size, "ERR SD MOUNT %d", unmount_rc);
		return false;
	}
	snprintf(buf, size, "OK SD BACKUP %u", (unsigned)len);
	return true;
}

bool state_restore_sd(char *buf, size_t size)
{
	struct fs_mount_t mnt;
	if (!sd_mount(&mnt)) {
		snprintf(buf, size, "ERR SD MOUNT");
		return false;
	}
	struct fs_file_t file;
	fs_file_t_init(&file);
	struct fs_dirent stat;
	uint8_t record[STATE_RECORD_MAX];
	size_t len = 0;
	int rc = fs_stat(SD_FILE, &stat);
	if (!rc && (!stat.size || stat.size > sizeof(record))) {
		rc = -EINVAL;
	}
	if (!rc) {
		rc = fs_open(&file, SD_FILE, FS_O_READ);
	}
	if (!rc) {
		ssize_t got = fs_read(&file, record, stat.size);
		int close_rc = fs_close(&file);
		if (got != (ssize_t)stat.size) {
			rc = -EIO;
		} else if (close_rc) {
			rc = close_rc;
		} else {
			len = (size_t)got;
		}
	}
	int unmount_rc = fs_unmount(&mnt);
	if (rc) {
		snprintf(buf, size, "ERR SD READ %d", rc);
		return false;
	}
	if (unmount_rc) {
		snprintf(buf, size, "ERR SD MOUNT %d", unmount_rc);
		return false;
	}
	struct app_state restored;
	uint32_t restored_seq;
	if (!state_decode(record, len, &restored, &restored_seq)) {
		snprintf(buf, size, "ERR SD FORMAT");
		return false;
	}
	if (!write_state(&restored)) {
		snprintf(buf, size, "ERR STORAGE");
		return false;
	}
	apply(&restored);
	int events = 0, alarm_count = 0, todo_total = 0;
	for (int i = 0; i < EVENT_COUNT; i++) {
		events += agenda.items[i].year != 0;
	}
	for (int i = 0; i < ALARM_COUNT; i++) {
		alarm_count += !alarm_empty(&alarms[i]);
	}
	for (int i = 0; i < TODO_COUNT; i++) {
		todo_total += !todo_empty(&todos[i]);
	}
	snprintf(buf, size, "OK SD RESTORE EVENTS %d ALARMS %d TODOS %d", events, alarm_count,
		 todo_total);
	return true;
}

bool state_export_text(char *buf, size_t size)
{
	struct app_state st = snapshot();
	static char text[SD_TEXT_MAX];
	size_t len = text_format_export(text, sizeof(text), &st);
	if (!len) {
		snprintf(buf, size, "ERR SD FORMAT");
		return false;
	}
	struct fs_mount_t mnt;
	if (!sd_mount(&mnt)) {
		snprintf(buf, size, "ERR SD MOUNT");
		return false;
	}
	struct fs_file_t file;
	fs_file_t_init(&file);
	int rc = fs_open(&file, SD_TEXT_FILE, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);
	if (!rc) {
		ssize_t written = fs_write(&file, text, len);
		if (written != (ssize_t)len) {
			rc = -EIO;
		}
		int close_rc = fs_close(&file);
		if (!rc) {
			rc = close_rc;
		}
	}
	int unmount_rc = fs_unmount(&mnt);
	if (rc) {
		snprintf(buf, size, "ERR SD WRITE %d", rc);
		return false;
	}
	if (unmount_rc) {
		snprintf(buf, size, "ERR SD MOUNT %d", unmount_rc);
		return false;
	}
	snprintf(buf, size, "OK SD EXPORT %u", (unsigned)len);
	return true;
}

bool state_import_text(char *buf, size_t size)
{
	struct fs_mount_t mnt;
	if (!sd_mount(&mnt)) {
		snprintf(buf, size, "ERR SD MOUNT");
		return false;
	}
	static char text[SD_TEXT_MAX];
	struct fs_file_t file;
	fs_file_t_init(&file);
	struct fs_dirent stat;
	size_t len = 0;
	int rc = fs_stat(SD_TEXT_FILE, &stat);
	if (!rc && (!stat.size || stat.size >= sizeof(text))) {
		rc = -EINVAL;
	}
	if (!rc) {
		rc = fs_open(&file, SD_TEXT_FILE, FS_O_READ);
	}
	if (!rc) {
		ssize_t got = fs_read(&file, text, stat.size);
		int close_rc = fs_close(&file);
		if (got != (ssize_t)stat.size) {
			rc = -EIO;
		} else if (close_rc) {
			rc = close_rc;
		} else {
			len = (size_t)got;
		}
	}
	int unmount_rc = fs_unmount(&mnt);
	if (rc) {
		snprintf(buf, size, "ERR SD READ %d", rc);
		return false;
	}
	if (unmount_rc) {
		snprintf(buf, size, "ERR SD MOUNT %d", unmount_rc);
		return false;
	}
	struct app_state imported;
	if (!text_format_parse(text, len, &imported)) {
		snprintf(buf, size, "ERR SD FORMAT");
		return false;
	}
	if (!write_state(&imported)) {
		snprintf(buf, size, "ERR STORAGE");
		return false;
	}
	apply(&imported);
	int events = 0, alarm_count = 0, todo_total = 0;
	for (int i = 0; i < EVENT_COUNT; i++) {
		events += agenda.items[i].year != 0;
	}
	for (int i = 0; i < ALARM_COUNT; i++) {
		alarm_count += !alarm_empty(&alarms[i]);
	}
	for (int i = 0; i < TODO_COUNT; i++) {
		todo_total += !todo_empty(&todos[i]);
	}
	snprintf(buf, size, "OK SD IMPORT EVENTS %d ALARMS %d TODOS %d", events, alarm_count,
		 todo_total);
	return true;
}
