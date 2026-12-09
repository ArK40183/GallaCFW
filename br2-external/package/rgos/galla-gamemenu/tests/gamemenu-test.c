/* Off-device test for galla-gamemenu's state machine: includes the daemon with fake RetroArch I/O and replays pad
 * events, checking the commands RetroArch would receive. Run via tests/gamemenu-test.sh. */
#define GAMEMENU_TEST
#include "../src/galla-gamemenu.c"

static int fake_pid = 1000, fake_ready = 1, fail_send;
static char sent[4096];

static int ra_pid(void) { return fake_pid; }
static int ra_ready(int pid) { (void)pid; return fake_ready; }
static int overlay_ok = 1;
static int overlay_ready(void) { return overlay_ok; }
static int ra_send(const char *c)
{
	if (fail_send) return -1;
	strcat(sent, c);
	return 0;
}

static int failures;
static void expect(const char *what, const char *want)
{
	char a[4096], b[4096];
	char *p;
	/* newlines -> spaces so a failure prints on one line */
	snprintf(a, sizeof(a), "%s", sent); snprintf(b, sizeof(b), "%s", want);
	for (p = a; *p; p++) if (*p == '\n') *p = ' ';
	if (strcmp(a, want ? b : "")) { printf("FAIL %s\n   got:  [%s]\n   want: [%s]\n", what, a, want); failures++; }
	sent[0] = 0;
}
static void tap(int code) { on_key(code, 1); on_key(code, 0); }

int main(void)
{
	/* Menu tap: pause, then advance to screen 3 (Resume; screens are ordered Quit/Restart/Resume). */
	tap(BTN_MODE);
	expect("open", "PAUSE_TOGGLE OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	if (!g.open || g.sel != IT_RESUME || g.shown != 3 || !g.paused) { puts("FAIL open state"); failures++; }

	tap(BTN_DPAD_DOWN);  expect("down to restart", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	tap(BTN_DPAD_DOWN);  expect("down to quit", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	tap(BTN_DPAD_DOWN);  expect("down at the end does nothing", "");
	tap(BTN_DPAD_UP);    expect("up to restart: one step, no hidden-screen flash", "OVERLAY_NEXT ");
	tap(BTN_DPAD_UP);    expect("up to resume: one step", "OVERLAY_NEXT ");
	tap(BTN_DPAD_UP);    expect("up at the top does nothing", "");

	tap(BTN_SOUTH);      expect("B resumes: slide menu left, hide overlay, unpause", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT PAUSE_TOGGLE ");
	if (g.open || g.paused || g.shown != 0) { puts("FAIL closed state"); failures++; }

	/* open, Resume via A */
	tap(BTN_MODE); sent[0] = 0;
	tap(BTN_EAST);       expect("A on Resume", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT PAUSE_TOGGLE ");

	/* Restart: RESET then close */
	tap(BTN_MODE); tap(BTN_DPAD_DOWN); sent[0] = 0;
	tap(BTN_START);      expect("Start on Restart", "RESET OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT PAUSE_TOGGLE ");

	/* Quit */
	tap(BTN_MODE); tap(BTN_DPAD_DOWN); tap(BTN_DPAD_DOWN); sent[0] = 0;
	tap(BTN_EAST);       expect("A on Quit", "QUIT ");

	/* RetroArch gone, new one started: state resets */
	fake_pid = 2000;
	tap(BTN_MODE);       expect("fresh game opens normally", "PAUSE_TOGGLE OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	fake_pid = 3000;
	if (g.open) { /* state belongs to pid 2000 until the next event */ }
	tap(BTN_DPAD_DOWN);  expect("menu state dropped with the old game", "");
	if (g.open || g.paused || g.shown) { puts("FAIL reset on new pid"); failures++; }

	/* Menu is a hotkey modifier: Menu+Start must not open the menu */
	on_key(BTN_MODE, 1); on_key(BTN_START, 1); on_key(BTN_START, 0); on_key(BTN_MODE, 0);
	expect("Menu+Start is a hotkey", "");
	if (g.open) { puts("FAIL chord opened menu"); failures++; }

	/* Menu+A pauses in RetroArch itself; the next Menu tap must then not toggle pause a second time */
	on_key(BTN_MODE, 1); on_key(BTN_EAST, 1); on_key(BTN_EAST, 0); on_key(BTN_MODE, 0);
	expect("Menu+A passes through", "");
	tap(BTN_MODE);       expect("open while already paused: only the overlay", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	tap(BTN_MODE);       expect("Menu again resumes", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT PAUSE_TOGGLE ");

	/* Menu+A while our menu is up must keep the game paused behind it */
	tap(BTN_MODE); sent[0] = 0;
	on_key(BTN_MODE, 1); on_key(BTN_EAST, 1); on_key(BTN_EAST, 0); on_key(BTN_MODE, 0);
	expect("Menu+A with menu open re-pauses", "PAUSE_TOGGLE ");
	if (!g.paused || !g.open) { puts("FAIL menu+A with menu open"); failures++; }
	tap(BTN_SOUTH); sent[0] = 0;

	/* D-pad and A do nothing while the menu is closed */
	tap(BTN_DPAD_DOWN); tap(BTN_EAST); tap(BTN_SOUTH);
	expect("buttons ignored with menu closed", "");

	/* Not ready (video not up): ignored; failed FIFO write leaves state alone */
	fake_ready = 0; tap(BTN_MODE); expect("ignored while RetroArch loads", ""); fake_ready = 1;
	fail_send = 1; tap(BTN_MODE); fail_send = 0;
	if (g.open || g.paused) { puts("FAIL failed write changed state"); failures++; }
	expect("nothing sent", "");

	/* No game at all */
	fake_pid = 0; tap(BTN_MODE); expect("no game running", "");

	/* no rendered panel: the menu must not open (and so must not pause the game) */
	overlay_ok = 0; tap(BTN_MODE); expect("no overlay, no menu", ""); overlay_ok = 1;
	if (g.open || g.paused) { puts("FAIL opened without overlay"); failures++; }

	/* renderer: every screen plus a cfg whose count matches the navigation */
	{
		char dir[] = "/tmp/gamemenu-test-XXXXXX", path[300], line[200];
		FILE *f;
		int n = 0;
		if (!mkdtemp(dir) || render_overlay(dir, "A VERY LONG GAME TITLE THAT MUST BE CLIPPED")) { puts("FAIL render"); failures++; }
		else {
			snprintf(path, sizeof(path), "%s/gamemenu.cfg", dir);
			if ((f = fopen(path, "r"))) { if (fgets(line, sizeof(line), f)) sscanf(line, "overlays = %d", &n); fclose(f); }
			if (n != OVERLAYS) { printf("FAIL cfg overlays = %d, want %d\n", n, OVERLAYS); failures++; }
			for (int i = 0; i < NITEMS; i++) {
				snprintf(path, sizeof(path), "%s/%s.png", dir, ITEMS[i].file);
				if (access(path, R_OK)) { printf("FAIL missing %s\n", path); failures++; }
			}
			for (int i = 1; i <= EXIT_FRAMES; i++) {
				snprintf(path, sizeof(path), "%s/exit%d.png", dir, i);
				if (access(path, R_OK)) { printf("FAIL missing slide frame %s\n", path); failures++; }
			}
			if (getenv("GAMEMENU_KEEP")) printf("rendered into %s\n", dir);
		}
	}

	puts(failures ? "gamemenu test: FAIL" : "gamemenu test: PASS");
	return failures != 0;
}
