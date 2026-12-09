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
 *   - the panel        a RetroArch image overlay (/run/galla/gamemenu/gamemenu.cfg) with 1 + NITEMS screens:
 *                      0 = nothing, 1.. = the panel with that item highlighted. The only overlay command RetroArch
 *                      offers is OVERLAY_NEXT (step to the next screen, wrapping), so this keeps track of which
 *                      screen is showing and steps forward as many times as needed.
 *
 * The panel is real UI, not shipped artwork: `galla-gamemenu --render <dir> [title]` draws it from the item table below
 * (panel, title, rows, selection bar, hint footer, using the launcher's pixel font) and writes the screens and the
 * overlay cfg. galla-session runs it before every game, so the menu follows the item table and shows the game's name.
 * Add an entry to ITEMS (and a case in menu_pick) and the panel, the screen count and the navigation follow.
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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#include "galla-pixel.h"   /* the launcher's font (copied next to this file by the package) */

#define FIFO      "/run/galla/ra.cmd"
#define RA_LOG    "/run/galla/retroarch.log"
#define MAXPADS   4
#define CMD_GAP   40000   /* us. RetroArch merges commands that land in the same frame, so space them out */
#define OVERLAY_DIR "/run/galla/gamemenu"

enum { IT_RESUME, IT_RESTART, IT_QUIT, NITEMS };
#define OVERLAYS  (1 + NITEMS)   /* screens in gamemenu.cfg: 0 = hidden, 1 + item = that item highlighted */

static const struct { const char *file, *label; } ITEMS[NITEMS] = {
	[IT_RESUME]  = { "resume",  "RESUME" },
	[IT_RESTART] = { "restart", "RESTART" },
	[IT_QUIT]    = { "quit",    "QUIT" },
};

static struct {
	int pid;         /* the RetroArch this state belongs to (0 = no game) */
	int open;        /* menu showing */
	int sel;         /* highlighted item */
	int shown;       /* overlay screen RetroArch is on (0..OVERLAYS-1) */
	int paused;      /* RetroArch is paused (by us or by the Menu+A hotkey) */
	int menu_down;   /* Menu button currently held */
	int chord;       /* another button was pressed while Menu was held */
} g;


/* ---- panel renderer ----
 * A 240x240 logical canvas (the launcher's), drawn with a few small widgets and written scaled up 3x (nearest) to the
 * Rotate's 720x720 screen, so RetroArch shows it 1:1 with no smoothing. */
#define LOGICAL 240
#define SCALE   3
#define PANEL_W 120

typedef struct { uint8_t r, g, b; } Rgb;
static const Rgb BLACK = { 8, 0, 3 }, WHITE = { 255, 244, 244 }, DIM = { 216, 168, 172 }, MUTE = { 150, 84, 92 },
	RED = { 232, 40, 52 }, REDM = { 150, 18, 32 }, REDD = { 74, 8, 18 };   /* the launcher's palette */

static uint8_t canvas[LOGICAL * LOGICAL * 4];

static void put(int x, int y, Rgb c, int a)
{
	uint8_t *p;
	if (x < 0 || y < 0 || x >= LOGICAL || y >= LOGICAL) return;
	p = canvas + (y * LOGICAL + x) * 4;
	p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = a;
}

static void w_rect(int x, int y, int w, int h, Rgb c, int a)
{
	for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, c, a);
}

static void w_text(int x, int y, const char *s, int sc, Rgb c)
{
	for (; *s; s++, x += PXF_ADV * sc) {
		int gi = (unsigned char)*s - 32;
		if (gi < 0 || gi >= GLYPH_STAR) gi = 0;
		for (int row = 0; row < PXF_H; row++)
			for (int bit = 0; bit < PXF_W; bit++)
				if (px_font[gi][row] & (1 << (PXF_W - 1 - bit))) w_rect(x + bit * sc, y + row * sc, sc, sc, c, 255);
	}
}

static void w_glyph(int x, int y, int gi, int sc, Rgb c)
{
	for (int row = 0; row < PXF_H; row++)
		for (int bit = 0; bit < PXF_W; bit++)
			if (px_font[gi][row] & (1 << (PXF_W - 1 - bit))) w_rect(x + bit * sc, y + row * sc, sc, sc, c, 255);
}

/* text clipped to max_w with a trailing "..." */
static void w_text_fit(int x, int y, const char *s, int sc, Rgb c, int max_w)
{
	char buf[64];
	int fit = max_w / (PXF_ADV * sc);

	if ((int)strlen(s) <= fit) { w_text(x, y, s, sc, c); return; }
	if (fit < 4) return;
	snprintf(buf, sizeof(buf), "%.*s...", fit - 3 < 60 ? fit - 3 : 60, s);
	w_text(x, y, buf, sc, c);
}

#define ROW_Y0  52
#define ROW_H   30

/* one list row; the selected one gets the accent bar and an arrow */
static void w_row(int i, const char *label, int selected)
{
	int y = ROW_Y0 + i * ROW_H;

	if (selected) {
		w_rect(4, y - 6, PANEL_W - 9, 26, RED, 255);
		w_rect(4, y + 18, PANEL_W - 9, 2, REDM, 255);
		w_glyph(9, y - 1, GLYPH_RIGHT, 2, WHITE);
		w_text(26, y, label, 2, WHITE);
	} else {
		w_text(26, y, label, 2, DIM);
	}
}

static void paint(int selected, const char *title)
{
	memset(canvas, 0, sizeof(canvas));
	w_rect(0, 0, LOGICAL, LOGICAL, BLACK, 110);          /* dim the paused game */
	w_rect(0, 0, PANEL_W, LOGICAL, BLACK, 238);          /* panel */
	w_rect(PANEL_W - 2, 0, 1, LOGICAL, RED, 255);        /* accent edge */
	w_rect(PANEL_W - 1, 0, 1, LOGICAL, REDD, 255);
	w_text(10, 10, "PAUSED", 2, WHITE);
	if (title && *title) w_text_fit(10, 28, title, 1, MUTE, PANEL_W - 22);
	w_rect(10, 40, PANEL_W - 22, 2, RED, 255);
	for (int i = 0; i < NITEMS; i++) w_row(i, ITEMS[i].label, i == selected);
	w_text(10, 200, "UP/DOWN MOVE", 1, MUTE);
	w_text(10, 212, "A SELECT", 1, MUTE);
	w_text(10, 224, "B RESUME", 1, MUTE);
}

/* ---- PNG output (RGBA8, zlib) ---- */
static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static int png_chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len)
{
	uint8_t hdr[8], crc[4];
	uLong c;

	be32(hdr, len); memcpy(hdr + 4, type, 4);
	c = crc32(0, (const Bytef *)type, 4);
	if (len) c = crc32(c, data, len);
	be32(crc, (uint32_t)c);
	return fwrite(hdr, 1, 8, f) == 8 && (!len || fwrite(data, 1, len, f) == len) && fwrite(crc, 1, 4, f) == 4;
}

static int write_png(const char *path, const uint8_t *rgba, int w, int h)
{
	static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
	size_t stride = (size_t)w * 4, raw_len = (size_t)h * (stride + 1);
	uLongf zlen = compressBound(raw_len);
	uint8_t *raw = malloc(raw_len), *z = malloc(zlen), ihdr[13] = { 0 };
	FILE *f = NULL;
	int ok = 0;

	if (!raw || !z) goto out;
	for (int y = 0; y < h; y++) { raw[y * (stride + 1)] = 0; memcpy(raw + y * (stride + 1) + 1, rgba + y * stride, stride); }
	if (compress2(z, &zlen, raw, raw_len, 6) != Z_OK) goto out;
	be32(ihdr, w); be32(ihdr + 4, h); ihdr[8] = 8; ihdr[9] = 6;
	if (!(f = fopen(path, "wb"))) goto out;
	ok = fwrite(sig, 1, 8, f) == 8 && png_chunk(f, "IHDR", ihdr, 13) && png_chunk(f, "IDAT", z, (uint32_t)zlen) &&
	     png_chunk(f, "IEND", NULL, 0);
	if (fclose(f)) ok = 0;
out:
	free(raw); free(z);
	return ok;
}

static int write_screen(const char *dir, const char *name, int selected, const char *title)
{
	static uint8_t big[LOGICAL * SCALE * LOGICAL * SCALE * 4];
	char path[300];

	paint(selected, title);
	for (int y = 0; y < LOGICAL * SCALE; y++)
		for (int x = 0; x < LOGICAL * SCALE; x++)
			memcpy(big + (y * LOGICAL * SCALE + x) * 4, canvas + ((y / SCALE) * LOGICAL + x / SCALE) * 4, 4);
	snprintf(path, sizeof(path), "%s/%s.png", dir, name);
	return write_png(path, big, LOGICAL * SCALE, LOGICAL * SCALE);
}

/* Draws every screen into dir and writes gamemenu.cfg last, so its presence means the set is complete. */
static int render_overlay(const char *dir, const char *title)
{
	static const uint8_t blank[16 * 16 * 4];
	char path[300], tmp[320];
	FILE *f;

	mkdir(dir, 0755);
	snprintf(path, sizeof(path), "%s/gamemenu.cfg", dir);
	unlink(path);
	snprintf(tmp, sizeof(tmp), "%s/hidden.png", dir);
	if (!write_png(tmp, blank, 16, 16)) return -1;
	for (int i = 0; i < NITEMS; i++)
		if (!write_screen(dir, ITEMS[i].file, i, title)) return -1;

	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	if (!(f = fopen(tmp, "w"))) return -1;
	fprintf(f, "overlays = %d\n\n", OVERLAYS);
	for (int i = 0; i < OVERLAYS; i++) {
		const char *n = i ? ITEMS[i - 1].file : "hidden";
		fprintf(f, "overlay%d_overlay = \"%s.png\"\noverlay%d_name = \"%s\"\noverlay%d_full_screen = true\noverlay%d_descs = 0\n\n",
			i, n, i, n, i, i);
	}
	if (fclose(f)) return -1;
	return rename(tmp, path);
}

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

/* The panel exists only if galla-session managed to render it for this game; without it, opening the menu would just
 * freeze the game behind nothing. */
static int overlay_ready(void) { return access(OVERLAY_DIR "/gamemenu.cfg", R_OK) == 0; }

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
static int overlay_ready(void);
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
	if (!overlay_ready() || set_paused(1)) return;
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

int main(int argc, char **argv)
{
	struct pollfd p[MAXPADS];
	int count = 0;

	if (argc >= 3 && !strcmp(argv[1], "--render")) {
		if (render_overlay(argv[2], argc > 3 ? argv[3] : NULL)) { perror("render"); return 1; }
		return 0;
	}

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
