/*
 * galla-ui - the Galla launcher.
 *
 * SDL2 (KMSDRM) cover-flow browser for Neo Geo Pocket / Color games.
 * Scans ROMS:/roms/ngp and ROMS:/roms/ngpc, lets you pick a game with the
 * D-pad, then writes /run/galla/launch and exits so galla-session can start
 * RetroArch. Input is read straight from evdev (the RG Rotate's buttons are
 * gpio-keys with standard BTN_* gamepad codes), so no SDL joystick mapping
 * is needed.
 *
 *   Left/Right  browse        Up/Down  switch system tab
 *   A/B/Start   play
 *
 * Optional cover art: ROMS:/galla/covers/<rom file name without extension>.png|jpg
 */
#define _GNU_SOURCE
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/input.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h> /* strcasecmp() */
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define ROMS_ROOT   "/mnt/ROMS"
#define STATUS_FILE "/run/galla/status"
#define LAUNCH_FILE "/run/galla/launch"
#define LAST_FILE   ROMS_ROOT "/galla/last"
#define COVER_DIR   ROMS_ROOT "/galla/covers"

enum { SYS_NGPC = 0, SYS_NGP = 1 };
static const char *SYS_DIR[]  = { "ngpc", "ngp" };
static const char *SYS_NAME[] = { "Neo Geo Pocket Color", "Neo Geo Pocket" };
static const char *SYS_TAG[]  = { "NGPC", "NGP" };
static const char *TABS[]     = { "ALL", "NGPC", "NGP" };
#define NTABS 3

typedef struct {
	char path[PATH_MAX];
	char title[160];
	char stem[160];
	int sys;
	float r, g, b;           /* card tint */
	SDL_Texture *art;
	int art_tried;
} Game;

static Game *games;
static int ngames, capgames;
static int *view, nview;
static int tab, sel;
static float scroll_pos;

static SDL_Window *win;
static SDL_Renderer *ren;
static int W, H;
static SDL_Texture *tex_card, *tex_shadow, *tex_glow;
static TTF_Font *f_small, *f_med, *f_large, *f_logo, *f_card;

/* ------------------------------------------------------------------ utils */
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static void hsv2rgb(float h, float s, float v, float *r, float *g, float *b)
{
	float c = v * s, hp = fmodf(h, 360.f) / 60.f;
	float x = c * (1.f - fabsf(fmodf(hp, 2.f) - 1.f)), m = v - c;
	float rr = 0, gg = 0, bb = 0;
	if (hp < 1) { rr = c; gg = x; }
	else if (hp < 2) { rr = x; gg = c; }
	else if (hp < 3) { gg = c; bb = x; }
	else if (hp < 4) { gg = x; bb = c; }
	else if (hp < 5) { rr = x; bb = c; }
	else { rr = c; bb = x; }
	*r = rr + m; *g = gg + m; *b = bb + m;
}

static unsigned hash_str(const char *s)
{
	unsigned h = 2166136261u;
	while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
	return h;
}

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

/* ------------------------------------------------------------- rom scan */
static int has_rom_ext(const char *name)
{
	static const char *ext[] = { ".ngp", ".ngc", ".ngpc", ".npc", ".zip" };
	const char *dot = strrchr(name, '.');
	if (!dot) return 0;
	for (size_t i = 0; i < sizeof(ext) / sizeof(*ext); i++)
		if (!strcasecmp(dot, ext[i])) return 1;
	return 0;
}

static int cmp_games(const void *a, const void *b)
{
	const Game *x = a, *y = b;
	return strcasecmp(x->title, y->title);
}

static void free_games(void)
{
	for (int i = 0; i < ngames; i++)
		if (games[i].art) SDL_DestroyTexture(games[i].art);
	free(games); free(view);
	games = NULL; view = NULL; ngames = capgames = nview = 0;
}

static void rebuild_view(void)
{
	free(view);
	view = calloc(ngames ? ngames : 1, sizeof(int));
	nview = 0;
	for (int i = 0; i < ngames; i++) {
		if (tab == 0 || (tab == 1 && games[i].sys == SYS_NGPC) ||
		    (tab == 2 && games[i].sys == SYS_NGP))
			view[nview++] = i;
	}
	if (sel >= nview) sel = nview ? nview - 1 : 0;
}

static void scan_roms(void)
{
	char cur[PATH_MAX] = "";
	if (nview) snprintf(cur, sizeof(cur), "%s", games[view[sel]].path);
	free_games();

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
			hsv2rgb((float)(hash_str(g->title) % 360), 0.55f, 0.85f, &g->r, &g->g, &g->b);
		}
		closedir(d);
	}
	if (ngames) qsort(games, ngames, sizeof(Game), cmp_games);
	rebuild_view();

	/* keep the same game selected after a rescan, else restore last played */
	if (!cur[0]) read_file(LAST_FILE, cur, sizeof(cur));
	size_t l = strlen(cur);
	while (l && (cur[l - 1] == '\n' || cur[l - 1] == '\r')) cur[--l] = 0;
	if (cur[0])
		for (int i = 0; i < nview; i++)
			if (!strcmp(games[view[i]].path, cur)) { sel = i; scroll_pos = (float)i; break; }
}

/* ------------------------------------------------------------ input (evdev) */
enum { A_NONE, A_LEFT, A_RIGHT, A_UP, A_DOWN, A_OK };
static int evfd[16], nevfd;
static Uint32 last_evscan;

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

static int poll_input(void)
{
	struct input_event ev;
	int act = A_NONE;
	if (!nevfd && SDL_GetTicks() - last_evscan > 2000) {
		last_evscan = SDL_GetTicks();
		scan_input();
	}
	for (int i = 0; i < nevfd; i++) {
		while (read(evfd[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
			if (ev.type != EV_KEY || ev.value == 0) continue;
			int rep = ev.value == 2;
			switch (ev.code) {
			case BTN_DPAD_LEFT:  case KEY_LEFT:  act = A_LEFT;  break;
			case BTN_DPAD_RIGHT: case KEY_RIGHT: act = A_RIGHT; break;
			case BTN_DPAD_UP:    case KEY_UP:    if (!rep) act = A_UP;   break;
			case BTN_DPAD_DOWN:  case KEY_DOWN:  if (!rep) act = A_DOWN; break;
			case BTN_SOUTH: case BTN_EAST: case BTN_START:
			case KEY_ENTER: case KEY_SPACE:
				if (!rep) act = A_OK;
				break;
			}
		}
	}
	return act;
}

/* ---------------------------------------------------------- baked textures */
static float sdf_rrect(float px, float py, float bx, float by, float r)
{
	float qx = fabsf(px) - bx + r, qy = fabsf(py) - by + r;
	float mx = qx > 0 ? qx : 0, my = qy > 0 ? qy : 0;
	return sqrtf(mx * mx + my * my) + fminf(fmaxf(qx, qy), 0.f) - r;
}

static SDL_Texture *bake(int size, int kind)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_RGBA32);
	Uint32 *px;
	SDL_Texture *t;
	if (!s) return NULL;
	px = s->pixels;
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++) {
			float fx = x + 0.5f - size / 2.f, fy = y + 0.5f - size / 2.f;
			float a = 0, v = 255;
			if (kind == 0) {            /* card: rounded square, vertical gradient */
				float d = sdf_rrect(fx, fy, size / 2.f, size / 2.f, size * 0.11f);
				a = clampf(0.5f - d, 0, 1);
				v = lerpf(255.f, 175.f, (float)y / size);
			} else if (kind == 1) {     /* soft shadow */
				float d = sdf_rrect(fx, fy, size * 0.36f, size * 0.36f, size * 0.10f);
				float k = clampf(1.f - fmaxf(d, 0.f) / (size * 0.14f), 0, 1);
				a = k * k * 0.60f;
				v = 0;
			} else {                    /* glow */
				float d = sqrtf(fx * fx + fy * fy) / (size / 2.f);
				float k = clampf(1.f - d, 0, 1);
				a = k * k;
			}
			Uint8 c = (Uint8)v, al = (Uint8)(a * 255.f);
			px[y * size + x] = SDL_MapRGBA(s->format, c, c, c, al);
		}
	t = SDL_CreateTextureFromSurface(ren, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

/* ------------------------------------------------------------------- text */
#define TC 256
static struct { char key[200]; Uint32 col; int font; SDL_Texture *t; int w, h; Uint32 used; } tc[TC];
static Uint32 tick;
static float text_scale = 1.f;

static TTF_Font *font_by_id(int id)
{
	switch (id) { case 0: return f_small; case 1: return f_med; case 2: return f_large;
		      case 3: return f_logo; default: return f_card; }
}

static void text(const char *s, int font, SDL_Color c, float x, float y, int align, float alpha)
{
	if (!s || !*s) return;
	Uint32 col = (c.r << 16) | (c.g << 8) | c.b;
	int slot = -1, oldest = 0;
	for (int i = 0; i < TC; i++) {
		if (tc[i].t && tc[i].font == font && tc[i].col == col && !strcmp(tc[i].key, s)) { slot = i; break; }
		if (tc[i].used < tc[oldest].used) oldest = i;
	}
	if (slot < 0) {
		SDL_Surface *surf = TTF_RenderUTF8_Blended(font_by_id(font), s, c);
		if (!surf) return;
		slot = oldest;
		if (tc[slot].t) SDL_DestroyTexture(tc[slot].t);
		tc[slot].t = SDL_CreateTextureFromSurface(ren, surf);
		tc[slot].w = surf->w; tc[slot].h = surf->h;
		tc[slot].font = font; tc[slot].col = col;
		snprintf(tc[slot].key, sizeof(tc[slot].key), "%s", s);
		SDL_FreeSurface(surf);
		if (!tc[slot].t) return;
	}
	tc[slot].used = ++tick;
	int w = (int)(tc[slot].w * text_scale), h = (int)(tc[slot].h * text_scale);
	SDL_Rect d = { (int)x - (align == 1 ? w / 2 : align == 2 ? w : 0), (int)y, w, h };
	SDL_SetTextureAlphaMod(tc[slot].t, (Uint8)(clampf(alpha, 0, 1) * 255));
	SDL_RenderCopy(ren, tc[slot].t, NULL, &d);
}

static int text_w(const char *s, int font)
{
	int w = 0, h = 0;
	TTF_SizeUTF8(font_by_id(font), s, &w, &h);
	return w;
}

/* ---------------------------------------------------------------- drawing */
static void fill_rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(ren, (Uint8)(r * 255), (Uint8)(g * 255), (Uint8)(b * 255), (Uint8)(a * 255));
	SDL_Rect rc = { (int)x, (int)y, (int)w, (int)h };
	SDL_RenderFillRect(ren, &rc);
}

static void pill(float x, float y, float w, float h, float r, float g, float b, float a)
{
	/* a rounded bar made from the card texture's corner-free middle: use a
	 * stretched card texture, which is fine for small decorative pills */
	SDL_Rect d = { (int)x, (int)y, (int)w, (int)h };
	SDL_SetTextureColorMod(tex_card, (Uint8)(r * 255), (Uint8)(g * 255), (Uint8)(b * 255));
	SDL_SetTextureAlphaMod(tex_card, (Uint8)(a * 255));
	SDL_RenderCopy(ren, tex_card, NULL, &d);
}

static void gradient_bg(float tr, float tg, float tb, float br, float bg, float bb)
{
	SDL_Vertex v[4];
	int idx[6] = { 0, 1, 2, 2, 1, 3 };
	float xs[4] = { 0, (float)W, 0, (float)W }, ys[4] = { 0, 0, (float)H, (float)H };
	for (int i = 0; i < 4; i++) {
		int top = i < 2;
		v[i].position.x = xs[i]; v[i].position.y = ys[i];
		v[i].color.r = (Uint8)((top ? tr : br) * 255);
		v[i].color.g = (Uint8)((top ? tg : bg) * 255);
		v[i].color.b = (Uint8)((top ? tb : bb) * 255);
		v[i].color.a = 255;
		v[i].tex_coord.x = v[i].tex_coord.y = 0;
	}
	SDL_RenderGeometry(ren, NULL, v, 4, idx, 6);
}

static void load_art(Game *g)
{
	static const char *exts[] = { "png", "jpg", "jpeg" };
	g->art_tried = 1;
	for (int i = 0; i < 3 && !g->art; i++) {
		char p[PATH_MAX + 64];
		snprintf(p, sizeof(p), COVER_DIR "/%s.%s", g->stem, exts[i]);
		if (access(p, R_OK)) continue;
		SDL_Surface *s = IMG_Load(p);
		if (!s) continue;
		g->art = SDL_CreateTextureFromSurface(ren, s);
		SDL_FreeSurface(s);
	}
}

static void initials(const char *title, char *out)
{
	int n = 0;
	int start = 1;
	for (const char *p = title; *p && n < 2; p++) {
		if (isalnum((unsigned char)*p)) {
			if (start) { out[n++] = (char)toupper((unsigned char)*p); start = 0; }
		} else start = 1;
	}
	if (!n) out[n++] = '?';
	out[n] = 0;
}

static void draw_card(Game *g, float cx, float cy, float size, float alpha, int selected)
{
	if (alpha <= 0.01f) return;
	/* shadow */
	SDL_Rect sh = { (int)(cx - size * 0.78f), (int)(cy - size * 0.70f + size * 0.10f),
			(int)(size * 1.56f), (int)(size * 1.56f) };
	SDL_SetTextureColorMod(tex_shadow, 0, 0, 0);
	SDL_SetTextureAlphaMod(tex_shadow, (Uint8)(alpha * 255));
	SDL_RenderCopy(ren, tex_shadow, NULL, &sh);

	SDL_Rect d = { (int)(cx - size / 2), (int)(cy - size / 2), (int)size, (int)size };
	SDL_SetTextureColorMod(tex_card, (Uint8)(g->r * 255), (Uint8)(g->g * 255), (Uint8)(g->b * 255));
	SDL_SetTextureAlphaMod(tex_card, (Uint8)(alpha * 255));
	SDL_RenderCopy(ren, tex_card, NULL, &d);

	if (!g->art_tried && alpha > 0.3f) load_art(g);
	if (g->art) {
		int tw, th;
		SDL_QueryTexture(g->art, NULL, NULL, &tw, &th);
		int side = tw < th ? tw : th;
		SDL_Rect src = { (tw - side) / 2, (th - side) / 2, side, side };
		int inset = (int)(size * 0.035f);
		SDL_Rect dst = { d.x + inset, d.y + inset, d.w - 2 * inset, d.h - 2 * inset };
		SDL_SetTextureAlphaMod(g->art, (Uint8)(alpha * 255));
		SDL_RenderCopy(ren, g->art, &src, &dst);
	} else {
		char ini[4];
		SDL_Color fg = { 255, 255, 255, 255 };
		initials(g->title, ini);
		/* big initials; the font is sized for the selected card, so scale it */
		text_scale = size / (fminf(W, H) * 0.46f);
		text(ini, 4, fg, cx, cy - TTF_FontHeight(f_card) * text_scale * 0.5f, 1, alpha * 0.92f);
		text_scale = 1.f;
		/* system badge */
		const char *tag = SYS_TAG[g->sys];
		int tw = text_w(tag, 0) + (int)(size * 0.10f);
		int th = TTF_FontHeight(f_small) + 4;
		pill(d.x + size * 0.06f, d.y + size * 0.06f, tw, th, 0.f, 0.f, 0.f, alpha * 0.35f);
		text(tag, 0, fg, d.x + size * 0.06f + tw / 2, d.y + size * 0.06f + 1, 1, alpha);
	}
	if (selected) {
		/* subtle highlight rim */
		SDL_Rect r = { d.x - 3, d.y - 3, d.w + 6, d.h + 6 };
		SDL_SetTextureColorMod(tex_card, 255, 255, 255);
		SDL_SetTextureAlphaMod(tex_card, (Uint8)(alpha * 60));
		SDL_RenderCopy(ren, tex_card, NULL, &r);
	}
}

static int cmp_desc_f(const void *a, const void *b)
{
	float x = ((const float *)a)[1], y = ((const float *)b)[1];
	return x < y ? 1 : x > y ? -1 : 0;
}

/* ------------------------------------------------------------------- main */
static float bg_t[3] = { 0.10f, 0.10f, 0.14f }, bg_b[3] = { 0.03f, 0.03f, 0.06f };
static float accent[3] = { 0.55f, 0.80f, 1.0f };

static void draw_frame(float dt, float t, float fade)
{
	/* ---- target colours from the selected game */
	float tt[3] = { 0.10f, 0.10f, 0.14f }, tb[3] = { 0.03f, 0.03f, 0.06f }, ta[3] = { 0.55f, 0.80f, 1.0f };
	if (nview) {
		Game *g = &games[view[sel]];
		tt[0] = g->r * 0.38f; tt[1] = g->g * 0.38f; tt[2] = g->b * 0.38f;
		tb[0] = g->r * 0.07f; tb[1] = g->g * 0.07f; tb[2] = g->b * 0.07f;
		ta[0] = lerpf(g->r, 1, 0.35f); ta[1] = lerpf(g->g, 1, 0.35f); ta[2] = lerpf(g->b, 1, 0.35f);
	}
	float k = 1.f - expf(-dt * 4.f);
	for (int i = 0; i < 3; i++) {
		bg_t[i] = lerpf(bg_t[i], tt[i], k);
		bg_b[i] = lerpf(bg_b[i], tb[i], k);
		accent[i] = lerpf(accent[i], ta[i], k);
	}
	gradient_bg(bg_t[0], bg_t[1], bg_t[2], bg_b[0], bg_b[1], bg_b[2]);

	/* ---- drifting glow blobs */
	for (int i = 0; i < 3; i++) {
		float sz = H * (0.9f + 0.25f * i);
		float gx = W * (0.5f + 0.38f * sinf(t * (0.13f + 0.05f * i) + i * 2.1f));
		float gy = H * (0.45f + 0.25f * cosf(t * (0.11f + 0.04f * i) + i));
		SDL_Rect d = { (int)(gx - sz / 2), (int)(gy - sz / 2), (int)sz, (int)sz };
		SDL_SetTextureColorMod(tex_glow, (Uint8)(accent[0] * 255), (Uint8)(accent[1] * 255), (Uint8)(accent[2] * 255));
		SDL_SetTextureAlphaMod(tex_glow, 38);
		SDL_RenderCopy(ren, tex_glow, NULL, &d);
	}

	SDL_Color fg = { 255, 255, 255, 255 };
	SDL_Color dim = { 200, 205, 220, 255 };
	SDL_Color dark = { 15, 15, 25, 255 };
	SDL_Color acc = { (Uint8)(accent[0] * 255), (Uint8)(accent[1] * 255), (Uint8)(accent[2] * 255), 255 };

	/* ---- header: wordmark + tabs */
	text("G A L L A", 3, acc, W * 0.06f, H * 0.035f, 0, 1.f);
	{
		float x = W - W * 0.06f;
		for (int i = NTABS - 1; i >= 0; i--) {
			int tw = text_w(TABS[i], 0) + (int)(W * 0.045f);
			int th = TTF_FontHeight(f_small) + (int)(H * 0.014f);
			x -= tw;
			float y = H * 0.045f;
			if (i == tab) {
				pill(x, y, tw, th, accent[0], accent[1], accent[2], 0.95f);
				text(TABS[i], 0, dark, x + tw / 2.f, y + H * 0.007f, 1, 1.f);
			} else {
				pill(x, y, tw, th, 1.f, 1.f, 1.f, 0.10f);
				text(TABS[i], 0, dim, x + tw / 2.f, y + H * 0.007f, 1, 0.8f);
			}
			x -= W * 0.012f;
		}
	}

	if (!nview) {
		char st[256] = "";
		read_file(STATUS_FILE, st, sizeof(st));
		char *nl = strchr(st, '\n'); if (nl) *nl = 0;
		float pulse = 0.65f + 0.35f * sinf(t * 2.f);
		if (!strncmp(st, "no-sd", 5)) {
			text("No Galla SD card found", 2, fg, W / 2.f, H * 0.38f, 1, 1.f);
			text("Boot from the Galla microSD to store games.", 1, dim, W / 2.f, H * 0.50f, 1, pulse);
		} else if (!strncmp(st, "error", 5)) {
			text("SD card setup problem", 2, fg, W / 2.f, H * 0.34f, 1, 1.f);
			text(st, 0, dim, W / 2.f, H * 0.46f, 1, 0.9f);
		} else {
			text(strncmp(st, "created", 7) ? "No games yet" : "Your ROMS partition is ready", 2, fg, W / 2.f, H * 0.33f, 1, 1.f);
			text("Put your games on the SD card's ROMS drive:", 1, dim, W / 2.f, H * 0.46f, 1, 0.9f);
			text("ROMS:/roms/ngpc    ROMS:/roms/ngp", 1, acc, W / 2.f, H * 0.54f, 1, 1.f);
			text(".ngp  .ngc  .ngpc  .zip", 0, dim, W / 2.f, H * 0.62f, 1, pulse);
		}
	} else {
		/* ---- carousel */
		float order[64][2];
		int cnt = 0;
		for (int i = 0; i < nview && cnt < 64; i++) {
			float d = (float)i - scroll_pos;
			if (fabsf(d) > 3.2f) continue;
			order[cnt][0] = (float)i; order[cnt][1] = fabsf(d); cnt++;
		}
		qsort(order, cnt, sizeof(order[0]), cmp_desc_f);
		float base = fminf(W, H) * 0.46f, cy = H * 0.46f;
		for (int c = 0; c < cnt; c++) {
			int i = (int)order[c][0];
			float d = (float)i - scroll_pos, ad = fabsf(d);
			float sc = ad < 1.f ? lerpf(1.f, 0.62f, ad) : 0.62f - 0.10f * (ad - 1.f);
			float x = W / 2.f + (d < 0 ? -1.f : 1.f) *
				  (fminf(ad, 1.f) * W * 0.34f + fmaxf(ad - 1.f, 0.f) * W * 0.21f);
			float al = ad < 1.f ? lerpf(1.f, 0.55f, ad) : clampf(0.55f - 0.30f * (ad - 1.f), 0, 1);
			float lift = (1.f - clampf(ad, 0, 1)) * H * 0.012f * sinf(t * 1.6f);
			draw_card(&games[view[i]], x, cy - lift, base * clampf(sc, 0.3f, 1.f), al, ad < 0.5f);
		}

		/* ---- selected title */
		Game *g = &games[view[sel]];
		float ta2 = 1.f - clampf(fabsf((float)sel - scroll_pos) * 2.f, 0, 1);
		int tf = text_w(g->title, 2) > W * 0.9f ? 1 : 2;
		text(g->title, tf, fg, W / 2.f, H * 0.72f, 1, ta2);
		char sub[200];
		snprintf(sub, sizeof(sub), "%s   \xE2\x80\xA2   %d / %d", SYS_NAME[g->sys], sel + 1, nview);
		text(sub, 0, dim, W / 2.f, H * 0.72f + TTF_FontHeight(font_by_id(tf)) + H * 0.01f, 1, ta2 * 0.9f);
	}

	/* ---- footer hints */
	{
		float y = H - TTF_FontHeight(f_small) - H * 0.03f;
		pill(W * 0.06f, y - H * 0.012f, W * 0.88f, TTF_FontHeight(f_small) + H * 0.024f, 0.f, 0.f, 0.f, 0.28f);
		text("\xE2\x97\x80 \xE2\x96\xB6  Browse", 0, dim, W * 0.10f, y, 0, 0.95f);
		text("\xE2\x96\xB2 \xE2\x96\xBC  System", 0, dim, W / 2.f, y, 1, 0.95f);
		text("A  Play", 0, acc, W * 0.90f, y, 2, 1.f);
	}

	if (fade > 0.f) fill_rect(0, 0, W, H, 0, 0, 0, fade);
}

static TTF_Font *open_font(const char *const *paths, int px)
{
	for (; *paths; paths++) {
		TTF_Font *f = TTF_OpenFont(*paths, px);
		if (f) return f;
	}
	return NULL;
}

static void launch(Game *g)
{
	mkdir("/run/galla", 0755);
	FILE *f = fopen(LAUNCH_FILE, "w");
	if (f) { fprintf(f, "%s\n%s\n", SYS_DIR[g->sys], g->path); fclose(f); }
	f = fopen(LAST_FILE, "w");
	if (f) { fprintf(f, "%s\n", g->path); fclose(f); }
}

int main(void)
{
	static const char *reg[]  = { "/usr/share/fonts/dejavu/DejaVuSans.ttf",
				      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", NULL };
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

	f_small = open_font(reg,  (int)(H * 0.030f));
	f_med   = open_font(reg,  (int)(H * 0.045f));
	f_large = open_font(bold, (int)(H * 0.062f));
	f_logo  = open_font(bold, (int)(H * 0.038f));
	f_card  = open_font(bold, (int)(H * 0.16f));
	if (!f_small || !f_med || !f_large || !f_logo || !f_card) {
		fprintf(stderr, "galla-ui: fonts not found\n");
		return 1;
	}
	tex_card = bake(256, 0);
	tex_shadow = bake(256, 1);
	tex_glow = bake(256, 2);

	scan_input();
	scan_roms();
	scroll_pos = (float)sel;

	Uint32 prev = SDL_GetTicks(), rescan = prev;
	float t = 0, fade = 1.f;
	int launching = 0;
	for (;;) {
		SDL_Event e;
		while (SDL_PollEvent(&e))
			if (e.type == SDL_QUIT) goto out;

		Uint32 now = SDL_GetTicks();
		float dt = clampf((now - prev) / 1000.f, 0.001f, 0.1f);
		prev = now; t += dt;

		if (!launching) {
			int act = poll_input();
			if (act == A_LEFT && sel > 0) sel--;
			else if (act == A_RIGHT && sel + 1 < nview) sel++;
			else if (act == A_UP || act == A_DOWN) {
				tab = (tab + (act == A_DOWN ? 1 : NTABS - 1)) % NTABS;
				rebuild_view();
				sel = 0;
				scroll_pos = 0;
			} else if (act == A_OK && nview) launching = 1;

			if (!nview && now - rescan > 3000) { rescan = now; scan_roms(); }
		}

		scroll_pos += ((float)sel - scroll_pos) * (1.f - expf(-dt * 11.f));
		if (fade > 0.f && !launching) fade = fmaxf(0.f, fade - dt * 3.f);   /* fade in */
		if (launching) {
			fade += dt * 4.f;
			if (fade >= 1.f) { launch(&games[view[sel]]); break; }
		}

		SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
		SDL_RenderClear(ren);
		draw_frame(dt, t, fade);
		SDL_RenderPresent(ren);
	}
out:
	free_games();
	SDL_DestroyRenderer(ren);
	SDL_DestroyWindow(win);
	TTF_Quit();
	SDL_Quit();
	return 0;
}
