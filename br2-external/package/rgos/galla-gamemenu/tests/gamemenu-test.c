/* Off-device test for galla-gamemenu: includes the daemon with fake RetroArch I/O and replays pad events, checking the
 * commands RetroArch would receive. Run via tests/gamemenu-test.sh. */
#define GAMEMENU_TEST
#include "../src/galla-gamemenu.c"

static int fake_pid = 1000, fake_ready = 1, fail_send;
static char sent[4096];

static int ra_pid(void) { return fake_pid; }
static int ra_ready(int pid) { (void)pid; return fake_ready; }
static int ra_send(const char *c)
{
	if (fail_send) return -1;
	strcat(sent, c);
	return 0;
}

static int failures;
static void expect(const char *what, const char *want)
{
	char a[4096];
	char *p;
	snprintf(a, sizeof(a), "%s", sent);
	for (p = a; *p; p++) if (*p == '\n') *p = ' ';
	if (strcmp(a, want)) { printf("FAIL %s\n   got:  [%s]\n   want: [%s]\n", what, a, want); failures++; }
	sent[0] = 0;
}
static void tap(int code) { on_key(code, 1); on_key(code, 0); }
static void hold_with(int code) { on_key(BTN_MODE, 1); on_key(code, 1); on_key(code, 0); on_key(BTN_MODE, 0); }

int main(void)
{
	tap(BTN_MODE);   expect("Menu tap opens the menu", "MENU_TOGGLE ");
	tap(BTN_MODE);   expect("Menu tap again closes it (stateless toggle)", "MENU_TOGGLE ");

	/* the pad's other buttons belong to RetroArch (and its menu): the daemon stays out of it */
	tap(BTN_DPAD_DOWN); tap(BTN_EAST); tap(BTN_SOUTH); tap(BTN_START);
	expect("other buttons are ignored", "");

	/* Menu is a hotkey modifier: Menu+Start / Menu+Select / Menu+A must not open the menu */
	hold_with(BTN_START);   expect("Menu+Start is a hotkey", "");
	hold_with(BTN_SELECT);  expect("Menu+Select is a hotkey", "");
	hold_with(BTN_EAST);    expect("Menu+A is a hotkey", "");
	tap(BTN_MODE);          expect("a plain tap after a chord works again", "MENU_TOGGLE ");

	/* key repeat is ignored */
	on_key(BTN_MODE, 1); on_key(BTN_MODE, 2); on_key(BTN_MODE, 0);
	expect("repeat events do not toggle twice", "MENU_TOGGLE ");

	/* RetroArch still loading: ignored */
	fake_ready = 0; tap(BTN_MODE); expect("ignored while RetroArch loads", ""); fake_ready = 1;

	/* failed FIFO write: nothing sent, nothing remembered */
	fail_send = 1; tap(BTN_MODE); fail_send = 0;
	expect("nothing sent when the FIFO is gone", "");

	/* a new RetroArch process drops a half-seen chord */
	on_key(BTN_MODE, 1); on_key(BTN_START, 1);
	fake_pid = 2000;
	tap(BTN_MODE);   expect("fresh game: clean state", "MENU_TOGGLE ");

	/* no game at all */
	fake_pid = 0; tap(BTN_MODE); expect("no game running", "");

	puts(failures ? "gamemenu test: FAIL" : "gamemenu test: PASS");
	return failures != 0;
}
