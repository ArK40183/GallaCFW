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
	/* A D-pad direction already held during gameplay must not auto-scroll the menu
	 * when its repeat events arrive after the Menu button opens it. */
	on_key(BTN_DPAD_DOWN, 1);
	tap(BTN_MODE);
	expect("open while down is held", "PAUSE_TOGGLE OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	on_key(BTN_DPAD_DOWN, 2);
	expect("held gameplay direction does not auto-scroll on open", "");
	if (!g.open || g.sel != IT_RESUME || g.shown != 3 || !g.paused) { puts("FAIL held direction changed initial selection"); failures++; }
	on_key(BTN_DPAD_DOWN, 0);

	tap(BTN_DPAD_DOWN);  expect("fresh down press navigates after release", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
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

	/* A, Start and B act on RELEASE, so the game never sees the press that resumed it */
	tap(BTN_MODE); sent[0] = 0;
	on_key(BTN_SOUTH, 1);
	expect("B press alone does nothing yet", "");
	if (!g.open || !g.paused) { puts("FAIL B acted on press"); failures++; }
	on_key(BTN_SOUTH, 0);
	expect("B release resumes", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT PAUSE_TOGGLE ");
	tap(BTN_MODE); sent[0] = 0;
	on_key(BTN_EAST, 0);
	expect("a button already held when the menu opened does nothing on release", "");
	if (!g.open) { puts("FAIL stale release closed the menu"); failures++; }
	on_key(BTN_START, 1); on_key(BTN_MODE, 1); on_key(BTN_MODE, 0);   /* Menu tap closes while Start is armed */
	sent[0] = 0;
	on_key(BTN_START, 0);
	expect("armed key is dropped when the menu closes another way", "");

	/* Every D-pad direction is navigation-only: neither its press nor release
	 * may trigger the B/close action, even if a button action was armed earlier. */
	tap(BTN_MODE); sent[0] = 0;
	on_key(BTN_DPAD_DOWN, 1); sent[0] = 0;
	on_key(BTN_DPAD_DOWN, 0);
	expect("D-pad down release cannot close the menu", "");
	on_key(BTN_DPAD_UP, 1); sent[0] = 0;
	on_key(BTN_DPAD_UP, 0);
	expect("D-pad up release cannot close the menu", "");
	on_key(BTN_DPAD_LEFT, 1); on_key(BTN_DPAD_LEFT, 0);
	on_key(BTN_DPAD_RIGHT, 1); on_key(BTN_DPAD_RIGHT, 0);
	expect("D-pad left/right cannot close the menu", "");
	if (!g.open || !g.paused) { puts("FAIL D-pad dismissed menu"); failures++; }
	tap(BTN_SOUTH); sent[0] = 0;

	/* holding the D-pad scrolls (no wrap); other held keys do not repeat */
	tap(BTN_MODE); sent[0] = 0;
	on_key(BTN_DPAD_DOWN, 1); sent[0] = 0;
	on_key(BTN_DPAD_DOWN, 2);  expect("repeat moves down", "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	on_key(BTN_DPAD_DOWN, 2);  expect("repeat stops at the end", "");
	on_key(BTN_EAST, 2);       expect("A does not repeat", "");
	on_key(BTN_DPAD_DOWN, 0);
	tap(BTN_MODE); sent[0] = 0;

	/* titles: file-name tags are dropped, UTF-8 is decoded */
	{
		char t[64];
		clean_title("Super Mario Land (World) [!]", t, sizeof(t));
		if (strcmp(t, "Super Mario Land")) { printf("FAIL clean_title: [%s]\n", t); failures++; }
		clean_title("Tetris_Attack_(USA)", t, sizeof(t));
		if (strcmp(t, "Tetris Attack")) { printf("FAIL clean_title underscores: [%s]\n", t); failures++; }
		clean_title("(Hack)", t, sizeof(t));
		if (strcmp(t, "(Hack)")) { printf("FAIL clean_title keeps a name that is all tags: [%s]\n", t); failures++; }
		if (text_len("Pok\xc3\xa9mon") != 7) { puts("FAIL utf8 length"); failures++; }
		if (glyph_of(0xe9) != 'e' - 32) { puts("FAIL accent folding"); failures++; }
		fit_text("Pok\xc3\xa9mon Pok\xc3\xa9mon Pok\xc3\xa9mon", 1, 60, t, sizeof(t));
		if (text_w(t, 1, 0) > 60) { printf("FAIL fit_text too wide: [%s]\n", t); failures++; }
	}

	/* a close that was cut short leaves a slide-out frame showing: the next open first goes on round to hidden */
	g.open = 0; g.shown = EXIT_START + 1; g.paused = 0; sent[0] = 0;
	tap(BTN_MODE);
	expect("open after an interrupted close", "PAUSE_TOGGLE OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	if (g.shown != 3) { printf("FAIL shown after recovery open: %d\n", g.shown); failures++; }
	tap(BTN_SOUTH); sent[0] = 0;

	/* If a close was interrupted on a slide-out frame, D-pad navigation must
	 * first recover to the hidden screen instead of applying menu-ring modulo
	 * arithmetic to a frame index (which used to strand the menu half closed). */
	g.open = 1; g.sel = IT_RESUME; g.shown = EXIT_START + 1; g.paused = 1;
	sent[0] = 0;
	menu_move(1);
	expect("D-pad down recovers an overlay left on a slide-out frame",
	       "OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT OVERLAY_NEXT ");
	if (!g.open || g.sel != IT_RESTART || g.shown != overlay_for_selection(IT_RESTART)) {
		puts("FAIL D-pad recovery state"); failures++;
	}
	menu_close(); sent[0] = 0;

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
		if (!mkdtemp(dir) || render_overlay(dir, "A VERY LONG GAME TITLE (USA) THAT MUST BE CLIPPED Pok\xc3\xa9mon")) { puts("FAIL render"); failures++; }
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
