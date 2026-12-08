/*
 * galla-gamemenu: the in-game side menu.
 *
 * While RetroArch runs, a quick tap of the pad's Menu button (BTN_MODE) pauses the game and slides a menu in from the
 * left edge of the screen: Resume / Restart / Quit. D-pad Up/Down moves, A (or Start) picks, B (or Menu again) resumes.
 * Holding Menu together with another button is untouched: those are RetroArch's hotkeys (Menu+Start exit, ...).
 *
 * How it works. RetroArch here is built without networking, so its only remote control is the command FIFO
 * /run/galla/ra.cmd that galla-session creates for every game (the same one galla-volkeys uses for the volume).
 *   - pause / resume   PAUSE_TOGGLE
 *   - restart          RESET
 *   - quit             QUIT (galla-session then goes back to the launcher)
 *   - the panel        a RetroArch image overlay (/usr/share/galla/gamemenu/gamemenu.cfg) made of four screens:
 *                      0 = nothing, 1..3 = the panel with Resume / Restart / Quit highlighted. The only overlay command
 *                      RetroArch offers is OVERLAY_NEXT (step to the next screen, wrapping), so this keeps track of
 *                      which screen is showing and steps forward as many times as needed.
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
#include <unistd.h>

#define FIFO      "/run/galla/ra.cmd"
#define RA_LOG    "/run/galla/retroarch.log"
#define MAXPADS   4
#define CMD_GAP   40000   /* us. RetroArch merges commands that land in the same frame, so space them out */
#define OVERLAYS  4       /* screens in gamemenu.cfg: 0 = hidden, 1 + item = that item highlighted */

enum { IT_RESUME, IT_RESTART, IT_QUIT, NITEMS };

static struct {
	int pid;         /* the RetroArch this state belongs to (0 = no game) */
	int open;        /* menu showing */
	int sel;         /* highlighted item */
	int shown;       /* overlay screen RetroArch is on (0..OVERLAYS-1) */
	int paused;      /* RetroArch is paused (by us or by the Menu+A hotkey) */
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

/* A new RetroArch process starts unpaused with the overlay on screen 0, whatever we thought before. */
static int game_sync(void)
{
	int pid = ra_pid();

	if (pid != g.pid) {
		g.pid = pid;
		g.open = g.sel = g.shown = g.paused = 0;
	}
	return pid && ra_ready(pid);
}

static int overlay_to(int screen)
{
	int steps = (screen - g.shown + OVERLAYS) % OVERLAYS;

	while (steps--) {
		if (ra_send("OVERLAY_NEXT\n")) return -1;
		g.shown = (g.shown + 1) % OVERLAYS;
	}
	return 0;
}

static int set_paused(int want)
{
	if (g.paused == want) return 0;
	if (ra_send("PAUSE_TOGGLE\n")) return -1;
	g.paused = want;
	return 0;
}

static void menu_open(void)
{
	if (set_paused(1)) return;
	g.sel = IT_RESUME;
	g.open = 1;
	overlay_to(1 + g.sel);
}

static void menu_close(void)
{
	overlay_to(0);
	set_paused(0);
	g.open = 0;
}

static void menu_move(int dir)
{
	int sel = g.sel + dir;

	if (sel < 0 || sel >= NITEMS) return;   /* no wrap: going past the ends would flash the empty screen */
	g.sel = sel;
	overlay_to(1 + g.sel);
}

static void menu_pick(void)
{
	switch (g.sel) {
	case IT_RESTART:
		ra_send("RESET\n");
		menu_close();
		break;
	case IT_QUIT:
		g.open = 0;
		ra_send("QUIT\n");
		break;
	default:
		menu_close();
	}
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
			if (!g.chord) { if (g.open) menu_close(); else menu_open(); }
		}
		return;
	}

	if (!value) return;

	if (g.menu_down) {                       /* RetroArch hotkey: Menu + button */
		g.chord = 1;
		if (code == BTN_EAST) {              /* Menu+A is RetroArch's own pause toggle: keep our idea of it right */
			g.paused = !g.paused;
			if (g.open) set_paused(1);       /* the menu is up, so the game stays paused behind it */
		}
		return;
	}

	if (!g.open) return;
	switch (code) {
	case BTN_DPAD_UP:   menu_move(-1); break;
	case BTN_DPAD_DOWN: menu_move(1); break;
	case BTN_EAST:
	case BTN_START:     menu_pick(); break;
	case BTN_SOUTH:     menu_close(); break;
	}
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
		game_sync();   /* also notices a game ending while the menu is up */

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
