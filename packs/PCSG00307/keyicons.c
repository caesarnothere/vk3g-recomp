/* VK3: the keys of the player's own bindings in place of the Vita buttons (stage 3, key icons).
 *
 * The menus' help bar (the 7 plates at the bottom: D-pad, L/R, ○, ×, △, □, SELECT, then the label the game writes) draws
 * its button pictures from one texture atlas, GxArchivedFile010.dat #147 (#146: the same with every icon dimmed, for the
 * slots a screen leaves empty). This file redraws both atlases from the player's dump: the plates as they are, each Vita
 * icon wiped and the keys bound to that button drawn there instead -- Xelu's light keyboard and mouse prompts (CC0,
 * keyicons_xelu.h; a key the pack lacks: its blank key with the name in the pack's own letters). They go to the GPU as run-time
 * texture replacements (runtime patch 0008: texpack_dyn_set), at the render scale, and are redrawn when the bindings
 * change; a key set that needs more room than the Vita icon had pushes that slot's label right (hooks.c vk3_helpbar).
 * The device last used picks the keys: the keyboard's, the mouse's (○ and × as its buttons, if bound), or the gamepad's
 * -- the game's own Vita icons (the replacements taken away).
 * Nothing of the game ships: the atlases and the font are read from the dump at run time. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "keyicons_xelu.h"
extern int vk3_ja;   /* hooks.c: the game in Japanese */
const char *vk3_ui(const char *key);   /* our own interface words in the active translation (wheels.c) */

typedef struct { unsigned code; int page, x, y, w, h; float lsb, top, adv; } OverlayGlyph;   /* runtime game_art.h */
int vk3_font_get(const OverlayGlyph **g, int *n, const unsigned char **pages);                /* wheels.c */
unsigned char *vk3_dump_bc3(const char *arc, int idx, int w, int h, uint64_t *hash);         /* wheels.c */
const char *vk3_bind_by_name(const char *action, char *buf, size_t n);                      /* hooks.c */
int texpack_dyn_set(uint64_t hash, const uint8_t *rgba, uint32_t w, uint32_t h);            /* runtime patch 0008 */
int gfx_gpu_render_scale(void);

/* ---- pictures: premultiplied float RGBA ---- */
typedef struct { int w, h; float *p; } Img;
static Img img_new(int w, int h) { Img m = { w, h, calloc((size_t)w * h * 4, sizeof(float)) }; return m; }
static void img_free(Img *m) { free(m->p); m->p = NULL; }
static Img img_from_rgba(const unsigned char *px, int w, int h) {
	Img m = img_new(w, h);
	for (size_t i = 0; m.p && i < (size_t)w * h; i++) { const float a = px[4 * i + 3] / 255.0f; for (int c = 0; c < 3; c++) m.p[4 * i + c] = px[4 * i + c] / 255.0f * a; m.p[4 * i + 3] = a; }
	return m;
}
static unsigned char *img_to_rgba(const Img *m) {
	unsigned char *o = malloc((size_t)m->w * m->h * 4);
	for (size_t i = 0; o && i < (size_t)m->w * m->h; i++) {
		const float a = m->p[4 * i + 3];
		for (int c = 0; c < 3; c++) { float v = a > 1e-6f ? m->p[4 * i + c] / a : 0; o[4 * i + c] = (unsigned char)(v < 0 ? 0 : v > 1 ? 255 : v * 255 + 0.5f); }
		o[4 * i + 3] = (unsigned char)(a < 0 ? 0 : a > 1 ? 255 : a * 255 + 0.5f);
	}
	return o;
}
static Img img_png(const unsigned char *png, unsigned len) {
	Img m = { 0 };
	SDL_IOStream *io = SDL_IOFromConstMem(png, len);
	SDL_Surface *sf = io ? SDL_LoadPNG_IO(io, true) : NULL;
	SDL_Surface *rgba = sf ? SDL_ConvertSurface(sf, SDL_PIXELFORMAT_ABGR8888) : NULL;
	if (sf) SDL_DestroySurface(sf);
	if (rgba) {
		unsigned char *px = malloc((size_t)rgba->w * rgba->h * 4);
		for (int y = 0; px && y < rgba->h; y++) memcpy(px + (size_t)4 * rgba->w * y, (unsigned char *)rgba->pixels + (size_t)rgba->pitch * y, (size_t)4 * rgba->w);
		if (px) { m = img_from_rgba(px, rgba->w, rgba->h); free(px); }
		SDL_DestroySurface(rgba);
	}
	return m;
}
/* resampling, one axis at a time: Catmull-Rom (bicubic), its support widened by the reduction when shrinking (as Pillow's) */
static float cubic(float x) { x = fabsf(x); return x < 1 ? (1.5f * x - 2.5f) * x * x + 1 : x < 2 ? ((-0.5f * x + 2.5f) * x - 4) * x + 2 : 0; }
static void resample_axis(const float *src, int sn, int stride_s, int lines, int line_s, float *dst, int dn, int stride_d, int line_d) {
	const float scale = (float)sn / dn, fs = scale > 1 ? scale : 1, support = 2 * fs;
	float *w = malloc(sizeof(float) * ((size_t)ceilf(2 * support) + 4));
	for (int o = 0; o < dn; o++) {
		const float c = (o + 0.5f) * scale;
		int lo = (int)floorf(c - support), hi = (int)ceilf(c + support); if (lo < 0) lo = 0; if (hi > sn) hi = sn;
		float tot = 0; for (int i = lo; i < hi; i++) tot += w[i - lo] = cubic((i + 0.5f - c) / fs);
		if (tot == 0) tot = 1;
		for (int l = 0; l < lines; l++) {
			float acc[4] = {0, 0, 0, 0};
			for (int i = lo; i < hi; i++) { const float *s = src + (size_t)l * line_s + (size_t)i * stride_s; for (int k = 0; k < 4; k++) acc[k] += s[k] * w[i - lo]; }
			float *d = dst + (size_t)l * line_d + (size_t)o * stride_d;
			for (int k = 0; k < 4; k++) { float v = acc[k] / tot; d[k] = v < 0 ? 0 : v; }
			if (d[3] > 1) d[3] = 1;
			for (int k = 0; k < 3; k++) if (d[k] > d[3]) d[k] = d[3];
		}
	}
	free(w);
}
static Img img_resize(const Img *s, int w, int h) {
	Img t = img_new(w, s->h), o = img_new(w, h);
	resample_axis(s->p, s->w, 4, s->h, 4 * s->w, t.p, w, 4, 4 * w);
	resample_axis(t.p, s->h, 4 * w, w, 4, o.p, h, 4 * w, 4);
	img_free(&t); return o;
}
static void img_over(Img *d, const Img *s, int x0, int y0, float dim) {   /* s over d at (x0, y0); dim scales s's colour */
	for (int y = 0; y < s->h; y++) {
		const int Y = y0 + y; if (Y < 0 || Y >= d->h) continue;
		for (int x = 0; x < s->w; x++) {
			const int X = x0 + x; if (X < 0 || X >= d->w) continue;
			const float *a = s->p + 4 * ((size_t)y * s->w + x); float *b = d->p + 4 * ((size_t)Y * d->w + X);
			for (int k = 0; k < 3; k++) b[k] = a[k] * dim + b[k] * (1 - a[3]);
			b[3] = a[3] + b[3] * (1 - a[3]);
		}
	}
}

/* ---- the keys ---- */
#define NXELU (sizeof xelu_icons / sizeof xelu_icons[0])
static Img icon_cache[NXELU];
static const Img *xelu(const char *name) {
	for (size_t i = 0; i < NXELU; i++)
		if (!strcmp(xelu_icons[i].name, name)) { if (!icon_cache[i].p) icon_cache[i] = img_png(xelu_icons[i].png, xelu_icons[i].len); return icon_cache[i].p ? &icon_cache[i] : NULL; }
	return NULL;
}
/* a binding (the setting's text: SDL's key names, "Mouse Left" ...) -> the pack's icon, NULL: none in the pack */
static const char *xelu_name(const char *b) {
	static char one[2];
	if (!strncmp(b, "Pad ", 4)) return b + 4;   /* (a gamepad's button: act_bind) */
	if (strlen(b) == 1 && ((b[0] >= 'A' && b[0] <= 'Z') || (b[0] >= '0' && b[0] <= '9'))) { one[0] = b[0]; one[1] = 0; return one; }
	if (b[0] == 'F' && b[1] >= '1' && b[1] <= '9' && (!b[2] || (b[1] == '1' && b[2] >= '0' && b[2] <= '2' && !b[3]))) return b;
	static const char *const map[][2] = {
		{"Up", "Arrow_Up"}, {"Down", "Arrow_Down"}, {"Left", "Arrow_Left"}, {"Right", "Arrow_Right"},
		{"Space", "Space"}, {"Return", "Enter_Alt"}, {"Escape", "Esc"}, {"Tab", "Tab"}, {"Backspace", "Backspace"},
		{"Left Shift", "Shift"}, {"Right Shift", "Shift"}, {"Left Ctrl", "Ctrl"}, {"Right Ctrl", "Ctrl"}, {"Left Alt", "Alt"}, {"Right Alt", "Alt"},
		{"Left GUI", "Win"}, {"Right GUI", "Win"}, {"Delete", "Del"}, {"Insert", "Insert"}, {"Home", "Home"}, {"End", "End"},
		{"PageUp", "Page_Up"}, {"PageDown", "Page_Down"}, {"CapsLock", "Caps_Lock"}, {"Numlock", "Num_Lock"}, {"PrintScreen", "Print_Screen"},
		{"-", "Minus"}, {"=", "Plus"}, {"[", "Bracket_Left"}, {"]", "Bracket_Right"}, {";", "Semicolon"}, {"'", "Quote"}, {"`", "Tilda"},
		{"\\", "Slash"}, {"/", "Question"}, {"Keypad *", "Asterisk"},
		{"Mouse Left", "Mouse_Left"}, {"Mouse Right", "Mouse_Right"}, {"Mouse Middle", "Mouse_Middle"}, {"Mouse Simple", "Mouse_Simple"},
		{"Wheel Up", "Wheel_Up"}, {"Wheel Down", "Wheel_Down"},   /* (made from the pack's mouse and arrow: keyicons_h.py) */
	};
	for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (!strcmp(b, map[i][0])) return map[i][1];
	return NULL;
}
static const OverlayGlyph *glyph(const OverlayGlyph *g, int n, unsigned code) { for (int i = 0; i < n; i++) if (g[i].code == code) return &g[i]; return NULL; }
static unsigned u8next(const char **s) {   /* the next character of a UTF-8 text */
	const unsigned char *p = (const unsigned char *)*s; unsigned c = *p; const int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
	if (n) c &= 0x3f >> n;
	for (int i = 1; i <= n; i++) { if ((p[i] & 0xc0) != 0x80) { *s += i; return '?'; } c = c << 6 | (p[i] & 0x3f); }
	*s += n + 1; return c;
}
/* the pack's letters (keyicons_xelu.h: each glyph's coverage, its top in a XELU_KEY_H tall key) */
#define NGLYPH (sizeof xelu_glyphs / sizeof xelu_glyphs[0])
static Img glyph_cache[NGLYPH];
static int xglyph(char c) {
	for (size_t i = 0; i < NGLYPH; i++) if (xelu_glyphs[i].c == c) { if (!glyph_cache[i].p) glyph_cache[i] = img_png(xelu_glyphs[i].png, xelu_glyphs[i].len); return glyph_cache[i].p ? (int)i : -1; }
	return -1;
}
/* a key's name as its cap shows it: SDL's name in capitals, the keypad's as NUM */
static void cap_text(const char *b, char *o, size_t n) {
	size_t k = 0;
	if (!strncmp(b, "Keypad ", 7)) { snprintf(o, n, "NUM "); k = 4; b += 7; }
	for (; *b && k + 1 < n; b++) o[k++] = (char)(*b >= 'a' && *b <= 'z' ? *b - 32 : *b);
	o[k] = 0;
}
/* a key the pack lacks: its blank key with the name on it in the pack's own letters (the game's font for a character the
 * pack has none of), the ink colour of the pack's (65 on a 245 face) */
/* the blank key drawn w px wide, h tall: its rounded ends kept, its middle stretched (a long name keeps its letters' size) */
static Img key_stretched(const Img *b, int w, int h) {
	const float S = (float)h / b->h; const int bw = (int)lroundf(b->w * S);
	Img k = img_resize(b, bw, h);
	if (w <= bw) return k;
	const int e = h / 2 < bw / 2 ? h / 2 : bw / 2;   /* each end: half the key's height */
	Img o = img_new(w, h);
	for (int y = 0; y < h; y++) {
		memcpy(o.p + 4 * ((size_t)y * w), k.p + 4 * ((size_t)y * bw), sizeof(float) * 4 * e);
		memcpy(o.p + 4 * ((size_t)y * w + w - e), k.p + 4 * ((size_t)y * bw + bw - e), sizeof(float) * 4 * e);
		for (int x = e; x < w - e; x++) memcpy(o.p + 4 * ((size_t)y * w + x), k.p + 4 * ((size_t)y * bw + bw / 2), sizeof(float) * 4);
	}
	img_free(&k); return o;
}
static Img text_key(const char *bind, int h) {
	char s[48]; cap_text(bind, s, sizeof s);
	const OverlayGlyph *g = NULL; int n = 0; const unsigned char *pages = NULL; Img none = { 0 };
	const int have_font = vk3_font_get(&g, &n, &pages);
	/* the text's width in the pack's key pixels at full size (a single letter's): glyphs, a gap of 3 between, a space 10 */
	float tw = 0; int nch = 0;
	for (const char *c = s; *c; c++, nch++) {
		const int gi = xglyph(*c);
		if (*c == ' ') tw += 10; else if (gi >= 0) tw += glyph_cache[gi].w; else { const OverlayGlyph *q = have_font ? glyph(g, n, (unsigned char)*c) : NULL; tw += q ? q->adv * 25.0f / 22.0f : 10; }
		if (c[1]) tw += 3;
	}
	float f = nch > 1 ? 0.72f : 1.0f;   /* several letters: smaller, as the pack's own Ctrl / Shift */
	const Img *blank = xelu(tw * f <= 52 ? "Blank_Normal" : "Blank_Wide");
	if (!blank) return none;
	const float S = (float)h / blank->h;   /* the blank's pixels -> ours */
	/* the letters fill ~68 % of the key's face; a long name (NUM ENTER, MOUSE X1) makes them smaller down to 0.5 of a single
	 * letter's, then the key grows longer instead (the letters stay readable: before, NUM ENTER shrank to 0.38) */
	int kw = (int)lroundf(blank->w * S);
	if (tw * f * blank->h / XELU_KEY_H > 0.68f * blank->w) {
		f = 0.68f * blank->w * XELU_KEY_H / (tw * blank->h);
		if (f < 0.5f) { f = 0.5f; kw = (int)lroundf(tw * f * S * blank->h / XELU_KEY_H / 0.68f); }
	}
	Img k = key_stretched(blank, kw, h);
	const float u = f * S * blank->h / XELU_KEY_H;   /* a glyph pixel -> ours */
	const float cy = 0.507f * h;                     /* the face's middle (the pack's letters: 36.5 of 72) */
	float pen = (k.w - tw * u) / 2;
	for (const char *c = s; *c; c++) {
		const int gi = xglyph(*c);
		if (*c == ' ') pen += 10 * u;
		else if (gi >= 0) {
			const Img *G = &glyph_cache[gi];
			const int gw = (int)lroundf(G->w * u) > 0 ? (int)lroundf(G->w * u) : 1, gh = (int)lroundf(G->h * u) > 0 ? (int)lroundf(G->h * u) : 1;
			Img r = img_resize(G, gw, gh);
			const int x0 = (int)lroundf(pen), y0 = (int)lroundf(cy + (xelu_glyphs[gi].top - 36.5f) * u);
			for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) {
				const int X = x0 + x, Y = y0 + y; if (X < 0 || Y < 0 || X >= k.w || Y >= k.h) continue;
				const float cov = fminf(1, r.p[4 * ((size_t)y * gw + x)]); if (cov <= 0) continue;
				float *d = k.p + 4 * ((size_t)Y * k.w + X); const float ink = 65 / 255.0f * d[3];
				for (int c2 = 0; c2 < 3; c2++) d[c2] = d[c2] * (1 - cov) + ink * cov;
			}
			img_free(&r); pen += G->w * u;
		} else if (have_font) {   /* the game's font: its 1-bit glyph box-filtered, its cap matched to the pack's (25 px) */
			const OverlayGlyph *q = glyph(g, n, (unsigned char)*c);
			if (q) {
				const float sc = u * 25.0f / 22.0f; const unsigned char *pg = pages + (size_t)q->page * 512 * 512;
				const float gx0 = pen + q->lsb * sc, gy0 = cy + 12.5f * u - q->top * sc;
				for (int y = (int)floorf(gy0); y < (int)ceilf(gy0 + q->h * sc) && y < k.h; y++) for (int x = (int)floorf(gx0); x < (int)ceilf(gx0 + q->w * sc) && x < k.w; x++) {
					if (x < 0 || y < 0) continue;
					const float u0 = (x - gx0) / sc, u1 = (x + 1 - gx0) / sc, v0 = (y - gy0) / sc, v1 = (y + 1 - gy0) / sc;
					float cov = 0, area = 0;
					for (int py = (int)floorf(v0); py < (int)ceilf(v1); py++) for (int px = (int)floorf(u0); px < (int)ceilf(u1); px++) {
						const float ox = fminf(u1, px + 1) - fmaxf(u0, px), oy = fminf(v1, py + 1) - fmaxf(v0, py); if (ox <= 0 || oy <= 0) continue;
						area += ox * oy;
						if (px >= 0 && py >= 0 && px < q->w && py < q->h) cov += pg[(size_t)(q->y + py) * 512 + q->x + px] / 255.0f * ox * oy;
					}
					if (area <= 0 || (cov /= area) <= 0) continue;
					float *d = k.p + 4 * ((size_t)y * k.w + x); const float ink = 65 / 255.0f * d[3];
					for (int c2 = 0; c2 < 3; c2++) d[c2] = d[c2] * (1 - cov) + ink * cov;
				}
				pen += q->adv * sc;
			} else pen += 10 * u;
		} else pen += 10 * u;
		if (c[1]) pen += 3 * u;
	}
	return k;
}
static Img key_img(const char *bind, int h) {   /* a binding at height h px */
	const char *nm = xelu_name(bind); const Img *x = nm ? xelu(nm) : NULL;
	if (x) return img_resize(x, (int)lroundf((float)x->w * h / x->h), h);
	return text_key(!strncmp(bind, "Pad ", 4) ? "HOME" : bind, h);   /* (a pad's Guide without a picture) */
}


/* a binding's key as an overlay image (wheels.c: the key on each cell of the wheels), 64 px tall, the same icon as
 * everywhere else; once per binding. 0: unbound */
int overlay_image_add(const unsigned char *rgba, int w, int h);
int vk3_key_overlay(const char *bind, int *w, int *h) {
	static struct { char b[48]; int id, w, h; } c[64]; static int n;
	if (!bind || !*bind || !strcmp(bind, "none")) return 0;
	for (int i = 0; i < n; i++) if (!strcmp(c[i].b, bind)) { *w = c[i].w; *h = c[i].h; return c[i].id; }
	Img k = key_img(bind, 64); if (!k.p) return 0;
	unsigned char *px = img_to_rgba(&k); const int id = overlay_image_add(px, k.w, k.h); free(px);
	*w = k.w; *h = k.h; img_free(&k);
	if (id && n < 64) { snprintf(c[n].b, sizeof c[n].b, "%s", bind); c[n].id = id; c[n].w = *w; c[n].h = *h; n++; }
	return id;
}

/* ---- a gamepad's buttons: the original controls, each Vita button shown as the pad's button that is bound to it (F10 ->
 * Controls, pad_bind_*), by the kind of pad (pad_fam: the runtime's pad_family.h -- PlayStation, Xbox, Steam Deck, Nintendo).
 * A binding's text is "Pad XB_south": the icon's name in keyicons_xelu.h ---- */
int settings_str_c(const char *key, const char *def, char *buf, int n);   /* hooks.c: the runtime's settings_str */
int pad_bind_default_swapped(int padb, int swapped); const char *pad_bind_button_name(int button);   /* runtime pad_bind.c */
static int icon_pad, pad_fam;   /* what is being drawn: a gamepad's icons; its family */
void vk3_keyicons_pad_family(int fam) { pad_fam = fam >= 0 && fam < 4 ? fam : 0; }
static const char *const pad_vita[17] = {"cross", "circle", "square", "triangle", "start", "select", "up", "down", "left", "right", "l3", "r3", "l", "r", "l2", "r2", "ps"};   /* (PADB_ order) */
static const char *const pad_fams[4] = {"PS", "XB", "SD", "NS"};
/* the pad's button bound to a Vita button, by the runtime's rules (window.c pad_reload): "south" ..., "" unbound */
static const char *pad_button(int padb, char *buf, int n) {
	char key[32], sb[16]; snprintf(key, sizeof key, "pad_bind_%s", pad_vita[padb]); settings_str_c(key, "", buf, n);
	if (!strcmp(buf, "none")) return "";
	if (buf[0]) return buf;
	settings_str_c("shoulder_buttons", "triggers", sb, sizeof sb);
	const char *d = pad_bind_button_name(pad_bind_default_swapped(padb, !strcmp(sb, "bumpers"))); return d ? d : "";
}
static int pad_dpad_whole(void) {   /* the D-pad's four directions on the pad's own D-pad: shown as one */
	static const char *const want[4] = {"dpad_up", "dpad_down", "dpad_left", "dpad_right"}; char b[24];
	for (int i = 0; i < 4; i++) if (strcmp(pad_button(6 + i, b, sizeof b), want[i])) return 0;
	return 1;
}
unsigned long long vk3_keyicons_pad_hash(unsigned long long h) {   /* hooks.c: the pad's part of the bindings' hash */
	char b[24]; h = (h ^ (unsigned)pad_fam) * 1099511628211ull;
	for (int i = 0; i < 17; i++) for (const char *q = pad_button(i, b, sizeof b); ; q++) { h = (h ^ (unsigned char)*q) * 1099511628211ull; if (!*q) break; }
	{ char m[48]; settings_str_c("vk3_pad_map", "none", m, sizeof m); for (const char *q = m; *q; q++) h = (h ^ (unsigned char)*q) * 1099511628211ull; }   /* (the map's, in the texts) */
	return h;
}
/* the key or button that does an action now (hooks.c's action names; on a gamepad, the Vita's button for it) */
static const char *act_bind(const char *act, char *buf, size_t n) {
	if (!icon_pad) return vk3_bind_by_name(act, buf, n);
	static const struct { const char *act; int padb; } m[] = {
		{"ok", 1}, {"attack", 1}, {"action", 1}, {"back", 0}, {"dash", 0}, {"detail", 3}, {"strong", 3}, {"square", 2}, {"boost", 2}, {"autorun", 2},
		{"tab_left", 12}, {"tab_right", 13}, {"lock", 13}, {"hero", 5}, {"menu", 4}, {"up", 6}, {"down", 7}, {"left", 8}, {"right", 9},
		{"slot1", 6}, {"slot2", 9}, {"slot3", 7}, {"slot4", 8}, {"slot5", 6}, {"slot6", 9}, {"slot7", 7}, {"slot8", 8} };
	buf[0] = 0;
	if (!strcmp(act, "target_prev") || !strcmp(act, "target_next")) { snprintf(buf, n, "Pad %s_rstick", pad_fams[pad_fam]); return buf; }
	for (size_t i = 0; i < sizeof m / sizeof m[0]; i++) if (!strcmp(m[i].act, act)) { char b[24]; const char *p = pad_button(m[i].padb, b, sizeof b); if (*p) snprintf(buf, n, "Pad %s_%s", pad_fams[pad_fam], p); break; }
	return buf;
}

/* ---- the help bar atlas ---- */
#define ARC "masterPSP2/GxArchivedFile010.dat"
static const int icon_end[7] = {29, 55, 29, 29, 29, 29, 44};   /* each slot's Vita icon: its right edge (atlas px) */
static float shifts[7];                                         /* the labels' push right (960x544 points = atlas px) */
float vk3_keyicons_shift(int slot) { return slot >= 0 && slot < 7 ? shifts[slot] : 0; }

typedef struct { char b[7][4][48]; int n[7]; int t_layout; } BarKeys;   /* each slot's bindings; t_layout: the D-pad slot as an inverted T */
static int bound(const char *v) { return v && *v && strcmp(v, "none"); }
static int is_mouse(const char *v) { return v && (!strncmp(v, "Mouse ", 6) || !strncmp(v, "Wheel ", 6)); }
static void bar_keys(int device, BarKeys *k) {
	char buf[48]; memset(k, 0, sizeof *k);
	#define ADD(slot, act) do { const char *v = act_bind(act, buf, sizeof buf); if (bound(v) && k->n[slot] < 4) snprintf(k->b[slot][k->n[slot]++], 48, "%s", v); } while (0)
	ADD(0, "up"); ADD(0, "right"); ADD(0, "down"); ADD(0, "left");
	ADD(1, "tab_left"); ADD(1, "tab_right");
	{ /* ○: the mouse's button (attack) when the mouse is in use, else the confirm key */
	  char a[48], o[48]; const char *at = act_bind("attack", a, sizeof a), *ok = act_bind("ok", o, sizeof o);
	  const char *v = device == 1 && is_mouse(at) ? at : ok; if (bound(v)) snprintf(k->b[2][k->n[2]++], 48, "%s", v); }
	{ /* ×: the mouse's (strong) when in use, else back */
	  char a[48], bk[48]; const char *st = act_bind("strong", a, sizeof a), *ba = act_bind("back", bk, sizeof bk);
	  const char *v = device == 1 && is_mouse(st) ? st : ba; if (bound(v)) snprintf(k->b[3][k->n[3]++], 48, "%s", v); }
	ADD(4, "detail"); ADD(5, "square"); ADD(6, "hero");
	#undef ADD
	/* the D-pad: all four on the arrow keys -> one arrows key; else the four keys as an inverted T */
	if (icon_pad) {   /* a gamepad: its D-pad whole, or the four buttons */
		if (pad_dpad_whole()) { k->n[0] = 1; snprintf(k->b[0][0], 48, "Pad %s_dpad", pad_fams[pad_fam]); }
		k->t_layout = 1; return;
	}
	k->t_layout = !(k->n[0] == 4 && !strcmp(k->b[0][0], "Up") && !strcmp(k->b[0][1], "Right") && !strcmp(k->b[0][2], "Down") && !strcmp(k->b[0][3], "Left"));
}
/* the wipe: each Vita icon painted over with its plate (each row: the plate's colour just right of the icon) */
static void wipe(Img *a, int R) {
	for (int i = 0; i < 7; i++) {
		const int y0 = (32 * i + 1) * R, y1 = (32 * i + 26) * R, e = icon_end[i] * R, src = e + 6 * R;
		for (int y = y0; y < y1 && y < a->h; y++) {
			const float *c = a->p + 4 * ((size_t)y * a->w + src);
			for (int x = 4 * R; x < e + 2 * R; x++) {
				float *d = a->p + 4 * ((size_t)y * a->w + x); const float ca = c[3] > 1e-6f ? d[3] / c[3] : 0;
				for (int k2 = 0; k2 < 3; k2++) d[k2] = c[k2] * ca;   /* the plate's colour at this pixel's own coverage (its outline kept) */
			}
		}
	}
}
/* a set of keys as one picture, kh px tall: one key, keys side by side (2R apart), the arrows key (arrows), or four as an
 * inverted T (tee: b = up, right, down, left; half-height keys, two rows) */
static Img key_group(const char (*b)[48], int n, int tee, int arrows, int kh, int R) {
	Img keys[4] = {{0}}, o = { 0 }; int nk = 0;
	if (arrows) { const Img *ar = xelu("Arrows"); if (ar) { keys[0] = img_resize(ar, (int)lroundf((float)ar->w * kh / ar->h), kh); nk = 1; } }
	else if (tee && n == 4) { for (int j = 0; j < 4; j++) keys[j] = key_img(b[j], kh / 2 + R); nk = 4; }
	else for (int j = 0; j < n && j < 4; j++) keys[nk++] = key_img(b[j], kh);
	if (!nk) return o;
	if (tee && nk == 4) {   /* [up] over [left][down][right] */
		const int g = R > 1 ? R / 2 : 1, xm = keys[3].w + g, xr = xm + keys[2].w + g, row2 = keys[0].h - R;
		o = img_new(xr + keys[1].w, row2 + keys[2].h);
		img_over(&o, &keys[0], xm + (keys[2].w - keys[0].w) / 2, 0, 1); img_over(&o, &keys[3], 0, row2, 1); img_over(&o, &keys[2], xm, row2, 1); img_over(&o, &keys[1], xr, row2, 1);
	} else {
		int w = 0, h = 0; for (int j = 0; j < nk; j++) { w += keys[j].w + (j ? 2 * R : 0); if (keys[j].h > h) h = keys[j].h; }
		o = img_new(w, h);
		for (int j = 0, x = 0; j < nk; j++) { img_over(&o, &keys[j], x, (h - keys[j].h) / 2, 1); x += keys[j].w + 2 * R; }
	}
	for (int j = 0; j < nk; j++) img_free(&keys[j]);
	return o;
}
/* one atlas (#147 lit, #146 dimmed) at R times its size: the plates, the keys on them; *hash: the game texture's */
static unsigned char *bar_atlas(int idx, const BarKeys *k, int R, uint64_t *hash) {
	const int w = 256, h = 256; unsigned char *src = vk3_dump_bc3(ARC, idx, w, h, hash);
	if (!src) return NULL;
	Img s = img_from_rgba(src, w, h); free(src);
	Img a = img_resize(&s, w * R, h * R); img_free(&s);
	wipe(&a, R);
	const float dim = idx == 146 ? 0.53f : 1.0f;   /* (#146: the game's dimmed icons, ~0.53 of #147's brightness) */
	for (int i = 0; i < 7; i++) {
		const int kh = 22 * R, cy = (32 * i + 12) * R + R / 2, x0 = 6 * R;
		Img g = key_group((const char (*)[48])k->b[i], k->n[i], i == 0 && k->t_layout, i == 0 && !k->t_layout, kh, R);
		int right = x0;
		if (g.p) { img_over(&a, &g, x0, cy - g.h / 2 - (g.h > kh ? R / 2 : 0), dim); right = x0 + g.w; img_free(&g); }
		const float over = (float)right / R + 1 - icon_end[i]; shifts[i] = over > 0 ? ceilf(over) : 0;
	}
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}

/* ---- the icons in the game's text (<BUTTON_CIRCLE> ...): a sheet of 64 px cells, 4 a row (AnitaCommon icon_button: 000 #6,
 * its copies 010 #164 and 006 #336, the last with L1/R1), cell i = the tag table's entry i (0x815883dc: 16 bytes each:
 * the tag, the cell, the width the text advances by (+2), the y offset; the sprite's middle at x + width / 2 + 2,
 * y + width / 2 + yoff -- fn_811b53da). The game's text uses them once each: ○ close, × cancel, △ parry, □ hold to
 * auto-run, START hold to retire, SELECT switch the lead, R the camera behind, the sticks move / look. Each cell gets the
 * keys that do that now, centred where the button was (the face buttons' middle: 31.5, 33.5), 23 px tall like them;
 * hooks.c writes the widths and y offsets these give into the table (vk3_keyicons_text). Cell 11 (a heart) stays. */
#define NTEXT 11
static const struct { const char *arc; int idx; } text_sheets[3] = {{"masterPSP2/GxArchivedFile000.dat", 6}, {ARC, 164}, {"masterPSP2/GxArchivedFile006.dat", 336}};
static int text_w[NTEXT], text_y[NTEXT];   /* the table's width and y offset for each cell (0: the game's own) */
int vk3_keyicons_text(int cell, int *width, int *yoff) { if (cell < 0 || cell >= NTEXT || !text_w[cell]) return 0; *width = text_w[cell]; *yoff = text_y[cell]; return 1; }
int settings_str_c(const char *key, const char *def, char *buf, int n);   /* hooks.c: the runtime's settings_str */
const char *vk3_ui_opt(const char *key);   /* wheels.c: NULL without the translation */
static int text_en(void) { return !vk3_ja && vk3_ui_opt("tut.boost.h") != NULL; }
static void text_keys(int device, BarKeys *bk, char (*k)[4][48], int *n, int *tee) {
	char a[48], m[48];
	memset(k, 0, sizeof(char[4][48]) * NTEXT); memset(n, 0, sizeof(int) * NTEXT); memset(tee, 0, sizeof(int) * NTEXT);
	#define ONE(cell, v) do { const char *v_ = (v); if (bound(v_)) { snprintf(k[cell][0], 48, "%s", v_); n[cell] = 1; } } while (0)
	ONE(0, bk->b[2][0]); ONE(1, bk->b[3][0]);                               /* ○ close, × cancel: as the menus' */
	ONE(2, act_bind("strong", a, sizeof a));                         /* △: parry */
	ONE(3, act_bind("autorun", a, sizeof a));                        /* □ held: auto-run */
	/* the D-pad and L: no English message uses them, so there they stand for two things the Vita has no icon for: the keys that
	 * change the target (the right stick) and the map's (its extra button, else the game's L + □) */
	const int en = text_en();
	if (en) { char t[48]; const char *v = act_bind("target_prev", t, sizeof t); if (bound(v)) snprintf(k[4][n[4]++], 48, "%s", v); v = act_bind("target_next", t, sizeof t); if (bound(v) && !(n[4] && !strcmp(k[4][0], v))) snprintf(k[4][n[4]++], 48, "%s", v); }
	else { for (int j = 0; j < bk->n[0]; j++) snprintf(k[4][j], 48, "%s", bk->b[0][j]);   /* the D-pad: the menus' directions */
	  n[4] = bk->n[0]; tee[4] = bk->t_layout; }
	ONE(5, act_bind("lock", a, sizeof a));                           /* R: the camera behind (lock on) */
	if (!en) ONE(6, bk->b[1][0]);                                           /* L: the previous tab */
	else if (!icon_pad) ONE(6, act_bind("map", a, sizeof a));
	else {
		char q[48]; settings_str_c("vk3_pad_map", "none", q, sizeof q);
		if (bound(q)) { snprintf(k[6][0], 48, "Pad %s_%s", pad_fams[pad_fam], q); n[6] = 1; }
		else { const char *v = act_bind("tab_left", a, sizeof a); if (bound(v)) snprintf(k[6][n[6]++], 48, "%s", v); v = act_bind("square", a, sizeof a); if (bound(v)) snprintf(k[6][n[6]++], 48, "%s", v); }
	}
	settings_str_c("mouse_stick", "right", m, sizeof m);                     /* the right stick: the mouse looks */
	if (icon_pad) { char q[48]; snprintf(q, sizeof q, "Pad %s_rstick", pad_fams[pad_fam]); ONE(7, q); snprintf(q, sizeof q, "Pad %s_lstick", pad_fams[pad_fam]); ONE(8, q); }
	else if (!strcmp(m, "right")) ONE(7, "Mouse Simple");
	else { static const char *const dk[4] = {"bind_look_up", "bind_look_right", "bind_look_down", "bind_look_left"}; for (int j = 0; j < 4; j++) settings_str_c(dk[j], "none", k[7][j], 48); n[7] = 4; tee[7] = 1; for (int j = 0; j < 4; j++) if (!bound(k[7][j])) n[7] = 0; }
	if (!icon_pad) { static const char *const dk[4] = {"bind_move_up", "bind_move_right", "bind_move_down", "bind_move_left"}, *const df[4] = {"W", "D", "S", "A"};
	  for (int j = 0; j < 4; j++) settings_str_c(dk[j], df[j], k[8][j], 48); n[8] = 4; tee[8] = 1; for (int j = 0; j < 4; j++) if (!bound(k[8][j])) n[8] = 0; }   /* the left stick: W A S D */
	ONE(9, bk->b[6][0]);                                                    /* SELECT: the next hero */
	ONE(10, act_bind("menu", a, sizeof a));                          /* START held: retire */
	#undef ONE
	(void)device;
}
/* strike: the sheet for play, where its ○ is the light over the hero's head -- "strike now": the next blow of a chain, the blow
 * out of a dash (ATTACK_DASH) -- so it shows the attack's key, whichever device was used last, not the windows' Enter (the user,
 * 2026-12-22); the windows' "○ close" takes the same texture, so the two are swapped (vk3_keyicons_play) */
static unsigned char *text_sheet(int s, int strike, int device, BarKeys *bk, int R, uint64_t *hash) {
	const int w = 256, h = 256; unsigned char *src = vk3_dump_bc3(text_sheets[s].arc, text_sheets[s].idx, w, h, hash);
	if (!src) return NULL;
	Img sm = img_from_rgba(src, w, h); free(src);
	Img a = img_resize(&sm, w * R, h * R); img_free(&sm);
	char k[NTEXT][4][48]; int n[NTEXT], tee[NTEXT]; text_keys(device, bk, k, n, tee);
	char atk[48]; const char *av = strike ? act_bind("attack", atk, sizeof atk) : NULL; strike = bound(av);
	if (strike) { snprintf(k[0][0], 48, "%s", av); n[0] = 1; }
	for (int c = 0; c < NTEXT; c++) {
		if (!n[c]) { text_w[c] = 0; continue; }
		const int kh = 23 * R, cx = (c % 4) * 64 * R, cy = (c / 4) * 64 * R;
		Img g = key_group((const char (*)[48])k[c], n[c], tee[c], c == 4 && !tee[c] && !text_en(), kh, R);   /* (the D-pad on the arrow keys: the arrows key) */
		if (!g.p) { text_w[c] = 0; continue; }
		if (g.w > 60 * R) { Img t = img_resize(&g, 60 * R, (int)lroundf((float)g.h * 60 * R / g.w)); img_free(&g); g = t; }
		for (int y = 0; y < 64 * R; y++) memset(a.p + 4 * ((size_t)(cy + y) * a.w + cx), 0, sizeof(float) * 4 * 64 * R);   /* the cell cleared */
		/* 2 px clear of the text on each side: the game puts the cell's middle at x + width / 2 + 2 and moves on width + 2,
		 * so with width = d + 2 and the key 1 px left of the middle it spans x + 2 .. x + 2 + d and the text goes on at
		 * x + d + 4 (the game's round buttons sat closer: 23 px wide, width 20 -- for square keys that touched the text) */
		const int d = (int)ceilf((float)g.w / R);
		img_over(&a, &g, cx + (int)lroundf(30.5f * R - g.w / 2.0f), cy + (int)lroundf(33.5f * R - g.h / 2.0f), 1);
		if (!(strike && c == 0)) text_w[c] = d + 2, text_y[c] = 8 - text_w[c] / 2;   /* (the middle stays at y + 8, the game's: 20 / 2 - 2) */
		img_free(&g);
	}
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}

/* ---- prompts painted into pictures: the field's plates (「○ 開く」 ...), the quest board's, the scene skip's, L R ----
 * Each picture is redrawn whole at the render scale: its Japanese prompt wiped (each column filled from the plate's own
 * clean rows above and below it), then the key that does it now and the prompt in English in the game's font. Which key:
 * by what the prompt does, as the keyboard layer maps it (hooks.c game_kbm_input): in the field ○ is action (E) or the
 * mouse's attack, △ detail (F) or the mouse's strong; on the quest board (a menu) ○ ok, × back; the skip is START, which
 * the menu key gives while a skip is allowed; L R the tabs. The words: the US release's where it has them (Open, Talk,
 * Check, Accept, Complete, Skip Event), else ours (まさぐる -- the game's own name for it: GROPE). */
enum { PK_ACT, PK_DETAIL, PK_OK, PK_BACK, PK_MENU, PK_TABL, PK_TABR };
enum { ST_LIGHT, ST_DARK, ST_OUTLINE };   /* white with a shadow (the dark plates), dark ink (the silver board), white outlined (on the scene) */
typedef struct { int key; const char *label; int x, cy, left, kh, cap, style, maxw; } Prompt;   /* x: the group's middle, or its left edge (left) */
typedef struct { int x0, x1, y0, y1; } Wipe;                                                 /* x0 < 0: the whole picture cleared */
typedef struct { const char *arc; int idx, w, h; Wipe wp[2]; Prompt p[2]; } Plate;
#define A006 "masterPSP2/GxArchivedFile006.dat"
#define FIELD(i, k, l) {A006, i, 256, 64, {{56, 194, 12, 50}, {0}}, {{k, l, 124, 30, 0, 22, 13, ST_LIGHT, 130}}}
#define BOARD(i, l1, k2, l2) {ARC, i, 256, 128, {{28, 178, 12, 41}, {28, 178, 76, 105}}, {{PK_OK, l1, 30, 26, 1, 22, 12, ST_DARK, 146}, {k2, l2, 30, 90, 1, 22, 12, ST_DARK, 146}}}
static const Plate plates[] = {
	FIELD(331, PK_ACT, "plate.open"), FIELD(332, PK_ACT, "plate.talk"), FIELD(334, PK_ACT, "plate.grope"), FIELD(335, PK_ACT, "plate.check"),
	{A006, 333, 512, 64, {{114, 250, 12, 50}, {262, 398, 12, 50}}, {{PK_ACT, "plate.talk", 182, 30, 0, 22, 13, ST_LIGHT, 130}, {PK_DETAIL, "plate.give", 330, 30, 0, 22, 13, ST_LIGHT, 130}}},
	BOARD(244, "plate.accept", PK_OK, "plate.complete"), BOARD(245, "plate.accept", PK_BACK, "plate.decline"),
	{ARC, 134, 256, 32, {{-1}}, {{PK_MENU, "plate.skip_event", 26, 15, 1, 18, 12, ST_OUTLINE, 226}}},
	{ARC, 369, 128, 32, {{-1}}, {{PK_MENU, "plate.skip", 8, 14, 1, 18, 12, ST_OUTLINE, 116}}},
	{ARC, 72, 64, 32, {{-1}}, {{PK_TABL, NULL, 16, 15, 0, 20, 0, 0, 30}, {PK_TABR, NULL, 47, 15, 0, 20, 0, 0, 30}}},   /* (#165: the same picture) */
};
#define NPLATE (int)(sizeof plates / sizeof plates[0])
static const char *plate_key(int pk, int device, const BarKeys *bk, char *buf, size_t n) {
	char a[48];
	switch (pk) {
	case PK_ACT: case PK_DETAIL: {   /* the mouse's button when the mouse is in use and it is bound there */
		const char *m = act_bind(pk == PK_ACT ? "attack" : "strong", a, sizeof a);
		if (device == 1 && is_mouse(m)) { snprintf(buf, n, "%s", m); return buf; }
		return act_bind(pk == PK_ACT ? "action" : "detail", buf, n); }
	case PK_OK: snprintf(buf, n, "%s", bk->b[2][0]); return buf;
	case PK_BACK: snprintf(buf, n, "%s", bk->b[3][0]); return buf;
	case PK_MENU: return act_bind("menu", buf, n);
	case PK_TABL: snprintf(buf, n, "%s", bk->b[1][0]); return buf;
	default: snprintf(buf, n, "%s", bk->b[1][1]); return buf;
	}
}
/* a line in the game's font, its capitals cap px tall: coverage in every channel; *base: the baseline's row in it.
 * Drawn at SMOOTH_S times the font's own size (capitals 22 px) from its letters made smooth, then brought to the size */
#include "vk3_smooth.h"
static Img label_cov(const char *s, float cap, int *base) {
	const OverlayGlyph *g = NULL; int n = 0; const unsigned char *pages = NULL; Img none = { 0 };
	if (!s || !*s || !vk3_font_get(&g, &n, &pages)) return none;
	float w = 0; for (const char *c = s; *c;) { const OverlayGlyph *q = glyph(g, n, u8next(&c)); w += q ? q->adv : 6; }   /* (a character the font lacks, the space: 6) */
	const int pad = 3, W = (int)ceilf(w) + 2 * pad, H = 40, B = 30, S4 = SMOOTH_S;
	Img c = img_new(W * S4, H * S4); float pen = pad;
	for (const char *ch = s; *ch;) {
		const OverlayGlyph *q = glyph(g, n, u8next(&ch)); if (!q) { pen += 6; continue; }
		const SmoothGlyph *sm = smooth_glyph(q, pages + (size_t)q->page * 512 * 512);
		const int x0 = (int)lroundf((pen + q->lsb - SMOOTH_M) * S4), y0 = (int)lroundf((B - q->top - SMOOTH_M) * S4);
		if (sm) for (int y = 0; y < sm->h; y++) for (int x = 0; x < sm->w; x++) {
			const int X = x0 + x, Y = y0 + y; if (X < 0 || Y < 0 || X >= c.w || Y >= c.h) continue;
			const float v = sm->p[(size_t)y * sm->w + x]; float *d = c.p + 4 * ((size_t)Y * c.w + X);
			if (v > d[3]) d[0] = d[1] = d[2] = d[3] = v;
		}
		pen += q->adv;
	}
	const float sc = cap / 22.0f; const int ow = (int)lroundf(W * sc) > 0 ? (int)lroundf(W * sc) : 1, oh = (int)lroundf(H * sc);
	Img o = img_resize(&c, ow, oh); img_free(&c);
	for (size_t i = 0; i < 4 * (size_t)ow * oh; i++) o.p[i] = o.p[i] < 0 ? 0 : o.p[i] > 1 ? 1 : o.p[i];
	*base = (int)lroundf(B * sc); return o;
}
static Img cov_grow(const Img *s, int r) {   /* coverage spread r px each way (an outline's) */
	Img t = img_new(s->w, s->h), o = img_new(s->w, s->h);
	for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) { float m = 0; for (int k = -r; k <= r; k++) { const int X = x + k; if (X >= 0 && X < s->w && s->p[4 * ((size_t)y * s->w + X) + 3] > m) m = s->p[4 * ((size_t)y * s->w + X) + 3]; } t.p[4 * ((size_t)y * s->w + x) + 3] = m; }
	for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) { float m = 0; for (int k = -r; k <= r; k++) { const int Y = y + k; if (Y >= 0 && Y < s->h && t.p[4 * ((size_t)Y * s->w + x) + 3] > m) m = t.p[4 * ((size_t)Y * s->w + x) + 3]; } o.p[4 * ((size_t)y * s->w + x) + 3] = m; }
	img_free(&t); return o;
}
static Img cov_pad_blur(const Img *s, int pad, int grow, int r) {   /* s's coverage on a canvas pad px wider each way, grown, then a soft blur (3 box passes of radius r) */
	Img g = cov_grow(s, grow), o = img_new(s->w + 2 * pad, s->h + 2 * pad);
	for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) o.p[4 * ((size_t)(y + pad) * o.w + x + pad) + 3] = g.p[4 * ((size_t)y * s->w + x) + 3];
	img_free(&g);
	float *t = malloc(sizeof(float) * (size_t)(o.w > o.h ? o.w : o.h));
	for (int pass = 0; pass < 6; pass++) {   /* 3 rows-then-columns passes */
		const int horiz = !(pass & 1), n = horiz ? o.w : o.h, lines = horiz ? o.h : o.w;
		for (int l = 0; l < lines; l++) {
			#define AT(i) o.p[4 * (horiz ? (size_t)l * o.w + (i) : (size_t)(i) * o.w + l) + 3]
			for (int i = 0; i < n; i++) t[i] = AT(i);
			float acc = 0; for (int i = -r; i <= r; i++) if (i >= 0 && i < n) acc += t[i];
			for (int i = 0; i < n; i++) { AT(i) = acc / (2 * r + 1); if (i - r >= 0) acc -= t[i - r]; if (i + r + 1 < n) acc += t[i + r + 1]; }
			#undef AT
		}
	}
	free(t); return o;
}
static void cov_paint(Img *d, const Img *c, int x0, int y0, float r, float g, float b, float a) {   /* coverage c in a colour, over d */
	for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++) {
		const int X = x0 + x, Y = y0 + y; if (X < 0 || Y < 0 || X >= d->w || Y >= d->h) continue;
		const float k = c->p[4 * ((size_t)y * c->w + x) + 3] * a; if (k <= 0) continue;
		float *q = d->p + 4 * ((size_t)Y * d->w + X);
		q[0] = r * k + q[0] * (1 - k); q[1] = g * k + q[1] * (1 - k); q[2] = b * k + q[2] * (1 - k); q[3] = k + q[3] * (1 - k);
	}
}
/* one prompt: its key (already drawn to size) and its words; lx: where the words start for a left-aligned prompt (the
 * plate's prompts share it: the words line up under each other whatever the keys' widths) */
static float plate_cap(const Prompt *p) { return p->cap * (!vk3_ja ? 1 : p->style == ST_DARK ? 0.72f : p->style == ST_LIGHT ? 0.82f : 0.9f); }   /* (Japanese: the words as large as the game's) */
static void plate_prompt(Img *a, const Prompt *p, Img *key, int lx, int R) {
	Img lab = { 0 }; int base = 0;
	const float cap = plate_cap(p);
	if (p->label) lab = label_cov(vk3_ui(p->label), cap * R, &base);
	const int gap = key->p && lab.p ? 6 * R : 0, gw = (key->p ? key->w : 0) + gap + (lab.p ? lab.w : 0);
	int x = p->left ? p->x * R : (int)lroundf(p->x * R - gw / 2.0f); const int cy = p->cy * R;
	if (key->p) { img_over(a, key, x, cy - key->h / 2, 1); x += key->w + gap; }
	if (p->left) x = lx;
	if (!lab.p) return;
	const int ly = cy + (int)lroundf(cap * R * (vk3_ja ? 0.5f + 3 / 22.0f : 0.5f)) - base;   /* the capitals centred on the key */
	if (p->style == ST_LIGHT) { cov_paint(a, &lab, x + R, ly + R, 0, 0, 0, 0.8f); cov_paint(a, &lab, x, ly, 0.94f, 0.94f, 0.94f, 1); }
	else if (p->style == ST_DARK) cov_paint(a, &lab, x, ly, 0.13f, 0.13f, 0.13f, 1);
	else { Img o = cov_grow(&lab, R); cov_paint(a, &o, x, ly, 0, 0, 0, 0.9f); img_free(&o); cov_paint(a, &lab, x, ly, 0.97f, 0.97f, 0.97f, 1); }
	img_free(&lab);
}
static unsigned char *plate_draw(const Plate *pl, int device, const BarKeys *bk, int R, uint64_t *hash) {
	unsigned char *src = vk3_dump_bc3(pl->arc, pl->idx, pl->w, pl->h, hash);
	if (!src) return NULL;
	Img sm = img_from_rgba(src, pl->w, pl->h); free(src);
	Img a = img_resize(&sm, pl->w * R, pl->h * R); img_free(&sm);
	for (int k = 0; k < 2; k++) {
		const Wipe *w = &pl->wp[k];
		if (w->x0 < 0) { memset(a.p, 0, sizeof(float) * 4 * (size_t)a.w * a.h); break; }
		if (w->x1 <= w->x0) continue;
		const int yt = w->y0 * R - 1, yb = (w->y1 + 1) * R;   /* the clean rows just outside, blended between down each column */
		for (int x = w->x0 * R; x < (w->x1 + 1) * R && x < a.w; x++) for (int y = yt + 1; y < yb; y++) {
			const float t = (float)(y - yt) / (yb - yt); const float *u = a.p + 4 * ((size_t)yt * a.w + x), *v = a.p + 4 * ((size_t)yb * a.w + x);
			float *d = a.p + 4 * ((size_t)y * a.w + x); for (int c = 0; c < 4; c++) d[c] = u[c] * (1 - t) + v[c] * t;
		}
	}
	Img key[2] = {{0}}; int lx = 0;
	for (int k = 0; k < 2; k++) {
		const Prompt *p = &pl->p[k]; if (!p->kh) continue;
		char buf[48]; const char *b = plate_key(p->key, device, bk, buf, sizeof buf);
		if (bound(b)) key[k] = key_img(b, p->kh * R);
		if (key[k].p && p->label) {   /* too wide (a long key name): the key smaller, the words kept */
			int bs = 0; Img lab = label_cov(vk3_ui(p->label), plate_cap(p) * R, &bs); const int kw = p->maxw * R - 8 * R - lab.w; img_free(&lab);
			if (key[k].w > kw && kw > 4 * R) { Img t = img_resize(&key[k], kw, (int)lroundf((float)key[k].h * kw / key[k].w)); img_free(&key[k]); key[k] = t; }
		} else if (key[k].p && key[k].w > p->maxw * R) { Img t = img_resize(&key[k], p->maxw * R, (int)lroundf((float)key[k].h * p->maxw * R / key[k].w)); img_free(&key[k]); key[k] = t; }
		if (p->left) { const int e = p->x * R + (key[k].p ? key[k].w + 8 * R : 0); if (e > lx) lx = e; }
	}
	for (int k = 0; k < 2; k++) if (pl->p[k].kh) { plate_prompt(&a, &pl->p[k], &key[k], lx, R); img_free(&key[k]); }
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}

/* ---- the command cross (006 #353: the D-pad the battle HUD shows with the 4 commands of the set in use around it; #354-357
 * the same with down, left, right, up lit red as one is used). Each arm gets the key that uses that command now: slot 1-4
 * (1 2 3 4: up, right, down, left) for the first set, slot 5-8 (F1-F4) for the second -- the set whose keys were pressed last
 * (hooks.c tells: vk3_keyicons_cross); the lit one red like the game's. ---- */
#define NCROSS 5
static const int cross_lit[NCROSS] = {-1, 2, 3, 1, 0};   /* each picture's lit arm (up 0, right 1, down 2, left 3) */
static int cross_group;                                  /* 0: slot 1-4's keys, 1: slot 5-8's */
/* a gamepad's own D-pad (the four arms on it), w pixels wide at the middle (mx, my), one arm (up 0, right 1, down 2, left 3) red.
 * PlayStation: none, the game's own picture is its four petals (the user, 2026-12-25: the cross in battle follows the pad too) */
static int pad_dpad_own(void) { return !strcmp(pad_fams[pad_fam], "PS"); }
static void pad_dpad_img(Img *a, float mx, float my, int w, int lit) {
	char b[24]; snprintf(b, sizeof b, "Pad %s_dpad", pad_fams[pad_fam]);
	Img k = key_img(b, w);
	if (lit >= 0) for (int y = 0; y < k.h; y++) for (int x = 0; x < k.w; x++) {
		const float dx = (x + 0.5f) / k.w - 0.5f, dy = (y + 0.5f) / k.h - 0.5f, out = lit == 0 ? -dy : lit == 1 ? dx : lit == 2 ? dy : -dx, side = lit & 1 ? dy : dx;
		if (out < 0.14f || fabsf(side) > out) continue;
		float *q = k.p + 4 * ((size_t)y * k.w + x); const float g = (q[0] + q[1] + q[2]) / 3; float t = q[3] > 0 ? (g / q[3] - 0.18f) / 0.12f : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;   /* (not the dark rim) */
		const float r = g * 1.45f > q[3] ? q[3] : g * 1.45f; q[0] += (r - q[0]) * t; q[1] += (g * 0.18f - q[1]) * t; q[2] += (g * 0.26f - q[2]) * t;
	}
	img_over(a, &k, (int)lroundf(mx - k.w / 2.0f), (int)lroundf(my - k.h / 2.0f), 1); img_free(&k);
}
static unsigned char *cross_draw(int pic, int group, int R, uint64_t *hash) {
	unsigned char *src = vk3_dump_bc3(A006, 353 + pic, 64, 64, hash);
	if (!src) return NULL;
	free(src);
	if (icon_pad && pad_dpad_whole() && pad_dpad_own()) return NULL;
	Img a = img_new(64 * R, 64 * R);
	if (icon_pad && pad_dpad_whole()) { pad_dpad_img(&a, 31.5f * R, 32.5f * R, 52 * R, cross_lit[pic]); unsigned char *o = img_to_rgba(&a); img_free(&a); return o; }
	static const char *const act[2][4] = {{"slot1", "slot2", "slot3", "slot4"}, {"slot5", "slot6", "slot7", "slot8"}};
	static const float cx[4] = {31.5f, 48.5f, 31.5f, 14.5f}, cy[4] = {16.5f, 32.5f, 48.5f, 32.5f};   /* the arms' middles */
	for (int d = 0; d < 4; d++) {
		char b[48]; const char *v = act_bind(act[group][d], b, sizeof b); if (!bound(v)) continue;
		Img k = key_img(v, 21 * R);
		if (k.w > 26 * R) { Img t = img_resize(&k, 26 * R, (int)lroundf((float)k.h * 26 * R / k.w)); img_free(&k); k = t; }
		if (d == cross_lit[pic]) for (size_t i = 0; i < (size_t)k.w * k.h; i++) { k.p[4 * i] *= 0.86f; k.p[4 * i + 1] *= 0.16f; k.p[4 * i + 2] *= 0.2f; }   /* the game's red */
		img_over(&a, &k, (int)lroundf(cx[d] * R - k.w / 2.0f), (int)lroundf(cy[d] * R - k.h / 2.0f), 1);
		img_free(&k);
	}
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}
void vk3_keyicons_cross(int group) { cross_group = group ? 1 : 0; }

/* ---- the title's "PRESS START BUTTON" (010 #413 dim, #414 lit: the title blinks it; rows 0-63 NEW GAME, 64-127 this,
 * 128-191 LOAD GAME, each 512 wide). It becomes "PRESS" and the key: the game's own letters PRESS (x 70-169, its shadow /
 * red glow with them), the key where START was (x 181), the words centred where the old ones were (254.5). Behind them the
 * row's faint red band stays where it was (x 36-454): its letterless columns (58 and 448) blended across, the gap's column
 * (175, the letters' glow in it) from PRESS to the key. The key: the one the title takes (hooks.c:
 * confirm, or the mouse's attack button when the mouse is in use); dim and shadowed on #413, lit and glowing red on #414,
 * as the letters are. ---- */
#define NTITLE 2
static unsigned char *title_draw(int lit, int device, const BarKeys *bk, int R, uint64_t *hash) {
	unsigned char *src = vk3_dump_bc3(ARC, 413 + lit, 512, 256, hash);
	if (!src) return NULL;
	Img sm = img_from_rgba(src, 512, 256); free(src);
	Img a = img_resize(&sm, 512 * R, 256 * R); img_free(&sm);
	char buf[48], m[48]; const char *b = act_bind("attack", m, sizeof m);
	if (icon_pad) b = act_bind("menu", m, sizeof m);   /* START */
	else if (!(device == 1 && is_mouse(b))) { snprintf(buf, sizeof buf, "%s", bk->b[2][0]); b = buf; }
	if (!bound(b)) { unsigned char *o = img_to_rgba(&a); img_free(&a); return o; }   /* no key: the game's words */
	Img k = key_img(b, 38 * R);
	if (k.w > 200 * R) { Img t = img_resize(&k, 200 * R, (int)lroundf((float)k.h * 200 * R / k.w)); img_free(&k); k = t; }
	const int y0 = 64 * R, rh = 64 * R, W = a.w;
	const int dx = (int)lroundf(254.5f * R - (70 * R + 181 * R + k.w) / 2.0f), kx = 181 * R + dx;   /* the key's left edge */
	Img row = img_new(W, rh);
	#define SRC(x, y) (a.p + 4 * ((size_t)(y0 + (y)) * W + (x)))
	#define DST(x, y) (row.p + 4 * ((size_t)(y) * W + (x)))
	const int b0 = 58 * R, b1 = 448 * R, p0 = b0 + dx, p1 = 175 * R + dx, f1 = kx + k.w;
	for (int x = 0; x < W; x++) {
		float *d;
		if (x < b0 || x >= b1) { for (int y = 0; y < rh; y++) memcpy(DST(x, y), SRC(x, y), 4 * sizeof(float)); continue; }   /* the band's own ends */
		if (x >= p0 && x < p1) { for (int y = 0; y < rh; y++) memcpy(DST(x, y), SRC(x - dx, y), 4 * sizeof(float)); continue; }   /* PRESS */
		const float t = (float)(x - b0) / (b1 - b0);   /* the bare band here */
		float g = x >= p1 && x < f1 ? 1 : 0;           /* the gap's glow from PRESS to the key, fading out over its last 6 px */
		if (g > 0 && f1 - x < 6 * R) g = (float)(f1 - x) / (6 * R);
		for (int y = 0; y < rh; y++) {
			const float *u = SRC(b0, y), *v = SRC(b1, y), *q = SRC(175 * R, y); d = DST(x, y);
			for (int c = 0; c < 4; c++) { const float bare = u[c] * (1 - t) + v[c] * t; d[c] = bare * (1 - g) + q[c] * g; }
		}
	}
	for (int y = 0; y < rh; y++) memcpy(SRC(0, y), DST(0, y), 4 * sizeof(float) * (size_t)W);
	#undef SRC
	#undef DST
	img_free(&row);
	const int ky = 94 * R - k.h / 2;   /* the capitals' middle (rows 83-105) */
	if (lit) {   /* the letters' red glow (198, 30, 8): the key's shape grown a little and blurred */
		const int P = 8 * R; Img g = cov_pad_blur(&k, P, R, 3 * R); cov_paint(&a, &g, kx - P, ky - P, 198 / 255.0f, 30 / 255.0f, 8 / 255.0f, 0.95f); img_free(&g);
		for (size_t i = 0; i < (size_t)k.w * k.h; i++) { k.p[4 * i + 1] *= 0.82f; k.p[4 * i + 2] *= 0.76f; }   /* the lit letters' warm white */
	} else {     /* the letters' shadow under them, and their grey (107 of 255) */
		Img g = cov_grow(&k, 0); cov_paint(&a, &g, kx, ky + 3 * R, 0, 0, 0, 0.45f); img_free(&g);
		for (size_t i = 0; i < (size_t)k.w * k.h; i++) for (int c = 0; c < 3; c++) k.p[4 * i + c] *= 0.5f;
	}
	img_over(&a, &k, kx, ky, 1); img_free(&k);
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}

/* ---- the battle HUD's Boost medallion (006 #284, 256x256, cells of 128: (0,0) dim, (128,0) and (0,128) lit, the
 * Vita's "Touch!" above it: Boost was a touch of the screen). Lit, "Touch!" becomes the Boost key: the word's rows (16-43)
 * cleared but for the medallion's own top (the dim cell's shape there: rows 26-43), the key over the top's middle,
 * glowing in the letters' cyan. The dim cell stays (the game shows it while Boost is not ready). ---- */
#define NBOOST 1
static unsigned char *boost_draw(int R, uint64_t *hash) {
	unsigned char *src = vk3_dump_bc3("masterPSP2/GxArchivedFile006.dat", 284, 256, 256, hash);
	if (!src) return NULL;
	Img sm = img_from_rgba(src, 256, 256); free(src);
	Img a = img_resize(&sm, 256 * R, 256 * R); img_free(&sm);
	char buf[48]; const char *b = act_bind("boost", buf, sizeof buf);
	if (!bound(b)) { unsigned char *o = img_to_rgba(&a); img_free(&a); return o; }   /* no key: the game's own */
	Img k = key_img(b, 24 * R);
	if (k.w > 80 * R) { Img t = img_resize(&k, 80 * R, (int)lroundf((float)k.h * 80 * R / k.w)); img_free(&k); k = t; }
	static const int cell[2][2] = {{128, 0}, {0, 128}};
	for (int c = 0; c < 2; c++) {
		const int ox = cell[c][0] * R, oy = cell[c][1] * R;
		for (int y = 0; y < 44 * R; y++) for (int x = 0; x < 128 * R; x++) {
			const float dim_a = a.p[4 * ((size_t)y * a.w + x) + 3];   /* the dim cell's alpha here: the medallion's top */
			float *d = a.p + 4 * ((size_t)(oy + y) * a.w + ox + x);
			if (y < 26 * R || dim_a <= 0.02f) { d[0] = d[1] = d[2] = d[3] = 0; }
		}
		const int kx = ox + 64 * R - k.w / 2, ky = oy + 30 * R - k.h / 2;
		const int P = 8 * R; Img g = cov_pad_blur(&k, P, R, 3 * R);
		cov_paint(&a, &g, kx - P, ky - P, 40 / 255.0f, 200 / 255.0f, 255 / 255.0f, 0.95f); img_free(&g);
		img_over(&a, &k, kx, ky, 1);
	}
	img_free(&k);
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}

/* ---- the camp's Slots screen icons (Menu/camp_menu_memb short_icon: 010 #77, its copy 000 #38; 256x64): the D-pad
 * (cell x 0-31, y 0-31) in the middle of both command crosses, L (x 32-63) left of set 2's, then two action marks (x 64-127)
 * and the bar behind the names (y 32-63); x 128-255 of the top row is empty. The layout gives both crosses the D-pad's cell;
 * hooks.c (vk3_short_tick) points set 2's at the empty cell x 128-159 while these pictures are in use. So the D-pad's cell
 * gets set 1's keys (slot 1-4: up, right, down, left, as the battle cross), x 128-159 set 2's (slot 5-8), and L goes. ---- */
#define NSHORT 2
#define SHORT_SET2_U 128   /* set 2's cell (hooks.c: u 0.5-0.625 of the 256) */
static void short_keys(Img *a, int group, int x0, int R) {
	static const char *const act[2][4] = {{"slot1", "slot2", "slot3", "slot4"}, {"slot5", "slot6", "slot7", "slot8"}};
	static const float cx[4] = {16, 24.5f, 16, 7.5f}, cy[4] = {7.5f, 16, 24.5f, 16};   /* the arms' middles in the 32x32 cell */
	for (int d = 0; d < 4; d++) {
		char b[48]; const char *v = act_bind(act[group][d], b, sizeof b); if (!bound(v)) continue;
		Img k = key_img(v, (int)lroundf(10.5f * R));
		if (k.w > 13 * R) { Img t = img_resize(&k, 13 * R, (int)lroundf((float)k.h * 13 * R / k.w)); img_free(&k); k = t; }
		img_over(a, &k, (int)lroundf((x0 + cx[d]) * R - k.w / 2.0f), (int)lroundf(cy[d] * R - k.h / 2.0f), 1);
		img_free(&k);
	}
}
static unsigned char *short_draw(int which, int R, uint64_t *hash) {
	unsigned char *src = vk3_dump_bc3(which ? "masterPSP2/GxArchivedFile000.dat" : ARC, which ? 38 : 77, 256, 64, hash);
	if (!src) { fprintf(stderr, "vk3 keys: the Slots screen icons (%s) not found in the dump\n", which ? "000 #38" : "010 #77"); return NULL; }
	Img sm = img_from_rgba(src, 256, 64); free(src);
	Img a = img_resize(&sm, 256 * R, 64 * R); img_free(&sm);
	if (icon_pad) {   /* a gamepad: L's cell gets the button that is L now, the D-pad's the pad's own, or the buttons its directions are on */
		char b[48]; const char *v = act_bind("tab_left", b, sizeof b); const int whole = pad_dpad_whole(), keep = whole && pad_dpad_own();
		for (int y = 0; y < 32 * R; y++) for (int x = (keep ? 32 : 0) * R; x < (bound(v) ? 64 : 32) * R; x++) { float *d = a.p + 4 * ((size_t)y * a.w + x); d[0] = d[1] = d[2] = d[3] = 0; }
		if (!whole) short_keys(&a, 0, 0, R); else if (!keep) pad_dpad_img(&a, 16 * R, 16 * R, 26 * R, -1);
		if (bound(v)) {
			Img k = key_img(v, 22 * R); if (k.w > 28 * R) { Img t = img_resize(&k, 28 * R, (int)lroundf((float)k.h * 28 * R / k.w)); img_free(&k); k = t; }
			img_over(&a, &k, 48 * R - k.w / 2, 16 * R - k.h / 2, 1); img_free(&k);
		}
		unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
	}
	for (int y = 0; y < 32 * R; y++) for (int x = 0; x < 64 * R; x++) { float *d = a.p + 4 * ((size_t)y * a.w + x); d[0] = d[1] = d[2] = d[3] = 0; }
	for (int y = 0; y < 32 * R; y++) for (int x = SHORT_SET2_U * R; x < (SHORT_SET2_U + 32) * R; x++) { float *d = a.p + 4 * ((size_t)y * a.w + x); d[0] = d[1] = d[2] = d[3] = 0; }
	short_keys(&a, 0, 0, R); short_keys(&a, 1, SHORT_SET2_U, R);
	unsigned char *o = img_to_rgba(&a); img_free(&a); return o;
}

/* ---- the state: built per (device, bindings, render scale), kept per device; applied on a change ---- */
#define NTEX (5 + NPLATE + NCROSS + NTITLE + NBOOST + NSHORT)   /* the bar's two atlases, the text's three sheets, the pictures with prompts, the cross, the title's */
#define XC (5 + NPLATE)                /* the cross's first */
#define XT (XC + NCROSS)               /* the title's first */
#define XB (XT + NTITLE)               /* the Boost medallion's */
#define XS (XB + NBOOST)               /* the Slots screen icons' */
typedef struct { unsigned char *px[NTEX]; uint64_t hash[NTEX]; int w[NTEX], h[NTEX]; float shift[7]; int tw[NTEXT], ty[NTEXT]; int ok; unsigned char *cross2[NCROSS], *play[3]; } Built;   /* px[XC..]: the cross with slot 1-4's keys; cross2: slot 5-8's; play: the text's sheets as play shows them */
static Built built[3];        /* [0] keyboard, [1] mouse, [2] gamepad */
static int built_gen = -1, built_R;
static int applied_dev = -1, applied_gen = -1, applied_R, applied_cross = -1, applied_play = -1, in_play;
void vk3_keyicons_play(int on) { in_play = on != 0; }
#include "vk3_tutorial.h"
static uint64_t game_hash[NTEX];  /* the textures' hashes (to take a replacement away where a device keeps the game's own) */
static void built_free(Built *b) { for (int j = 0; j < NTEX; j++) free(b->px[j]); for (int j = 0; j < NCROSS; j++) free(b->cross2[j]); for (int j = 0; j < 3; j++) free(b->play[j]); memset(b, 0, sizeof *b); }
static void build(int dev, int R) {
	Built *b = &built[dev];
	built_free(b);
	BarKeys bk, *k = &bk; icon_pad = dev == 2; bar_keys(dev, k);
	for (int j = 0; j < 2; j++) { b->px[j] = bar_atlas(j ? 146 : 147, k, R, &b->hash[j]); if (b->px[j]) game_hash[j] = b->hash[j]; }
	memcpy(b->shift, shifts, sizeof shifts);
	for (int s = 0; s < 3; s++) { b->px[2 + s] = text_sheet(s, 0, dev, k, R, &b->hash[2 + s]); if (b->px[2 + s]) game_hash[2 + s] = b->hash[2 + s]; }
	{ uint64_t h2 = 0; for (int s = 0; s < 3; s++) b->play[s] = text_sheet(s, 1, dev, k, R, &h2); }
	memcpy(b->tw, text_w, sizeof text_w); memcpy(b->ty, text_y, sizeof text_y);
	for (int j = 0; j < 5; j++) b->w[j] = b->h[j] = 256 * R;
	for (int i = 0; i < NPLATE; i++) { const int j = 5 + i; b->px[j] = plate_draw(&plates[i], dev, k, R, &b->hash[j]); b->w[j] = plates[i].w * R; b->h[j] = plates[i].h * R; if (b->px[j]) game_hash[j] = b->hash[j]; }
	for (int i = 0; i < NCROSS; i++) { const int j = XC + i; uint64_t h2 = 0; b->px[j] = cross_draw(i, 0, R, &b->hash[j]); b->cross2[i] = cross_draw(i, 1, R, &h2); b->w[j] = b->h[j] = 64 * R; if (b->px[j]) game_hash[j] = b->hash[j]; }
	for (int i = 0; i < NTITLE; i++) { const int j = XT + i; b->px[j] = title_draw(i, dev, k, R, &b->hash[j]); b->w[j] = 512 * R; b->h[j] = 256 * R; if (b->px[j]) game_hash[j] = b->hash[j]; }
	b->px[XB] = boost_draw(R, &b->hash[XB]); b->w[XB] = b->h[XB] = 256 * R; if (b->px[XB]) game_hash[XB] = b->hash[XB];
	for (int i = 0; i < NSHORT; i++) { const int j = XS + i; b->px[j] = short_draw(i, R, &b->hash[j]); b->w[j] = 256 * R; b->h[j] = 64 * R; if (b->px[j]) game_hash[j] = b->hash[j]; }
	b->ok = b->px[0] && b->px[1];
	const char *dd = getenv("RECOMP_VK3_KEYICONS_DUMP");   /* <folder>: each texture drawn, raw RGBA (<dev>_<n>_<size>.rgba) */
	for (int j = 0; dd && j < NTEX; j++) if (b->px[j]) {
		char path[600]; snprintf(path, sizeof path, "%s/%d_%d_%dx%d.rgba", dd, dev, j, b->w[j], b->h[j]); FILE *f = fopen(path, "wb");
		if (f) { fwrite(b->px[j], 4, (size_t)b->w[j] * b->h[j], f); fclose(f); }
	}
}
/* whether the Slots screen's pictures with both sets' keys are in use (hooks.c then points set 2's cross at its own cell) */
int vk3_keyicons_short_on(void) { return applied_dev == 0 || applied_dev == 1 ? built[applied_dev].ok && built[applied_dev].px[XS] && built[applied_dev].px[XS + 1] : 0; }
/* device: 0 keyboard, 1 mouse, 2 gamepad; gen: the bindings' generation (hooks.c bumps it on a change) */
void vk3_keyicons_tick(int device, int gen) {
	static int off = -1; if (off < 0) { const char *e = getenv("RECOMP_VK3_KEYICONS"); off = e && *e == '0'; }
	if (off) return;
	static int marked; if (!marked) {   /* a test: RECOMP_VK3_TEX_MARK=000:38:256:64,... shows those textures magenta (where a picture appears) */
		marked = 1; const char *e = getenv("RECOMP_VK3_TEX_MARK");
		for (const char *q = e; q && *q;) {
			int a, i, w, h, n = 0;
			if (sscanf(q, "%d:%d:%d:%d%n", &a, &i, &w, &h, &n) == 4 && w > 0 && h > 0 && w <= 2048 && h <= 2048) {
				char path[64]; snprintf(path, sizeof path, "masterPSP2/GxArchivedFile%03d.dat", a); uint64_t hash = 0;
				unsigned char *px = vk3_dump_bc3(path, i, w, h, &hash);
				if (px) { for (size_t k = 0; k < (size_t)w * h; k++) { px[4 * k] = 255; px[4 * k + 1] = 0; px[4 * k + 2] = 255; } texpack_dyn_set(hash, px, (uint32_t)w, (uint32_t)h); free(px); }
				fprintf(stderr, "vk3 mark: %03d #%d %s\n", a, i, px ? "magenta" : "not found");
			}
			q = strchr(q, ','); if (q) q++;
		}
	}
	int R = gfx_gpu_render_scale(); if (R < 1) R = 1; if (R > 4) R = 4;
	if (device == applied_dev && gen == applied_gen && R == applied_R) {
		if (cross_group != applied_cross && built[device].ok) {   /* only the cross's set changed: its keys swapped */
			Built *b = &built[device];
			for (int i = 0; i < NCROSS; i++) { unsigned char *px = cross_group ? b->cross2[i] : b->px[XC + i]; if (px) texpack_dyn_set(b->hash[XC + i], px, (uint32_t)b->w[XC + i], (uint32_t)b->h[XC + i]); }
			applied_cross = cross_group;
		}
		if (in_play != applied_play && built[device].ok) {   /* play <-> a menu or window: the ○ in the text's sheets */
			Built *b = &built[device];
			for (int s = 0; s < 3; s++) { unsigned char *px = in_play ? b->play[s] : b->px[2 + s]; if (px) texpack_dyn_set(b->hash[2 + s], px, (uint32_t)b->w[2 + s], (uint32_t)b->h[2 + s]); }
			applied_play = in_play;
		}
		return;
	}
	if (gen != built_gen || R != built_R) { for (int d = 0; d < 3; d++) built_free(&built[d]); built_gen = gen; built_R = R; }
	{
		Built *b = &built[device];
		if (!b->ok) {
			const uint64_t t0 = SDL_GetTicksNS(); build(device, R);
			fprintf(stderr, "vk3 keys: help bar, text icons and prompt pictures for the %s drawn at %dx in %.0f ms%s\n", device == 2 ? pad_fams[pad_fam] : device ? "mouse" : "keyboard", R, (SDL_GetTicksNS() - t0) / 1e6, b->ok ? "" : ": the dump's atlas not found");
		}
		if (b->ok) {
			for (int j = 0; j < NTEX; j++) { unsigned char *px = j >= XC && j < XT && cross_group ? b->cross2[j - XC] : j >= 2 && j < 5 && in_play && b->play[j - 2] ? b->play[j - 2] : b->px[j]; if (px) texpack_dyn_set(b->hash[j], px, (uint32_t)b->w[j], (uint32_t)b->h[j]); else if (game_hash[j]) texpack_dyn_set(game_hash[j], NULL, 0, 0); }
			applied_cross = cross_group; applied_play = in_play;
			memcpy(shifts, b->shift, sizeof shifts); memcpy(text_w, b->tw, sizeof text_w); memcpy(text_y, b->ty, sizeof text_y);
		}
	}
	applied_dev = device; applied_gen = gen; applied_R = R;
}
