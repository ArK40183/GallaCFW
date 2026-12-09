/*
 * galla-gamemenu: the in-game menu button.
 *
 * While RetroArch runs, a quick tap of the pad's Menu button (BTN_MODE) opens RetroArch's own menu (RGUI), a real live
 * menu rather than a picture: Resume / Restart / Quit, drawn in the launcher's colors. Tapping Menu again closes it.
 * Holding Menu together with another button is untouched: those are RetroArch's hotkeys (Menu+Start exit, ...).
 *
 * What lives where:
 *   - the menu      RetroArch's RGUI. galla-session trims its Quick Menu to Resume / Restart / Close Content
 *                   (quit_on_close_content makes Close Content end the game, so galla-session returns to the launcher)
 *                   and loads the launcher's colors (ROMS:/galla/rgui-theme.cfg, written by galla-ui for every color
 *                   scheme, Crimson included), so the menu follows Settings > Customisation.
 *   - this daemon   only turns the Menu tap into MENU_TOGGLE on RetroArch's command FIFO /run/galla/ra.cmd (the one
 *                   galla-volkeys also uses). It keeps no menu state: RetroArch itself knows if its menu is open, so
 *                   the toggle can never get out of step with it (Resume from inside the menu, Menu+Select, ...).
 *                   RetroArch pauses the game while its menu is up.
 * The pad is read from evdev without grabbing it, so the launcher, RetroArch and this all see the same events.
 *
 * Off-device test: tests/gamemenu-test.sh (builds this file with -DGAMEMENU_TEST and a fake RetroArch).
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define FIFO      "/run/galla/ra.cmd"
#define RA_LOG    "/run/galla/retroarch.log"
#define MAXPADS   4
#define CMD_GAP   40000   /* us. RetroArch merges commands that land in the same frame, so space them out */

static struct {
	int pid;         /* the RetroArch this state belongs to (0 = no game) */
	int menu_down;   /* Menu button currently held */
	int chord;       /* another button was pressed while Menu was held */
} g;

/* ---- I/O with RetroArch (replaced in the off-device test) ---- */
#ifndef GAMEMENU_TEST
static int ra_pid(void)
{
	DIR *d = opendir("/proc");
	struct dirent *e;
	int pid = 0;

	if (!d) return 0;
	while ((e = readdir(d))) {
		char path[300], comm[32] = "";
		FILE *f;
		if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof(path), "/proc/%s/comm", e->d_name);
		if ((f = fopen(path, "r"))) {
			if (!fgets(comm, sizeof(comm), f)) comm[0] = 0;
			fclose(f);
		}
		if (!strncmp(comm, "retroarch", 9)) { pid = atoi(e->d_name); break; }
	}
	closedir(d);
	return pid;
}

/* Video (and with it the overlay) is up once the log shows the renderer: galla-session uses the same marker. */
static int ra_ready(int pid)
{
	static int ready_pid;
	char line[512];
	FILE *f;
	int ok = 0;

	if (ready_pid == pid) return 1;
	if (!(f = fopen(RA_LOG, "r"))) return 0;
	while (!ok && fgets(line, sizeof(line), f)) ok = strstr(line, "Renderer:") != NULL;
	fclose(f);
	if (ok) ready_pid = pid;
	return ok;
}

static int ra_send(const char *cmd)
{
	int fd = open(FIFO, O_WRONLY | O_NONBLOCK);
	ssize_t n;

	if (fd < 0) return -1;
	n = write(fd, cmd, strlen(cmd));
	close(fd);
	usleep(CMD_GAP);
	return n < 0 ? -1 : 0;
}
#else
/* the test supplies these after including this file */
static int ra_pid(void);
static int ra_ready(int pid);
static int ra_send(const char *cmd);
#endif

/* ---- state ---- */

/* A new RetroArch process starts with its menu closed, whatever we saw before. */
static int game_sync(void)
{
	int pid = ra_pid();

	if (pid != g.pid) {
		g.pid = pid;
		g.menu_down = g.chord = 0;
	}
	return pid && ra_ready(pid);
}

/* A key event from the pad. value: 1 press, 0 release. */
static void on_key(int code, int value)
{
	if (value == 2 || !game_sync()) {
		if (!g.pid) g.menu_down = g.chord = 0;
		return;
	}

	if (code == BTN_MODE) {
		if (value) { g.menu_down = 1; g.chord = 0; }
		else if (g.menu_down) {
			g.menu_down = 0;
			if (!g.chord) ra_send("MENU_TOGGLE\n");   /* a lone tap: open the menu, or close it if it is open */
		}
		return;
	}

	if (value && g.menu_down) g.chord = 1;       /* RetroArch hotkey: Menu + button, not ours */
}

#ifndef GAMEMENU_TEST
/* ---- pad discovery ---- */

static int is_pad(int fd)
{
	unsigned char keys[KEY_MAX / 8 + 1] = { 0 };

	if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0) return 0;
#define HAS(k) (keys[(k) / 8] & (1 << ((k) % 8)))
	return HAS(BTN_MODE) && HAS(BTN_EAST) && HAS(BTN_SOUTH) && HAS(BTN_DPAD_UP) && HAS(BTN_DPAD_DOWN);
#undef HAS
}

static int scan_pads(struct pollfd *p, int count)
{
	for (int n = 0; n < 32 && count < MAXPADS; n++) {
		char path[32], name[64] = "";
		int fd;

		snprintf(path, sizeof(path), "/dev/input/event%d", n);
		if ((fd = open(path, O_RDONLY | O_NONBLOCK)) < 0) continue;
		if (!is_pad(fd)) { close(fd); continue; }
		ioctl(fd, EVIOCGNAME(sizeof(name)), name);
		fprintf(stderr, "pad on %s (%s)\n", path, name);
		p[count].fd = fd;
		p[count].events = POLLIN;
		count++;
	}
	return count;
}

int main(void)
{
	struct pollfd p[MAXPADS];
	int count = 0;

	signal(SIGPIPE, SIG_IGN);
	setvbuf(stderr, NULL, _IOLBF, 0);

	for (;;) {
		if (count == 0) {
			count = scan_pads(p, 0);
			if (!count) { sleep(1); continue; }   /* the serial pad appears once its UART delivers a valid frame */
			g.menu_down = g.chord = 0;
		}

		if (poll(p, count, 500) < 0) continue;
		game_sync();   /* notices a game ending */

		for (int i = 0; i < count; i++) {
			struct input_event ev[16];
			ssize_t n;

			if (p[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
				close(p[i].fd);
				p[i] = p[--count];
				i--;
				continue;
			}
			if (!(p[i].revents & POLLIN)) continue;
			n = read(p[i].fd, ev, sizeof(ev));
			if (n < 0) continue;
			for (int k = 0; k < (int)(n / sizeof(ev[0])); k++)
				if (ev[k].type == EV_KEY) on_key(ev[k].code, ev[k].value);
		}
	}
}
#endif
