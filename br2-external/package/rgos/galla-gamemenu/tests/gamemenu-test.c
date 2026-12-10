/* Off-device test of galla-gamemenu: the renderer (screen set, cfg, cache) and the menu logic (which OVERLAY_GOTO / pause
 * commands go to RetroArch, and in what order). The real I/O with RetroArch is replaced by recording stubs.
 * Built and run by gamemenu-test.sh. */
#define GAMEMENU_TEST
#define ROMS_ROOT "/nonexistent-roms"
#include "../src/galla-gamemenu.c"
#include <assert.h>
#include <stdarg.h>
#include <ftw.h>

static char sent[64][48];
static int nsent, anim_on = 1;

static int ra_pid(void) { return 7; }
static int ra_ready(int pid) { (void)pid; return 1; }
static int overlay_ready(void) { return 1; }
static int overlay_anim(void) { return anim_on; }
static int ra_send(const char *cmd)
{
	assert(nsent < 64);
	snprintf(sent[nsent++], sizeof(sent[0]), "%s", cmd);
	return 0;
}

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* expect the commands sent since the last call to be exactly these (each "\n"-terminated here) */
static void expect(const char *what, int n, ...)
{
	va_list ap;
	char want[48];

	va_start(ap, n);
	if (nsent != n) { fprintf(stderr, "FAIL %s: %d commands, wanted %d\n", what, nsent, n); fails++; }
	for (int i = 0; i < n; i++) {
		snprintf(want, sizeof(want), "%s\n", va_arg(ap, const char *));
		if (i < nsent && strcmp(sent[i], want)) { fprintf(stderr, "FAIL %s: #%d is %s wanted %s", what, i, sent[i], want); fails++; }
	}
	va_end(ap);
	nsent = 0;
}
static const char *goto_s(int screen)
{
	static char b[8][24];
	static int k;

	k = (k + 1) & 7;
	snprintf(b[k], sizeof(b[k]), "OVERLAY_GOTO %d", screen);
	return b[k];
}

static int rm_cb(const char *p, const struct stat *st, int t, struct FTW *w) { (void)st; (void)t; (void)w; return remove(p); }

static int png_ok(const char *path, int w, int h)
{
	unsigned char b[24];
	FILE *f = fopen(path, "rb");
	int ok;

	if (!f) return 0;
	ok = fread(b, 1, 24, f) == 24 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8);
	fclose(f);
	return ok && ((b[16] << 24 | b[17] << 16 | b[18] << 8 | b[19]) == w) && ((b[20] << 24 | b[21] << 16 | b[22] << 8 | b[23]) == h);
}

static int count_files(const char *dir, const char *suffix)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	int n = 0;

	while (d && (e = readdir(d))) {
		size_t l = strlen(e->d_name), m = strlen(suffix);
		if (l > m && !strcmp(e->d_name + l - m, suffix)) n++;
	}
	if (d) closedir(d);
	return n;
}

static void test_render(void)
{
	char dir[] = "/tmp/gamemenu-test-XXXXXX", p[300], line[128];
	FILE *f;
	int n = 0;

	CHECK(mkdtemp(dir));

	/* animated set */
	CHECK(render_overlay_as(dir, "Super Mario Land (World)", 1) == 0);
	CHECK(count_files(dir, ".png") == OVERLAYS_ANIM);
	snprintf(p, sizeof(p), "%s/gamemenu.cfg", dir);
	f = fopen(p, "r"); CHECK(f);
	CHECK(fgets(line, sizeof(line), f) && atoi(line + strlen("overlays = ")) == OVERLAYS_ANIM);
	rewind(f);
	while (fgets(line, sizeof(line), f)) {
		char name[64];
		if (sscanf(line, "overlay%*d_overlay = \"%63[^\"]\"", name) == 1) {
			char png[400];
			snprintf(png, sizeof(png), "%s/%s", dir, name);
			CHECK(png_ok(png, name[0] == 'h' ? 16 : LOGICAL * SCALE, name[0] == 'h' ? 16 : LOGICAL * SCALE));
			n++;
		}
	}
	fclose(f);
	CHECK(n == OVERLAYS_ANIM);

	/* cache: same title/theme/anim does nothing (a deleted frame stays deleted), a new title redraws */
	snprintf(p, sizeof(p), "%s/resume_in0.png", dir);
	CHECK(remove(p) == 0);
	CHECK(render_overlay_as(dir, "Super Mario Land (World)", 1) == 0);
	CHECK(access(p, F_OK) != 0);
	CHECK(render_overlay_as(dir, "Tetris", 1) == 0);
	CHECK(access(p, F_OK) == 0);

	/* static set: just the plain screens, and the daemon's test (count >= OVERLAYS_ANIM) says "no animation" */
	CHECK(render_overlay_as(dir, "Tetris", 0) == 0);
	snprintf(p, sizeof(p), "%s/gamemenu.cfg", dir);
	f = fopen(p, "r"); CHECK(f);
	CHECK(fscanf(f, "overlays = %d", &n) == 1 && n == OVERLAYS_STATIC && n < OVERLAYS_ANIM);
	fclose(f);

	nftw(dir, rm_cb, 8, FTW_DEPTH | FTW_PHYS);
}

static void press(int code) { on_key(code, 1); on_key(code, 0); }

static void test_logic(int anim)
{
	anim_on = anim;
	memset(&g, 0, sizeof(g));
	nsent = 0;

	press(BTN_MODE);   /* tap Menu: pause and open */
	if (anim) expect("open", 5, "PAUSE_TOGGLE", goto_s(ov_slide(0, 0)), goto_s(ov_slide(0, 1)), goto_s(ov_slide(0, 2)), goto_s(ov_sel(0)));
	else expect("open", 2, "PAUSE_TOGGLE", goto_s(ov_sel(0)));
	CHECK(g.open && g.sel == 0 && g.paused);

	on_key(BTN_DPAD_DOWN, 1); on_key(BTN_DPAD_DOWN, 0);
	if (anim) expect("down", 2, goto_s(ov_move(0, 1)), goto_s(ov_sel(1)));
	else expect("down", 1, goto_s(ov_sel(1)));
	CHECK(g.sel == 1);

	on_key(BTN_DPAD_UP, 1); on_key(BTN_DPAD_UP, 0);
	if (anim) expect("up", 2, goto_s(ov_move(0, 0)), goto_s(ov_sel(0)));
	else expect("up", 1, goto_s(ov_sel(0)));
	CHECK(g.sel == 0);

	on_key(BTN_DPAD_UP, 1); on_key(BTN_DPAD_UP, 0);   /* already at the top: nothing */
	expect("top", 0);

	on_key(BTN_DPAD_DOWN, 1); on_key(BTN_DPAD_DOWN, 0);
	nsent = 0;
	press(BTN_SOUTH);   /* B resumes from the second row: slide out with that row highlighted, hide, unpause */
	if (anim) expect("close", 5, goto_s(ov_slide(1, 2)), goto_s(ov_slide(1, 1)), goto_s(ov_slide(1, 0)), goto_s(0), "PAUSE_TOGGLE");
	else expect("close", 2, goto_s(0), "PAUSE_TOGGLE");
	CHECK(!g.open && !g.paused && g.shown == 0);

	/* Quit sends QUIT with no animation */
	press(BTN_MODE); nsent = 0;
	for (int i = 0; i < 3; i++) { on_key(BTN_DPAD_DOWN, 1); on_key(BTN_DPAD_DOWN, 0); }
	CHECK(g.sel == IT_QUIT);
	nsent = 0;
	press(BTN_START);
	expect("quit", 1, "QUIT");
}

int main(void)
{
	(void)render_overlay;
	test_render();
	test_logic(1);
	test_logic(0);
	CHECK(ov_move(NITEMS - 2, 0) + 1 == OVERLAYS_ANIM);   /* the layout helpers end exactly at the screen count */
	if (fails) { fprintf(stderr, "gamemenu test: %d FAILED\n", fails); return 1; }
	puts("gamemenu test: PASS");
	return 0;
}
