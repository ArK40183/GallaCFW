/*
 * galla-ui - GallaOS frontend.
 *
 * Layout and navigation follow MustardOS's launcher (4x2 tile grid with a
 * name bar underneath, list screens with a header and a button footer),
 * themed in red and black. SDL2 / KMSDRM, gamepad read straight from evdev.
 */
#define _GNU_SOURCE
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/input.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#include "galla-icons.h"

#define GALLA_VERSION "0.2"

#ifndef ROMS_ROOT
#define ROMS_ROOT   "/mnt/ROMS"
#endif
#define GALLA_DIR   ROMS_ROOT "/galla"
#define STATUS_FILE "/run/galla/status"
#define LAUNCH_FILE "/run/galla/launch"
#define LAST_FILE   GALLA_DIR "/last"
#define FAV_FILE    GALLA_DIR "/favourites"
#define HIST_FILE   GALLA_DIR "/history"
#define ACT_FILE    GALLA_DIR "/activity"
#define COVER_DIR   GALLA_DIR "/covers"
#define APP_DIR     GALLA_DIR "/apps"

/* ------------------------------------------------------------------ data */

enum { SYS_NGPC = 0, SYS_NGP = 1, SYS_ALL = 2 };
static const char *SYS_DIR[]  = { "ngpc", "ngp" };
static const char *SYS_NAME[] = { "Neo Geo Pocket Color", "Neo Geo Pocket", "All Games" };
static const char *SYS_TAG[]  = { "NGPC", "NGP" };

typedef struct {
	char path[PATH_MAX];
	char title[160];
	char stem[160];
	int sys;
} Game;

static Game *games;
static int ngames, capgames;

#define PL 512
#define MAXL 64

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static int read_file(const char *path, char *buf, size_t n)
{
	FILE *f = fopen(path, "r");
	size_t r;
	if (!f) return -1;
	r = fread(buf, 1, n - 1, f);
	buf[r] = 0;
	fclose(f);
	return 0;
}

static void clean_title(const char *stem, char *out, size_t n)
{
	size_t j = 0;
	int depth = 0;
	for (const char *p = stem; *p && j + 1 < n; p++) {
		if (*p == '(' || *p == '[') { depth++; continue; }
		if (*p == ')' || *p == ']') { if (depth) depth--; continue; }
		if (depth) continue;
		out[j++] = (*p == '_') ? ' ' : *p;
	}
	out[j] = 0;
	while (j > 0 && isspace((unsigned char)out[j - 1])) out[--j] = 0;
	if (!j) snprintf(out, n, "%s", stem);
}

static int has_ext(const char *name, const char *const *ext, int n)
{
	const char *dot = strrchr(name, '.');
	if (!dot) return 0;
	for (int i = 0; i < n; i++)
		if (!strcasecmp(dot, ext[i])) return 1;
	return 0;
}

static int has_rom_ext(const char *name)
{
	static const char *ext[] = { ".ngp", ".ngc", ".ngpc", ".npc", ".zip" };
	return has_ext(name, ext, 5);
}

static int cmp_games(const void *a, const void *b)
{
	return strcasecmp(((const Game *)a)->title, ((const Game *)b)->title);
}

static void scan_roms(void)
{
	free(games);
	games = NULL; ngames = capgames = 0;
	for (int s = 0; s < 2; s++) {
		char dir[PATH_MAX];
		snprintf(dir, sizeof(dir), ROMS_ROOT "/roms/%s", SYS_DIR[s]);
		DIR *d = opendir(dir);
		struct dirent *e;
		if (!d) continue;
		while ((e = readdir(d))) {
			if (e->d_name[0] == '.' || !has_rom_ext(e->d_name)) continue;
			if (ngames == capgames) {
				capgames = capgames ? capgames * 2 : 64;
				games = realloc(games, capgames * sizeof(Game));
			}
			Game *g = &games[ngames++];
			memset(g, 0, sizeof(*g));
			snprintf(g->path, sizeof(g->path), "%s/%s", dir, e->d_name);
			snprintf(g->stem, sizeof(g->stem), "%s", e->d_name);
			char *dot = strrchr(g->stem, '.');
			if (dot) *dot = 0;
			clean_title(g->stem, g->title, sizeof(g->title));
			g->sys = s;
		}
		closedir(d);
	}
	if (ngames) qsort(games, ngames, sizeof(Game), cmp_games);
}

static int find_game(const char *path)
{
	for (int i = 0; i < ngames; i++)
		if (!strcmp(games[i].path, path)) return i;
	return -1;
}

/* ------------------------------------------------- favourites / history */

static int read_lines(const char *file, char out[][PL], int max)
{
	FILE *f = fopen(file, "r");
	int n = 0;
	if (!f) return 0;
	while (n < max && fgets(out[n], PL, f)) {
		size_t l = strlen(out[n]);
		while (l && (out[n][l - 1] == '\n' || out[n][l - 1] == '\r')) out[n][--l] = 0;
		if (l) n++;
	}
	fclose(f);
	return n;
}

static void write_lines(const char *file, char in[][PL], int n)
{
	FILE *f = fopen(file, "w");
	if (!f) return;
	for (int i = 0; i < n; i++) fprintf(f, "%s\n", in[i]);
	fclose(f);
}

static int is_fav(const char *path)
{
	static char l[MAXL][PL];
	int n = read_lines(FAV_FILE, l, MAXL);
	for (int i = 0; i < n; i++) if (!strcmp(l[i], path)) return 1;
	return 0;
}

static void toggle_fav(const char *path)
{
	static char l[MAXL][PL];
	int n = read_lines(FAV_FILE, l, MAXL), found = -1;
	for (int i = 0; i < n; i++) if (!strcmp(l[i], path)) found = i;
	if (found >= 0) {
		for (int i = found; i + 1 < n; i++) memcpy(l[i], l[i + 1], PL);
		n--;
	} else if (n < MAXL) {
		snprintf(l[n++], PL, "%s", path);
	}
	write_lines(FAV_FILE, l, n);
}

static void push_history(const char *path)
{
	static char l[MAXL][PL], o[MAXL][PL];
	int n = read_lines(HIST_FILE, l, MAXL), m = 0;
	snprintf(o[m++], PL, "%s", path);
	for (int i = 0; i < n && m < 30; i++)
		if (strcmp(l[i], path)) snprintf(o[m++], PL, "%s", l[i]);
	write_lines(HIST_FILE, o, m);
}

/* activity file: "<count>\t<path>" per line */
static void bump_activity(const char *path)
{
	static char l[MAXL * 4][PL];
	int n = read_lines(ACT_FILE, l, MAXL * 4), found = -1;
	for (int i = 0; i < n; i++) {
		char *t = strchr(l[i], '\t');
		if (t && !strcmp(t + 1, path)) { found = i; break; }
	}
	if (found >= 0) {
		int c = atoi(l[found]) + 1;
		snprintf(l[found], PL, "%d\t%s", c, path);
	} else if (n < MAXL * 4) {
		snprintf(l[n++], PL, "1\t%s", path);
	}
	write_lines(ACT_FILE, l, n);
}

/* ---------------------------------------------------------------- input */

enum { A_NONE, A_LEFT, A_RIGHT, A_UP, A_DOWN, A_OK, A_BACK, A_X };
#define BTN_A_CODE  305
#define BTN_B_CODE  304
#define BTN_X_CODE  307
#define BTN_Y_CODE  308
#define BTN_L_CODE  310
#define BTN_R_CODE  311
#define BTN_L2_CODE 312
#define BTN_R2_CODE 313
#define BTN_SEL_CODE 314
#define BTN_STA_CODE 315
#define BTN_MNU_CODE 316
#define BTN_L3_CODE 317
#define BTN_R3_CODE 318

static int evfd[16], nevfd;
static Uint32 last_evscan;
static unsigned char held[768];
static int rep_dir, rep_code;
static Uint32 rep_next;

static int test_bit(const unsigned long *arr, int bit)
{
	return (arr[bit / (8 * sizeof(long))] >> (bit % (8 * sizeof(long)))) & 1;
}

static void scan_input(void)
{
	for (int i = 0; i < nevfd; i++) close(evfd[i]);
	nevfd = 0;
	for (int n = 0; n < 32 && nevfd < 16; n++) {
		char p[64];
		unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1];
		snprintf(p, sizeof(p), "/dev/input/event%d", n);
		int fd = open(p, O_RDONLY | O_NONBLOCK);
		if (fd < 0) continue;
		memset(keys, 0, sizeof(keys));
		if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0 ||
		    !(test_bit(keys, BTN_SOUTH) || test_bit(keys, BTN_EAST) ||
		      test_bit(keys, BTN_DPAD_UP) || test_bit(keys, BTN_DPAD_LEFT) ||
		      test_bit(keys, KEY_LEFT) || test_bit(keys, KEY_ENTER))) {
			close(fd);
			continue;
		}
		evfd[nevfd++] = fd;
	}
}

static int code_to_action(int code)
{
	switch (code) {
	case BTN_DPAD_LEFT:  case KEY_LEFT:  return A_LEFT;
	case BTN_DPAD_RIGHT: case KEY_RIGHT: return A_RIGHT;
	case BTN_DPAD_UP:    case KEY_UP:    return A_UP;
	case BTN_DPAD_DOWN:  case KEY_DOWN:  return A_DOWN;
	case BTN_A_CODE: case KEY_ENTER: case KEY_SPACE: return A_OK;
	case BTN_B_CODE: case KEY_ESC: case KEY_BACKSPACE: return A_BACK;
	case BTN_X_CODE: case KEY_F: return A_X;
	}
	return A_NONE;
}

/* returns one action per call; d-pad directions auto-repeat */
static int poll_input(Uint32 now)
{
	struct input_event ev;
	int act = A_NONE;
	if (!nevfd && now - last_evscan > 2000) {
		last_evscan = now;
		scan_input();
	}
	for (int i = 0; i < nevfd; i++) {
		ssize_t r;
		while ((r = read(evfd[i], &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
			if (ev.type != EV_KEY || ev.code >= sizeof(held)) continue;
			if (ev.value == 2) continue;
			held[ev.code] = ev.value ? 1 : 0;
			if (!ev.value) {
				if (rep_code == ev.code) rep_dir = A_NONE;
				continue;
			}
			int a = code_to_action(ev.code);
			if (a != A_NONE && act == A_NONE) act = a;
			if (a >= A_LEFT && a <= A_DOWN) {
				rep_dir = a; rep_code = ev.code;
				rep_next = now + 380;
			}
		}
		if (r < 0 && errno == ENODEV) { close(evfd[i]); evfd[i] = evfd[--nevfd]; i--; }
	}
	if (act == A_NONE && rep_dir != A_NONE && now >= rep_next) {
		act = rep_dir;
		rep_next = now + 75;
	}
	return act;
}

/* ------------------------------------------------------- render helpers */

static SDL_Window *win;
static SDL_Renderer *ren;
static int W, H;
static TTF_Font *f_small, *f_med, *f_large, *f_head, *f_card;
static SDL_Texture *tex_icon[ICON_COUNT];
static SDL_Texture *tex_tile, *tex_tile_shadow, *tex_bar, *tex_row, *tex_dialog;
static SDL_Texture *tex_disc, *tex_glow, *tex_chip, *tex_sq, *tex_sq_shadow;
static int tile_w, tile_h, bar_w, bar_h, row_w, row_h, dlg_w, dlg_h, chip_w, chip_h;
static int tile_pad, dlg_pad;

/* theme */
static const SDL_Color C_WHITE = { 255, 255, 255, 255 };
static const SDL_Color C_DIM   = { 235, 205, 205, 255 };
static const SDL_Color C_DARK  = { 90, 8, 14, 255 };
static const float SEL_R = 1.00f, SEL_G = 0.20f, SEL_B = 0.22f;   /* focused tile / row */

static float rrect_sdf(float px, float py, float bx, float by, float r)
{
	float qx = fabsf(px) - bx + r, qy = fabsf(py) - by + r;
	float mx = qx > 0 ? qx : 0, my = qy > 0 ? qy : 0;
	return sqrtf(mx * mx + my * my) + fminf(fmaxf(qx, qy), 0.f) - r;
}

/* mode 0: white rounded rect, top-lit gradient. mode 1: soft shadow. */
static SDL_Texture *bake_rr(int w, int h, float r, int pad, int mode)
{
	int tw = w + 2 * pad, th = h + 2 * pad;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, tw, th, 32, SDL_PIXELFORMAT_RGBA32);
	SDL_Texture *t;
	Uint32 *px;
	if (!s) return NULL;
	px = s->pixels;
	for (int y = 0; y < th; y++)
		for (int x = 0; x < tw; x++) {
			float fx = x + 0.5f - tw / 2.f, fy = y + 0.5f - th / 2.f;
			float d = rrect_sdf(fx, fy, w / 2.f, h / 2.f, r);
			float a, v;
			if (mode == 0) {
				a = clampf(0.5f - d, 0, 1);
				v = lerpf(255.f, 178.f, clampf((y - pad) / (float)h, 0, 1));
			} else {
				float k = clampf(1.f - fmaxf(d, 0.f) / (float)pad, 0, 1);
				a = k * k * 0.62f;
				v = 0;
			}
			Uint8 c = (Uint8)v, al = (Uint8)(a * 255.f);
			px[y * tw + x] = SDL_MapRGBA(s->format, c, c, c, al);
		}
	t = SDL_CreateTextureFromSurface(ren, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

static SDL_Texture *bake_round(int size, int glow)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_RGBA32);
	SDL_Texture *t;
	Uint32 *px;
	if (!s) return NULL;
	px = s->pixels;
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++) {
			float fx = x + 0.5f - size / 2.f, fy = y + 0.5f - size / 2.f;
			float d = sqrtf(fx * fx + fy * fy), a;
			if (glow) { float k = clampf(1.f - d / (size / 2.f), 0, 1); a = k * k; }
			else a = clampf(size / 2.f - d, 0, 1);
			px[y * size + x] = SDL_MapRGBA(s->format, 255, 255, 255, (Uint8)(a * 255.f));
		}
	t = SDL_CreateTextureFromSurface(ren, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

static SDL_Texture *bake_icon(int id, int size)
{
	unsigned char *a = malloc((size_t)size * size);
	SDL_Surface *s;
	SDL_Texture *t;
	if (!a) return NULL;
	icon_raster(id, size, a);
	s = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_RGBA32);
	if (!s) { free(a); return NULL; }
	for (int i = 0; i < size * size; i++)
		((Uint32 *)s->pixels)[i] = SDL_MapRGBA(s->format, 255, 255, 255, a[i]);
	free(a);
	t = SDL_CreateTextureFromSurface(ren, s);
	SDL_FreeSurface(s);
	if (t) {
		SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(t, SDL_ScaleModeBest);
	}
	return t;
}

static void tex_draw(SDL_Texture *t, float x, float y, float w, float h,
		     float r, float g, float b, float a)
{
	SDL_Rect d = { (int)x, (int)y, (int)w, (int)h };
	SDL_SetTextureColorMod(t, (Uint8)(r * 255), (Uint8)(g * 255), (Uint8)(b * 255));
	SDL_SetTextureAlphaMod(t, (Uint8)(clampf(a, 0, 1) * 255));
	SDL_RenderCopy(ren, t, NULL, &d);
}

static void fill_rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(ren, (Uint8)(r * 255), (Uint8)(g * 255), (Uint8)(b * 255), (Uint8)(a * 255));
	SDL_Rect rc = { (int)x, (int)y, (int)w, (int)h };
	SDL_RenderFillRect(ren, &rc);
}

static void gradient_bg(const float c[4][3])   /* TL, TR, BL, BR */
{
	SDL_Vertex v[4];
	int idx[6] = { 0, 1, 2, 2, 1, 3 };
	float xs[4] = { 0, (float)W, 0, (float)W }, ys[4] = { 0, 0, (float)H, (float)H };
	for (int i = 0; i < 4; i++) {
		v[i].position.x = xs[i]; v[i].position.y = ys[i];
		v[i].color.r = (Uint8)(c[i][0] * 255);
		v[i].color.g = (Uint8)(c[i][1] * 255);
		v[i].color.b = (Uint8)(c[i][2] * 255);
		v[i].color.a = 255;
		v[i].tex_coord.x = v[i].tex_coord.y = 0;
	}
	SDL_RenderGeometry(ren, NULL, v, 4, idx, 6);
}

static int shadow_on = 1;
#define TC 512
static struct { char key[200]; Uint32 col; int font; SDL_Texture *t; int w, h; Uint32 used; } tc[TC];
static Uint32 tick;

static TTF_Font *font_by_id(int id)
{
	switch (id) { case 0: return f_small; case 1: return f_med; case 2: return f_large;
		      case 3: return f_head; default: return f_card; }
}

static int text_w(const char *s, int font)
{
	int w = 0, h = 0;
	TTF_SizeUTF8(font_by_id(font), s, &w, &h);
	return w;
}

/* align: 0 left, 1 centre, 2 right. Always drawn with a soft drop shadow. */
static void text(const char *s, int font, SDL_Color c, float x, float y, int align, float alpha)
{
	if (!s || !*s) return;
	for (int pass = shadow_on ? 0 : 1; pass < 2; pass++) {
		SDL_Color col = pass == 0 ? (SDL_Color){ 0, 0, 0, 255 } : c;
		Uint32 key = (col.r << 16) | (col.g << 8) | col.b;
		int slot = -1, oldest = 0;
		for (int i = 0; i < TC; i++) {
			if (tc[i].t && tc[i].font == font && tc[i].col == key && !strcmp(tc[i].key, s)) { slot = i; break; }
			if (tc[i].used < tc[oldest].used) oldest = i;
		}
		if (slot < 0) {
			SDL_Surface *surf = TTF_RenderUTF8_Blended(font_by_id(font), s, col);
			if (!surf) return;
			slot = oldest;
			if (tc[slot].t) SDL_DestroyTexture(tc[slot].t);
			tc[slot].t = SDL_CreateTextureFromSurface(ren, surf);
			tc[slot].w = surf->w; tc[slot].h = surf->h;
			tc[slot].font = font; tc[slot].col = key;
			snprintf(tc[slot].key, sizeof(tc[slot].key), "%s", s);
			SDL_FreeSurface(surf);
			if (!tc[slot].t) return;
		}
		tc[slot].used = ++tick;
		int off = pass == 0 ? (int)fmaxf(2.f, H * 0.003f) : 0;
		int w = tc[slot].w, h = tc[slot].h;
		SDL_Rect d = { (int)x - (align == 1 ? w / 2 : align == 2 ? w : 0) + off, (int)y + off, w, h };
		SDL_SetTextureAlphaMod(tc[slot].t, (Uint8)(clampf(alpha, 0, 1) * (pass == 0 ? 0.55f : 1.f) * 255));
		SDL_RenderCopy(ren, tc[slot].t, NULL, &d);
	}
}

/* copy s into out, trimmed with an ellipsis to fit maxw pixels */
static void fit_text(const char *s, int font, int maxw, char *out, size_t n)
{
	snprintf(out, n, "%s", s);
	if (text_w(out, font) <= maxw) return;
	size_t l = strlen(out);
	while (l > 1) {
		l--;
		while (l > 1 && ((unsigned char)out[l] & 0xC0) == 0x80) l--;   /* stay on a UTF-8 boundary */
		out[l] = 0;
		char tmp[PL + 8];
		snprintf(tmp, sizeof(tmp), "%s...", out);
		if (text_w(tmp, font) <= maxw) { snprintf(out, n, "%s", tmp); return; }
	}
}

/* ------------------------------------------------------- shared widgets */

static int batt_pct = -1, batt_chg;
static Uint32 batt_next;

static void update_battery(Uint32 now)
{
	if (now < batt_next) return;
	batt_next = now + 5000;
	DIR *d = opendir("/sys/class/power_supply");
	struct dirent *e;
	batt_pct = -1; batt_chg = 0;
	if (!d) return;
	while ((e = readdir(d))) {
		char p[PATH_MAX], v[64];
		if (e->d_name[0] == '.') continue;
		snprintf(p, sizeof(p), "/sys/class/power_supply/%s/type", e->d_name);
		if (read_file(p, v, sizeof(v)) || strncmp(v, "Battery", 7)) continue;
		snprintf(p, sizeof(p), "/sys/class/power_supply/%s/capacity", e->d_name);
		if (!read_file(p, v, sizeof(v))) batt_pct = atoi(v);
		snprintf(p, sizeof(p), "/sys/class/power_supply/%s/status", e->d_name);
		if (!read_file(p, v, sizeof(v))) batt_chg = !strncmp(v, "Charging", 8);
		break;
	}
	closedir(d);
}

static void draw_background(float t)
{
	/* black -> red diagonal gradient, with a slow breathing glow */
	static const float c[4][3] = {
		{ 0.62f, 0.04f, 0.08f },   /* top-left: deep red   */
		{ 0.20f, 0.01f, 0.03f },   /* top-right            */
		{ 0.16f, 0.01f, 0.03f },   /* bottom-left          */
		{ 0.00f, 0.00f, 0.00f },   /* bottom-right: black  */
	};
	gradient_bg(c);
	for (int i = 0; i < 2; i++) {
		float sz = H * (1.5f + 0.4f * i);
		float gx = W * (0.25f + 0.5f * i + 0.10f * sinf(t * (0.12f + 0.04f * i) + i * 2.f));
		float gy = H * (0.30f + 0.35f * i + 0.08f * cosf(t * (0.10f + 0.03f * i)));
		tex_draw(tex_glow, gx - sz / 2, gy - sz / 2, sz, sz, 0.85f, 0.06f, 0.08f, 0.30f);
	}
}

static void draw_battery(float xr, float y)
{
	if (batt_pct < 0) return;
	float fh = TTF_FontHeight(f_large);
	float bw = H * 0.075f, bh = H * 0.034f, ln = fmaxf(2.f, H * 0.004f);
	float bx = xr - bw - H * 0.006f, by = y + (fh - bh) / 2.f;
	char s[16];
	snprintf(s, sizeof(s), "%d%%", batt_pct);
	text(s, 2, C_WHITE, bx - H * 0.018f, y, 2, 1.f);
	fill_rect(bx, by, bw, ln, 1, 1, 1, 1);
	fill_rect(bx, by + bh - ln, bw, ln, 1, 1, 1, 1);
	fill_rect(bx, by, ln, bh, 1, 1, 1, 1);
	fill_rect(bx + bw - ln, by, ln, bh, 1, 1, 1, 1);
	fill_rect(bx + bw, by + bh * 0.28f, ln * 1.5f, bh * 0.44f, 1, 1, 1, 1);
	float inner = (bw - 4 * ln) * clampf(batt_pct / 100.f, 0.04f, 1.f);
	fill_rect(bx + 2 * ln, by + 2 * ln, inner, bh - 4 * ln, 1, 1, 1, batt_chg ? 0.65f : 1.f);
}

static void draw_header(const char *title)
{
	char tm[32];
	time_t now = time(NULL);
	struct tm lt;
	localtime_r(&now, &lt);
	strftime(tm, sizeof(tm), "%I:%M %p", &lt);
	float y = H * 0.025f;
	text(tm, 2, C_WHITE, W * 0.045f, y, 0, 1.f);
	if (title) text(title, 3, C_WHITE, W / 2.f, y + H * 0.004f, 1, 1.f);
	draw_battery(W - W * 0.045f - H * 0.012f, y);
}

typedef struct { const char *glyph, *label; } Hint;

static void draw_footer(const Hint *h, int n)
{
	float size = TTF_FontHeight(f_small) * 1.15f, y = H - size - H * 0.035f, x = W * 0.045f;
	for (int i = 0; i < n; i++) {
		SDL_Color dark = C_DARK;
		tex_draw(tex_disc, x, y, size, size, 1.f, 1.f, 1.f, 1.f);
		shadow_on = 0;
		text(h[i].glyph, 0, dark, x + size / 2.f, y + (size - TTF_FontHeight(f_small)) / 2.f, 1, 1.f);
		shadow_on = 1;
		x += size + W * 0.010f;
		text(h[i].label, 0, C_WHITE, x, y + (size - TTF_FontHeight(f_small)) / 2.f, 0, 1.f);
		x += text_w(h[i].label, 0) + W * 0.030f;
	}
}

/* ---------------------------------------------------------------- state */

enum {
	S_MAIN, S_SYSTEMS, S_GAMES, S_FAVS, S_HIST, S_APPS,
	S_INFO, S_ACTIVITY, S_SHOTS, S_SPACE, S_TESTER, S_DETAILS, S_CREDITS, S_THIRD,
	S_CONFIG, S_CFGPAGE
};

typedef struct { char label[192]; char value[112]; int ref; } Item;
static Item *items;
static int nitems, capitems;

static char apps[MAXL][PL];
static int napps;

static int scr = S_MAIN, ctx, sel, main_sel;
static float scroll_pos, main_zoom[8];
static struct { int scr, ctx, sel; } stk[10];
static int sp;
static int confirm;            /* 0 none, 1 reboot, 2 shutdown */

static const char *MAIN_LABEL[8] = {
	"Explore Content", "Collection", "History", "Applications",
	"Information", "Configuration", "Reboot", "Shutdown"
};
static const char *INFO_LABEL[8] = {
	"Activity Tracker", "Screenshots", "Storage Space", "Input Tester",
	"Device Details", "Credits", "Reload Frontend", "Third Party"
};
static const int INFO_TARGET[8] = {
	S_ACTIVITY, S_SHOTS, S_SPACE, S_TESTER, S_DETAILS, S_CREDITS, -1, S_THIRD
};
static const char *CONFIG_LABEL[7] = {
	"General Settings", "Customisation", "Connectivity", "Cores", "Power", "Storage", "Backup"
};

static Item *add_item(const char *label, const char *value, int ref)
{
	if (nitems == capitems) {
		capitems = capitems ? capitems * 2 : 64;
		items = realloc(items, capitems * sizeof(Item));
	}
	Item *it = &items[nitems++];
	snprintf(it->label, sizeof(it->label), "%s", label);
	snprintf(it->value, sizeof(it->value), "%s", value ? value : "");
	it->ref = ref;
	return it;
}

static const char *screen_title(void)
{
	switch (scr) {
	case S_SYSTEMS:  return "Explore Content";
	case S_GAMES:    return SYS_NAME[ctx];
	case S_FAVS:     return "Collection";
	case S_HIST:     return "History";
	case S_APPS:     return "Applications";
	case S_INFO:     return "Information";
	case S_ACTIVITY: return "Activity Tracker";
	case S_SHOTS:    return "Screenshots";
	case S_SPACE:    return "Storage Space";
	case S_TESTER:   return "Input Tester";
	case S_DETAILS:  return "Device Details";
	case S_CREDITS:  return "Credits";
	case S_THIRD:    return "Third Party";
	case S_CONFIG:   return "Configuration";
	case S_CFGPAGE:  return CONFIG_LABEL[ctx];
	}
	return NULL;
}

static const char *screen_empty(void)
{
	switch (scr) {
	case S_GAMES:    return "No games here yet";
	case S_FAVS:     return "No favourites yet - press X on a game";
	case S_HIST:     return "Nothing played yet";
	case S_APPS:     return "No applications installed";
	case S_ACTIVITY: return "No play activity yet";
	case S_SHOTS:    return "No screenshots yet";
	}
	return "Nothing to show";
}

static void human_size(unsigned long long b, char *out, size_t n)
{
	if (b >= 1ULL << 30) snprintf(out, n, "%.1f GB", b / 1073741824.0);
	else snprintf(out, n, "%.0f MB", b / 1048576.0);
}

static void meminfo(unsigned long long *total, unsigned long long *avail)
{
	char buf[2048];
	const char *p;
	*total = *avail = 0;
	if (read_file("/proc/meminfo", buf, sizeof(buf))) return;
	if ((p = strstr(buf, "MemTotal:"))) *total = strtoull(p + 9, NULL, 10) * 1024;
	if ((p = strstr(buf, "MemAvailable:"))) *avail = strtoull(p + 13, NULL, 10) * 1024;
}

static int cmp_item_count(const void *a, const void *b)
{
	return ((const Item *)b)->ref - ((const Item *)a)->ref;
}

static void add_game_items(const char *file)
{
	static char l[MAXL][PL];
	int n = read_lines(file, l, MAXL);
	for (int i = 0; i < n; i++) {
		int gi = find_game(l[i]);
		if (gi >= 0) add_item(games[gi].title, SYS_TAG[games[gi].sys], gi);
	}
}

static void build(void)
{
	nitems = 0;
	char buf[128];
	switch (scr) {
	case S_SYSTEMS: {
		int cnt[2] = { 0, 0 };
		for (int i = 0; i < ngames; i++) cnt[games[i].sys]++;
		snprintf(buf, sizeof(buf), "%d", ngames);
		add_item(SYS_NAME[SYS_ALL], buf, SYS_ALL);
		for (int s = 0; s < 2; s++) {
			snprintf(buf, sizeof(buf), "%d", cnt[s]);
			add_item(SYS_NAME[s], buf, s);
		}
		break;
	}
	case S_GAMES:
		for (int i = 0; i < ngames; i++)
			if (ctx == SYS_ALL || games[i].sys == ctx) {
				snprintf(buf, sizeof(buf), "%s%s", is_fav(games[i].path) ? "\xE2\x98\x85 " : "",
					 SYS_TAG[games[i].sys]);
				add_item(games[i].title, buf, i);
			}
		break;
	case S_FAVS: add_game_items(FAV_FILE); break;
	case S_HIST: add_game_items(HIST_FILE); break;
	case S_APPS: {
		static const char *ext[] = { ".sh" };
		DIR *d = opendir(APP_DIR);
		struct dirent *e;
		napps = 0;
		while (d && (e = readdir(d)) && napps < MAXL) {
			if (e->d_name[0] == '.' || !has_ext(e->d_name, ext, 1)) continue;
			snprintf(apps[napps], PL, "%s/%s", APP_DIR, e->d_name);
			char nm[160];
			snprintf(nm, sizeof(nm), "%s", e->d_name);
			*strrchr(nm, '.') = 0;
			add_item(nm, "", napps++);
		}
		if (d) closedir(d);
		break;
	}
	case S_INFO:
		for (int i = 0; i < 8; i++) add_item(INFO_LABEL[i], "", i);
		break;
	case S_ACTIVITY: {
		static char l[MAXL * 4][PL];
		int n = read_lines(ACT_FILE, l, MAXL * 4);
		for (int i = 0; i < n; i++) {
			char *t = strchr(l[i], '\t');
			if (!t) continue;
			int gi = find_game(t + 1);
			if (gi < 0) continue;
			snprintf(buf, sizeof(buf), "%d play%s", atoi(l[i]), atoi(l[i]) == 1 ? "" : "s");
			add_item(games[gi].title, buf, atoi(l[i]));
		}
		if (nitems > 1) qsort(items, nitems, sizeof(Item), cmp_item_count);
		break;
	}
	case S_SHOTS: {
		static const char *ext[] = { ".png" };
		DIR *d = opendir(GALLA_DIR);
		struct dirent *e;
		while (d && (e = readdir(d)))
			if (e->d_name[0] != '.' && has_ext(e->d_name, ext, 1)) add_item(e->d_name, "", 0);
		if (d) closedir(d);
		break;
	}
	case S_SPACE: {
		struct statvfs v;
		unsigned long long tot, av;
		if (!statvfs(ROMS_ROOT, &v)) {
			char a[32], b[32];
			human_size((unsigned long long)v.f_blocks * v.f_frsize, a, sizeof(a));
			human_size((unsigned long long)v.f_bavail * v.f_frsize, b, sizeof(b));
			snprintf(buf, sizeof(buf), "%s free of %s", b, a);
			add_item("ROMS (SD card)", buf, 0);
		} else add_item("ROMS (SD card)", "not mounted", 0);
		meminfo(&tot, &av);
		if (tot) {
			char a[32], b[32];
			human_size(av, a, sizeof(a)); human_size(tot, b, sizeof(b));
			snprintf(buf, sizeof(buf), "%s free of %s", a, b);
			add_item("Memory", buf, 0);
		}
		break;
	}
	case S_DETAILS: {
		struct utsname u;
		unsigned long long tot, av;
		uname(&u);
		add_item("Device", "Anbernic RG Rotate", 0);
		add_item("SoC", "Unisoc UMS512 (T618)", 0);
		add_item("Version", "GallaOS " GALLA_VERSION, 0);
		add_item("Kernel", u.release, 0);
		add_item("Architecture", u.machine, 0);
		meminfo(&tot, &av);
		if (tot) { human_size(tot, buf, sizeof(buf)); add_item("Memory", buf, 0); }
		snprintf(buf, sizeof(buf), "%dx%d", W, H);
		add_item("Resolution", buf, 0);
		if (batt_pct >= 0) {
			snprintf(buf, sizeof(buf), "%d%%%s", batt_pct, batt_chg ? " (charging)" : "");
			add_item("Battery", buf, 0);
		}
		break;
	}
	case S_CREDITS:
		add_item("GallaOS", "", 0);
		add_item("Layout inspired by", "MustardOS", 0);
		add_item("Kernel port", "beebono", 0);
		add_item("Emulation", "RetroArch / Beetle NGP", 0);
		add_item("Built with", "Buildroot", 0);
		break;
	case S_THIRD: {
		SDL_version v;
		const SDL_version *tv = TTF_Linked_Version(), *iv = IMG_Linked_Version();
		struct utsname u;
		SDL_GetVersion(&v);
		snprintf(buf, sizeof(buf), "%d.%d.%d", v.major, v.minor, v.patch);
		add_item("SDL2", buf, 0);
		snprintf(buf, sizeof(buf), "%d.%d.%d", tv->major, tv->minor, tv->patch);
		add_item("SDL2_ttf", buf, 0);
		snprintf(buf, sizeof(buf), "%d.%d.%d", iv->major, iv->minor, iv->patch);
		add_item("SDL2_image", buf, 0);
		add_item("RetroArch", "Beetle NGP core", 0);
		add_item("Mesa", "panfrost", 0);
		uname(&u);
		add_item("Linux", u.release, 0);
		break;
	}
	case S_CONFIG:
		for (int i = 0; i < 7; i++) add_item(CONFIG_LABEL[i], "", i);
		break;
	}
	if (scr != S_MAIN && sel >= nitems) sel = nitems ? nitems - 1 : 0;
}

static void enter(int s, int c)
{
	if (sp < 10) { stk[sp].scr = scr; stk[sp].ctx = ctx; stk[sp].sel = sel; sp++; }
	if (scr == S_MAIN) main_sel = sel;
	scr = s; ctx = c; sel = 0; scroll_pos = 0;
	if (s == S_SYSTEMS) scan_roms();
	build();
}

static void go_back(void)
{
	if (!sp) return;
	sp--;
	scr = stk[sp].scr; ctx = stk[sp].ctx; sel = stk[sp].sel;
	build();
	scroll_pos = (float)sel;
	if (scr == S_MAIN) sel = main_sel;
}

static void launch_entry(const char *sys, const char *path, const char *last)
{
	mkdir("/run/galla", 0755);
	FILE *f = fopen(LAUNCH_FILE, "w");
	if (f) { fprintf(f, "%s\n%s\n", sys, path); fclose(f); }
	if (last) {
		f = fopen(LAST_FILE, "w");
		if (f) { fprintf(f, "%s\n", last); fclose(f); }
	}
}

static void launch_game(int gi)
{
	launch_entry(SYS_DIR[games[gi].sys], games[gi].path, games[gi].path);
	push_history(games[gi].path);
	bump_activity(games[gi].path);
}

static int is_game_list(void) { return scr == S_GAMES || scr == S_FAVS || scr == S_HIST; }

/* ---------------------------------------------------------- main screen */

static void draw_main(float dt)
{
	int cols = 4;
	float gx = W * 0.018f, gy = H * 0.040f;
	float total_w = cols * tile_w + (cols - 1) * gx;
	float x0 = (W - total_w) / 2.f, y0 = H * 0.115f;
	int order[8], n = 0;

	for (int i = 0; i < 8; i++) if (i != sel) order[n++] = i;
	order[n++] = sel;                       /* focused tile drawn last, on top */

	for (int k = 0; k < 8; k++) {
		int i = order[k];
		float target = i == sel ? 1.f : 0.f;
		main_zoom[i] += (target - main_zoom[i]) * (1.f - expf(-dt * 14.f));
		float z = main_zoom[i];
		float cx = x0 + (i % cols) * (tile_w + gx) + tile_w / 2.f;
		float cy = y0 + (i / cols) * (tile_h + gy) + tile_h / 2.f;
		float sc = 1.f + 0.09f * z, w = tile_w * sc, h = tile_h * sc;

		tex_draw(tex_tile_shadow, cx - w / 2 - tile_pad * sc, cy - h / 2 - tile_pad * sc + h * 0.045f,
			 (tile_w + 2 * tile_pad) * sc, (tile_h + 2 * tile_pad) * sc, 0, 0, 0, 0.55f + 0.25f * z);
		float r = lerpf(0.80f, SEL_R, z), g = lerpf(0.74f, SEL_G, z), b = lerpf(0.77f, SEL_B, z);
		tex_draw(tex_tile, cx - w / 2 - tile_pad * sc, cy - h / 2 - tile_pad * sc,
			 (tile_w + 2 * tile_pad) * sc, (tile_h + 2 * tile_pad) * sc, r, g, b, lerpf(0.62f, 1.f, z));
		float isz = h * 0.60f;
		tex_draw(tex_icon[i], cx - isz / 2, cy - isz / 2, isz, isz, 1, 1, 1, 1);
	}

	float bx = x0, by = y0 + 2 * tile_h + gy + H * 0.045f;
	tex_draw(tex_bar, bx, by, bar_w, bar_h, 0.80f, 0.74f, 0.77f, 0.62f);
	text(MAIN_LABEL[sel], 2, C_WHITE, bx + bar_w / 2.f, by + (bar_h - TTF_FontHeight(f_large)) / 2.f, 1, 1.f);
}

/* ---------------------------------------------------------- list screens */

static SDL_Texture *cover_tex;
static char cover_key[PL];

static void load_cover(const Game *g)
{
	static const char *exts[] = { "png", "jpg", "jpeg" };
	if (!strcmp(cover_key, g->path)) return;
	snprintf(cover_key, sizeof(cover_key), "%s", g->path);
	if (cover_tex) { SDL_DestroyTexture(cover_tex); cover_tex = NULL; }
	for (int i = 0; i < 3 && !cover_tex; i++) {
		char p[PATH_MAX + 64];
		snprintf(p, sizeof(p), COVER_DIR "/%s.%s", g->stem, exts[i]);
		if (access(p, R_OK)) continue;
		SDL_Surface *s = IMG_Load(p);
		if (!s) continue;
		cover_tex = SDL_CreateTextureFromSurface(ren, s);
		SDL_FreeSurface(s);
	}
}

static void draw_preview(const Game *g, float top, float avail_h)
{
	float side = fminf(W * 0.28f, avail_h * 0.92f);
	float x = W * 0.955f - side, y = top + (avail_h - side) / 2.f - H * 0.02f;
	float k = side / 256.f, pad = 48.f * k;
	load_cover(g);
	tex_draw(tex_sq_shadow, x - pad, y - pad + side * 0.03f, side + 2 * pad, side + 2 * pad, 0, 0, 0, 0.6f);
	if (cover_tex) {
		int tw, th;
		SDL_QueryTexture(cover_tex, NULL, NULL, &tw, &th);
		float c = fminf(side / tw, side / th);
		SDL_Rect dst = { (int)(x + (side - tw * c) / 2), (int)(y + (side - th * c) / 2), (int)(tw * c), (int)(th * c) };
		SDL_SetTextureAlphaMod(cover_tex, 255);
		SDL_RenderCopy(ren, cover_tex, NULL, &dst);
	} else {
		char ini[4];
		int n = 0, start = 1;
		tex_draw(tex_sq, x - pad, y - pad, side + 2 * pad, side + 2 * pad, 0.62f, 0.07f, 0.10f, 1.f);
		for (const char *p = g->title; *p && n < 2; p++) {
			if (isalnum((unsigned char)*p)) { if (start) { ini[n++] = (char)toupper((unsigned char)*p); start = 0; } }
			else start = 1;
		}
		if (!n) ini[n++] = '?';
		ini[n] = 0;
		text(ini, 4, C_WHITE, x + side / 2, y + side / 2 - TTF_FontHeight(f_card) / 2.f, 1, 0.9f);
	}
	text(SYS_NAME[g->sys], 0, C_DIM, x + side / 2, y + side + H * 0.025f, 1, 1.f);
}

static void draw_list(float dt)
{
	float top = H * 0.135f, bottom = H * 0.86f;
	int vis = (int)((bottom - top) / row_h);
	int preview = is_game_list() && nitems;
	int pad = (int)(W * 0.020f);

	if (!nitems) {
		text(screen_empty(), 1, C_DIM, W / 2.f, H * 0.45f, 1, 1.f);
		return;
	}
	float target = clampf((float)sel - (vis - 1) / 2.f, 0, fmaxf(0, nitems - vis));
	scroll_pos += (target - scroll_pos) * (1.f - expf(-dt * 14.f));

	SDL_Rect clip = { 0, (int)top, W, (int)(vis * row_h) };
	SDL_RenderSetClipRect(ren, &clip);
	for (int i = 0; i < nitems; i++) {
		float y = top + (i - scroll_pos) * row_h;
		if (y < top - row_h || y > bottom) continue;
		int on = i == sel;
		float rw = preview ? W * 0.58f : row_w;
		float x = W * 0.045f;
		if (on) tex_draw(tex_row, x, y, rw, row_h - H * 0.008f, SEL_R, SEL_G, SEL_B, 1.f);
		float ty = y + (row_h - H * 0.008f - TTF_FontHeight(f_med)) / 2.f;
		char lab[PL];
		int valw = items[i].value[0] ? text_w(items[i].value, 0) + pad : 0;
		fit_text(items[i].label, 1, (int)(rw - 2 * pad - valw), lab, sizeof(lab));
		text(lab, 1, C_WHITE, x + pad, ty, 0, on ? 1.f : 0.92f);
		if (items[i].value[0])
			text(items[i].value, 0, on ? C_WHITE : C_DIM, x + rw - pad,
			     y + (row_h - H * 0.008f - TTF_FontHeight(f_small)) / 2.f, 2, on ? 1.f : 0.85f);
	}
	SDL_RenderSetClipRect(ren, NULL);

	if (preview) draw_preview(&games[items[sel].ref], top, bottom - top);
}

/* ------------------------------------------------------- input tester */

static void draw_tester(void)
{
	static const struct { int code; const char *name; } B[] = {
		{ BTN_DPAD_UP, "Up" }, { BTN_DPAD_DOWN, "Down" }, { BTN_DPAD_LEFT, "Left" }, { BTN_DPAD_RIGHT, "Right" },
		{ BTN_A_CODE, "A" }, { BTN_B_CODE, "B" }, { BTN_X_CODE, "X" }, { BTN_Y_CODE, "Y" },
		{ BTN_L_CODE, "L1" }, { BTN_R_CODE, "R1" }, { BTN_L2_CODE, "L2" }, { BTN_R2_CODE, "R2" },
		{ BTN_SEL_CODE, "Select" }, { BTN_STA_CODE, "Start" }, { BTN_MNU_CODE, "Menu" },
		{ BTN_L3_CODE, "L3" }, { BTN_R3_CODE, "R3" },
	};
	int n = sizeof(B) / sizeof(*B), cols = 5;
	float gx = W * 0.014f, gy = H * 0.030f;
	float x0 = (W - (cols * chip_w + (cols - 1) * gx)) / 2.f, y0 = H * 0.17f;
	for (int i = 0; i < n; i++) {
		int on = B[i].code < (int)sizeof(held) && held[B[i].code];
		float x = x0 + (i % cols) * (chip_w + gx), y = y0 + (i / cols) * (chip_h + gy);
		if (on) tex_draw(tex_chip, x, y, chip_w, chip_h, SEL_R, SEL_G, SEL_B, 1.f);
		else tex_draw(tex_chip, x, y, chip_w, chip_h, 0.80f, 0.74f, 0.77f, 0.45f);
		text(B[i].name, 1, C_WHITE, x + chip_w / 2.f, y + (chip_h - TTF_FontHeight(f_med)) / 2.f, 1, 1.f);
	}
	text("Hold Select + Start to exit", 0, C_DIM, W / 2.f, H * 0.80f, 1, 1.f);
}

/* ------------------------------------------------------------- dialogs */

static void draw_confirm(void)
{
	fill_rect(0, 0, W, H, 0, 0, 0, 0.62f);
	float x = (W - dlg_w) / 2.f, y = (H - dlg_h) / 2.f;
	tex_draw(tex_dialog, x - dlg_pad, y - dlg_pad, dlg_w + 2 * dlg_pad, dlg_h + 2 * dlg_pad, 0.30f, 0.03f, 0.05f, 0.97f);
	text(confirm == 1 ? "Reboot" : "Shutdown", 2, C_WHITE, W / 2.f, y + dlg_h * 0.16f, 1, 1.f);
	text(confirm == 1 ? "Restart the device now?" : "Power the device off now?", 1, C_DIM,
	     W / 2.f, y + dlg_h * 0.48f, 1, 1.f);
	Hint h[] = { { "A", "Confirm" }, { "B", "Cancel" } };
	float size = TTF_FontHeight(f_small) * 1.15f, fw = 0;
	for (int i = 0; i < 2; i++) fw += size + W * 0.010f + text_w(h[i].label, 0) + (i ? 0 : W * 0.030f);
	float hx = (W - fw) / 2.f, hy = y + dlg_h * 0.76f;
	for (int i = 0; i < 2; i++) {
		SDL_Color dark = C_DARK;
		tex_draw(tex_disc, hx, hy, size, size, 1, 1, 1, 1);
		shadow_on = 0;
		text(h[i].glyph, 0, dark, hx + size / 2.f, hy + (size - TTF_FontHeight(f_small)) / 2.f, 1, 1.f);
		shadow_on = 1;
		hx += size + W * 0.010f;
		text(h[i].label, 0, C_WHITE, hx, hy + (size - TTF_FontHeight(f_small)) / 2.f, 0, 1.f);
		hx += text_w(h[i].label, 0) + W * 0.030f;
	}
}

static void do_power(int what)
{
	sync();
	if (what == 1) system("/sbin/reboot");
	else system("/sbin/poweroff");
}

/* -------------------------------------------------------------- frame */

static void draw_frame(float dt, float t, float fade)
{
	draw_background(t);
	draw_header(scr == S_MAIN ? NULL : screen_title());

	switch (scr) {
	case S_MAIN: {
		Hint h[] = { { "A", "Select" } };
		draw_main(dt);
		draw_footer(h, 1);
		break;
	}
	case S_TESTER: {
		Hint h[] = { { "B", "Back" } };
		draw_tester();
		draw_footer(h, 1);
		break;
	}
	case S_CFGPAGE: {
		Hint h[] = { { "B", "Back" } };
		draw_footer(h, 1);
		break;
	}
	default: {
		int act = 0;
		if (scr == S_SYSTEMS || scr == S_INFO || scr == S_CONFIG || scr == S_APPS || is_game_list()) act = 1;
		Hint h[3];
		int n = 0;
		if (act) { h[n].glyph = "A"; h[n++].label = scr == S_SYSTEMS || scr == S_INFO || scr == S_CONFIG ? "Select" : "Open"; }
		h[n].glyph = "B"; h[n++].label = "Back";
		if (is_game_list()) { h[n].glyph = "X"; h[n++].label = "Favourite"; }
		draw_list(dt);
		draw_footer(h, n);
		break;
	}
	}
	if (confirm) draw_confirm();
	if (fade > 0.f) fill_rect(0, 0, W, H, 0, 0, 0, fade);
}

static void handle_ok(int *quit)
{
	switch (scr) {
	case S_MAIN:
		switch (sel) {
		case 0: enter(S_SYSTEMS, 0); break;
		case 1: enter(S_FAVS, 0); break;
		case 2: enter(S_HIST, 0); break;
		case 3: enter(S_APPS, 0); break;
		case 4: enter(S_INFO, 0); break;
		case 5: enter(S_CONFIG, 0); break;
		case 6: confirm = 1; break;
		case 7: confirm = 2; break;
		}
		break;
	case S_SYSTEMS: if (nitems) enter(S_GAMES, items[sel].ref); break;
	case S_GAMES: case S_FAVS: case S_HIST:
		if (nitems) { launch_game(items[sel].ref); *quit = 1; }
		break;
	case S_APPS:
		if (nitems) { launch_entry("app", apps[items[sel].ref], NULL); *quit = 1; }
		break;
	case S_INFO:
		if (!nitems) break;
		if (INFO_TARGET[items[sel].ref] < 0) { *quit = 2; break; }   /* reload frontend */
		enter(INFO_TARGET[items[sel].ref], 0);
		break;
	case S_CONFIG: if (nitems) enter(S_CFGPAGE, items[sel].ref); break;
	}
}

int main(void)
{
	static const char *bold[] = { "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
				      "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", NULL };

	if (SDL_Init(SDL_INIT_VIDEO) < 0) {
		fprintf(stderr, "galla-ui: SDL_Init: %s\n", SDL_GetError());
		return 1;
	}
	if (TTF_Init() < 0) { fprintf(stderr, "galla-ui: TTF_Init failed\n"); return 1; }
	IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);

	win = SDL_CreateWindow("Galla", 0, 0, 0, 0, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_OPENGL);
	if (!win) { fprintf(stderr, "galla-ui: window: %s\n", SDL_GetError()); return 1; }
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!ren) { fprintf(stderr, "galla-ui: renderer: %s\n", SDL_GetError()); return 1; }
	SDL_GetRendererOutputSize(ren, &W, &H);
	SDL_ShowCursor(SDL_DISABLE);

#define OPEN(var, list, px) do { \
		for (const char *const *p_ = (list); *p_ && !(var); p_++) (var) = TTF_OpenFont(*p_, (px)); \
	} while (0)
	OPEN(f_small, bold, (int)(H * 0.034f));
	OPEN(f_med,   bold, (int)(H * 0.042f));
	OPEN(f_large, bold, (int)(H * 0.058f));
	OPEN(f_head,  bold, (int)(H * 0.050f));
	OPEN(f_card,  bold, (int)(H * 0.16f));
	if (!f_small || !f_med || !f_large || !f_head || !f_card) {
		fprintf(stderr, "galla-ui: fonts not found\n");
		return 1;
	}

	tile_w = (int)(W * 0.205f); tile_h = (int)(H * 0.295f);
	tile_pad = (int)(H * 0.045f);
	bar_w = 4 * tile_w + 3 * (int)(W * 0.018f); bar_h = (int)(H * 0.105f);
	row_w = (int)(W * 0.91f); row_h = (int)(H * 0.086f);
	dlg_w = (int)(W * 0.46f); dlg_h = (int)(H * 0.40f); dlg_pad = (int)(H * 0.03f);
	chip_w = (int)(W * 0.155f); chip_h = (int)(H * 0.085f);

	tex_tile        = bake_rr(tile_w, tile_h, tile_h * 0.11f, tile_pad, 0);
	tex_tile_shadow = bake_rr(tile_w, tile_h, tile_h * 0.11f, tile_pad, 1);
	tex_bar         = bake_rr(bar_w, bar_h, bar_h * 0.30f, 0, 0);
	tex_row         = bake_rr(row_w, row_h - (int)(H * 0.008f), (row_h - H * 0.008f) * 0.30f, 0, 0);
	tex_dialog      = bake_rr(dlg_w, dlg_h, dlg_h * 0.07f, dlg_pad, 0);
	tex_chip        = bake_rr(chip_w, chip_h, chip_h * 0.28f, 0, 0);
	tex_sq          = bake_rr(256, 256, 28, 48, 0);
	tex_sq_shadow   = bake_rr(256, 256, 28, 48, 1);
	tex_disc        = bake_round(64, 0);
	tex_glow        = bake_round(256, 1);
	{
		int isz = (int)(tile_h * 0.60f * 1.3f);
		for (int i = 0; i < ICON_COUNT; i++) tex_icon[i] = bake_icon(i, isz);
	}

	scan_input();
	scan_roms();
	update_battery(0);
	build();

	Uint32 prev = SDL_GetTicks();
	float t = 0, fade = 1.f;
	int quit = 0;
	for (;;) {
		SDL_Event e;
		while (SDL_PollEvent(&e))
			if (e.type == SDL_QUIT) goto out;

		Uint32 now = SDL_GetTicks();
		float dt = clampf((now - prev) / 1000.f, 0.001f, 0.1f);
		prev = now; t += dt;
		update_battery(now);

		if (!quit) {
			int act = poll_input(now);
			if (confirm) {
				if (act == A_OK) { do_power(confirm); confirm = 0; }
				else if (act == A_BACK) confirm = 0;
			} else if (scr == S_TESTER) {
				if (held[BTN_SEL_CODE] && held[BTN_STA_CODE]) { go_back(); memset(held, 0, sizeof(held)); }
			} else if (scr == S_MAIN) {
				if (act == A_LEFT)  sel = (sel + 7) % 8;
				else if (act == A_RIGHT) sel = (sel + 1) % 8;
				else if (act == A_UP || act == A_DOWN) sel = (sel + 4) % 8;
				else if (act == A_OK) handle_ok(&quit);
			} else {
				if (act == A_UP && nitems) sel = sel > 0 ? sel - 1 : nitems - 1;
				else if (act == A_DOWN && nitems) sel = sel + 1 < nitems ? sel + 1 : 0;
				else if (act == A_LEFT && nitems) sel = (int)fmaxf(0, sel - 6);
				else if (act == A_RIGHT && nitems) sel = (int)fminf(nitems - 1, sel + 6);
				else if (act == A_OK) handle_ok(&quit);
				else if (act == A_BACK) go_back();
				else if (act == A_X && is_game_list() && nitems) {
					int keep = sel;
					toggle_fav(games[items[sel].ref].path);
					build();
					sel = keep < nitems ? keep : (nitems ? nitems - 1 : 0);
				}
			}
		}

		if (fade > 0.f && !quit) fade = fmaxf(0.f, fade - dt * 3.f);
		if (quit) {
			fade += dt * 4.f;
			if (fade >= 1.f) break;
		}

		SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
		SDL_RenderClear(ren);
		draw_frame(dt, t, fade);
		SDL_RenderPresent(ren);
	}
out:
	free(games); free(items);
	SDL_DestroyRenderer(ren);
	SDL_DestroyWindow(win);
	TTF_Quit();
	SDL_Quit();
	return 0;
}
