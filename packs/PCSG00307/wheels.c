/* VK3's radial menus in the game's own look (runtime patch 0007: game_art.h draws what this asks for).
 *
 * The art is the game's, read from the player's own dump when play starts -- nothing of the game ships with us:
 *  - the font: FontBase, 2689 glyphs of 1-bit coverage in 34-px boxes on 14 pages of 512x512 (8-bit, linear) --
 *    masterPSP2/GxArchivedFile008.dat entries 13-26 in its files' name order (FontBase_0, _1, _10 .. _13, _2 .. _9:
 *    matched page by page against the table, 2026-12-15), the glyph table finalizedCommon/VK3/Font/FontBase_table.csh
 *    (BILZ: per glyph its UTF-8 code, page, x, y, w, h, left bearing, top above the baseline, advance);
 *  - the icons, BC3 in square-tiled Morton order (work/stage3/ui-tex/dump_arc.py), GxArchivedFile000.dat:
 *    #31 / #32 the skill kinds (ICON_ID_501..507: buff, debuff, recovery, technique, magic, passive, special; yellow /
 *    grey), #4 the party orders (crown, crosshair, crossed blades, heart, lowered sword, lowered staff), #3 the items,
 *    #24 the class badges (Main, Sub1, Sub2), #30 the weapon kinds as coloured orbs, #37 the same as white icons,
 *    #34 the status icons; GxArchivedFile010.dat #19 the dark medallion with a silver rim the menus set icons in;
 *  - ItemDataTable.pp: an item's category (field 2: 0 one-handed sword, 1 two-handed, 2 katana, 3 ninja blade, 4 bow,
 *    5 staff, 6 mace, 7 knuckles, 8 spear, 9 machine arms, 10 shield) and name (field 3).
 * A picture that is not where it should be (another size) is left out: the wheel then draws plain shapes there. */
#include "vk3_wheels.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <SDL3/SDL.h>

int uncompress(unsigned char *dest, unsigned long *dest_len, const unsigned char *src, unsigned long src_len);   /* zlib (in the runtime) */
typedef struct { unsigned code; int page, x, y, w, h; float lsb, top, adv; } OverlayGlyph;   /* runtime game_art.h */
int overlay_image_add(const unsigned char *rgba, int w, int h);
int overlay_font_add(const OverlayGlyph *g, int n, const unsigned char *pages, int npages, int pw, int ph, float cell, float ascent);
void ovd_rect(float x0, float y0, float x1, float y1, unsigned col, float round, float thick);
void ovd_rect_v(float x0, float y0, float x1, float y1, unsigned top, unsigned bottom);
void ovd_rect_h(float x0, float y0, float x1, float y1, unsigned left, unsigned right);
void ovd_circle(float x, float y, float r, unsigned col, float thick);
void ovd_arc(float x, float y, float r0, float r1, float a0, float a1, unsigned col);
void ovd_line(float x0, float y0, float x1, float y1, unsigned col, float thick);
void ovd_glow(float x0, float y0, float x1, float y1, float round, float spread, unsigned col);
void ovd_image(int img, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, unsigned tint);
void ovd_text_size(int font, float size, const char *s, float wrap, float *w, float *h);
void ovd_text(int font, float size, float x, float y, unsigned col, const char *s, float wrap, unsigned outline);

Vk3CmdSnap vk3_cmd_snap;
Vk3PartySnap vk3_party_snap;

/* ---- the dump ---- */
extern int vk3_ja;   /* hooks.c: the game in Japanese */
static const char *fs_root(void) { const char *r = getenv("RECOMP_FS"); return r && *r ? r : "fs"; }
/* a file of the game as the game reads it: a data mod's copy first (the runtime's rePatch layer, core/repatch.h: each
 * folder of <fs>/repatch with no "<name>.off" beside it, by name -- the English translation is one), else app0's */
static FILE *dump_open(const char *rel) {
	char p[1200], mods[16][65]; int n = 0; struct stat st;
	if (vk3_ja) { snprintf(p, sizeof p, "%s/repatch/english/ja/%s", fs_root(), rel); FILE *f = fopen(p, "rb"); if (f) return f; }
	snprintf(p, sizeof p, "%s/repatch", fs_root());
	DIR *d = opendir(p);
	for (struct dirent *e; d && (e = readdir(d)) && n < 16;) {
		if (e->d_name[0] == '.' || strlen(e->d_name) > 64 || (vk3_ja && !strcmp(e->d_name, "english"))) continue;
		snprintf(p, sizeof p, "%s/repatch/%s", fs_root(), e->d_name); if (stat(p, &st) || !S_ISDIR(st.st_mode)) continue;
		snprintf(p, sizeof p, "%s/repatch/%s.off", fs_root(), e->d_name); if (!stat(p, &st)) continue;
		snprintf(mods[n++], sizeof mods[0], "%s", e->d_name);
	}
	if (d) closedir(d);
	qsort(mods, (size_t)n, sizeof mods[0], (int (*)(const void *, const void *))strcmp);
	for (int i = 0; i < n; i++) { snprintf(p, sizeof p, "%s/repatch/%s/%s", fs_root(), mods[i], rel); FILE *f = fopen(p, "rb"); if (f) return f; }
	snprintf(p, sizeof p, "%s/app0/%s", fs_root(), rel); return fopen(p, "rb");
}
static unsigned le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static unsigned be32(const unsigned char *p) { return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static float bef(const unsigned char *p) { union { unsigned u; float f; } v; v.u = be32(p); return v.f; }
static unsigned char *read_all(FILE *f, long *n) {
	if (!f) return NULL;
	fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
	unsigned char *b = *n > 0 ? malloc((size_t)*n) : NULL;
	if (b && fread(b, 1, (size_t)*n, f) != (size_t)*n) { free(b); b = NULL; }
	fclose(f); return b;
}
unsigned char *vk3_game_file(const char *rel, long *n) { *n = 0; return read_all(dump_open(rel), n); }
static unsigned char *unbilz(const unsigned char *e, unsigned len, unsigned *out_len) {   /* "BILZ", raw size, packed size (BE), -, zlib */
	for (unsigned j = 0; j + 16 <= len && j < 0x200; j++) if (!memcmp(e + j, "BILZ", 4)) {
		const unsigned raw = be32(e + j + 4), packed = be32(e + j + 8);
		if (j + 16 + packed > len || raw > (64u << 20)) return NULL;
		unsigned char *o = malloc(raw ? raw : 1); unsigned long ol = raw;
		if (!o || uncompress(o, &ol, e + j + 16, packed) != 0 || ol != raw) { free(o); return NULL; }
		*out_len = raw; return o;
	}
	return NULL;
}
static unsigned char *gdat_entry(FILE *f, int idx, unsigned *len) {   /* "GDAT", count, then (offset, size) per entry: the entry unpacked */
	unsigned char h[8], t[8];
	if (fseek(f, 0, SEEK_SET) || fread(h, 1, 8, f) != 8 || memcmp(h, "GDAT", 4) || idx < 0 || (unsigned)idx >= le32(h + 4)) return NULL;
	if (fseek(f, 8 + 8 * idx, SEEK_SET) || fread(t, 1, 8, f) != 8) return NULL;
	const unsigned off = le32(t), size = le32(t + 4);
	unsigned char *e = size && size < (64u << 20) ? malloc(size) : NULL;
	if (!e || fseek(f, (long)off, SEEK_SET) || fread(e, 1, size, f) != size) { free(e); return NULL; }
	unsigned char *d = unbilz(e, size, len); free(e); return d;
}
static unsigned morton(unsigned x, unsigned y) { unsigned r = 0; for (int b = 0; b < 12; b++) r |= ((x >> b) & 1) << (2 * b) | ((y >> b) & 1) << (2 * b + 1); return r; }
/* A 16-byte-block texture: BC3 (DXT5: interpolated alpha), or BC2 (DXT3: 4-bit alpha per pixel) when dxt3; the entry's
 * header (w, h, then a format word) says which: its byte 6's high nibble 2 BC3, 1 BC2 (2026-12-16: the camp's Slots icons
 * 010 #77 and the Boost medallion 006 #284 are BC2 -- read as BC3 their soft edges came out striped). */
static int entry_dxt3(const unsigned char *hdr) { return hdr[6] >> 4 == 1; }
static unsigned char *bcx(const unsigned char *d, size_t n, int w, int h, int dxt3) {   /* the console's layout: square tiles side by side, Morton inside, (y, x) */
	int pw = 1, ph = 1; while (pw < w) pw <<= 1; while (ph < h) ph <<= 1;
	const int bw = pw / 4 > 1 ? pw / 4 : 1, bh = ph / 4 > 1 ? ph / 4 : 1, s = bw < bh ? bw : bh;
	unsigned char *o = calloc((size_t)w * h, 4); if (!o) return NULL;
	for (int by = 0; by < bh; by++) for (int bx = 0; bx < bw; bx++) {
		const size_t k = (size_t)(bx / s + by / s * (bw / s)) * s * s + morton((unsigned)(by % s), (unsigned)(bx % s)), p = k * 16;
		if (p + 16 > n) continue;
		const int a0 = d[p], a1 = d[p + 1]; uint64_t ab = 0; for (int i = 0; i < 6; i++) ab |= (uint64_t)d[p + 2 + i] << (8 * i);
		int al[8] = {a0, a1};
		if (dxt3) {}
		else if (a0 > a1) for (int i = 1; i <= 6; i++) al[i + 1] = ((7 - i) * a0 + i * a1) / 7;
		else { for (int i = 1; i <= 4; i++) al[i + 1] = ((5 - i) * a0 + i * a1) / 5; al[6] = 0; al[7] = 255; }
		const unsigned c0 = d[p + 8] | d[p + 9] << 8, c1 = d[p + 10] | d[p + 11] << 8, idx = le32(d + p + 12);
		int pal[4][3] = {{(c0 >> 11 & 31) * 255 / 31, (c0 >> 5 & 63) * 255 / 63, (c0 & 31) * 255 / 31}, {(c1 >> 11 & 31) * 255 / 31, (c1 >> 5 & 63) * 255 / 63, (c1 & 31) * 255 / 31}};
		for (int c = 0; c < 3; c++) { pal[2][c] = (2 * pal[0][c] + pal[1][c]) / 3; pal[3][c] = (pal[0][c] + 2 * pal[1][c]) / 3; }
		for (int py = 0; py < 4; py++) for (int px = 0; px < 4; px++) {
			const int X = bx * 4 + px, Y = by * 4 + py; if (X >= w || Y >= h) continue;
			const int i = py * 4 + px, ci = idx >> (2 * i) & 3;
			const int alpha = dxt3 ? (d[p + i / 2] >> (4 * (i & 1)) & 15) * 17 : al[(int)(ab >> (3 * i) & 7)];
			unsigned char *q = o + ((size_t)Y * w + X) * 4; q[0] = (unsigned char)pal[ci][0]; q[1] = (unsigned char)pal[ci][1]; q[2] = (unsigned char)pal[ci][2]; q[3] = (unsigned char)alpha;
		}
	}
	return o;
}
static int tex(FILE *f, int idx, int w, int h) {   /* an entry's picture -> an overlay image (0: not there, or not the size it should be) */
	unsigned n = 0; unsigned char *d = f ? gdat_entry(f, idx, &n) : NULL; int id = 0;
	if (d && n > 12 && (d[0] | d[1] << 8) == w && (d[2] | d[3] << 8) == h) { unsigned char *px = bcx(d + 12, n - 12, w, h, entry_dxt3(d)); if (px) { id = overlay_image_add(px, w, h); free(px); } }
	if (!id) fprintf(stderr, "vk3 wheels: picture %d (%dx%d) not found\n", idx, w, h);
	free(d); return id;
}
static unsigned utf8(const unsigned char *s) {
	if (s[0] < 0x80) return s[0];
	if ((s[0] & 0xe0) == 0xc0) return (s[0] & 31u) << 6 | (s[1] & 63u);
	if ((s[0] & 0xf0) == 0xe0) return (s[0] & 15u) << 12 | (s[1] & 63u) << 6 | (s[2] & 63u);
	return (s[0] & 7u) << 18 | (s[1] & 63u) << 12 | (s[2] & 63u) << 6 | (s[3] & 63u);
}
static OverlayGlyph *font_g; static int font_n; static unsigned char *font_pages;   /* kept for the key icons (vk3_font_get) */
static int font_load(void) {
	long n = 0; unsigned char *c = read_all(dump_open("finalizedCommon/VK3/Font/FontBase_table.csh"), &n), *t = NULL; unsigned tn = 0;
	if (c) t = unbilz(c, (unsigned)n, &tn);
	free(c);
	if (!t || tn < 8) { free(t); return 0; }
	const unsigned nf = be32(t), cnt = be32(t + 4); int id = 0;
	if (nf < 9 || cnt == 0 || cnt > 20000 || 8 + 4ull * nf * cnt > tn) { free(t); return 0; }
	OverlayGlyph *g = calloc(cnt, sizeof *g); unsigned char *pages = malloc(14u * 512 * 512); FILE *f = dump_open("masterPSP2/GxArchivedFile008.dat");
	int ok = g && pages && f;
	for (unsigned i = 0; ok && i < cnt; i++) {
		const unsigned char *w = t + 8 + 4 * (size_t)i * nf; unsigned off[9];
		for (int k = 0; k < 9; k++) { off[k] = be32(w + 4 * k) & 0x7fffff; if (off[k] + 4 > tn) ok = 0; }
		if (!ok) break;
		g[i].code = utf8(t + off[0]); g[i].page = (int)be32(t + off[1]); g[i].x = (int)be32(t + off[2]); g[i].y = (int)be32(t + off[3]);
		g[i].w = (int)bef(t + off[4]); g[i].h = (int)bef(t + off[5]); g[i].lsb = bef(t + off[6]); g[i].top = bef(t + off[7]); g[i].adv = bef(t + off[8]);
	}
	for (int p = 0; ok && p < 14; p++) {   /* page p is the archive's entry 13 + its name's rank ("FontBase_10" sorts before "FontBase_2") */
		char a[16], b[16]; int rank = 0; snprintf(a, sizeof a, "%d", p);
		for (int q = 0; q < 14; q++) { snprintf(b, sizeof b, "%d", q); if (strcmp(b, a) < 0) rank++; }
		unsigned dn = 0; unsigned char *d = gdat_entry(f, 13 + rank, &dn);
		if (!d || dn < 12 + 512 * 512 || (d[0] | d[1] << 8) != 512 || (d[2] | d[3] << 8) != 512) ok = 0;
		else memcpy(pages + (size_t)p * 512 * 512, d + 12, 512 * 512);
		free(d);
	}
	if (ok) id = overlay_font_add(g, (int)cnt, pages, 14, 512, 512, 36.0f, 29.0f);
	if (!id) fprintf(stderr, "vk3 wheels: the game's font not found\n");
	if (f) fclose(f);
	if (ok && !font_g) { font_g = g; font_n = (int)cnt; font_pages = pages; } else { free(g); free(pages); }
	free(t); return id;
}

/* ---- ItemDataTable (as the game reads it, a mod's first: its names as the player's game shows them) ---- */
static unsigned char *items; static long items_n; static unsigned items_cnt;
static const unsigned char *item_rec(int id, unsigned *nf) {
	if (!items || id < 0 || (unsigned)id >= items_cnt) return NULL;
	const unsigned o = le32(items + 20 + 4 * (size_t)id);
	if (o + 8 > (unsigned)items_n) return NULL;
	const unsigned size = le32(items + o); *nf = le32(items + o + 4);
	return o + size <= (unsigned)items_n && *nf >= 4 && 8 + 4 * *nf <= size ? items + o : NULL;
}
int vk3_item_cat(int id) { unsigned nf; const unsigned char *r = item_rec(id, &nf); return r ? (int)le32(r + 8 + 4 * 2) : -1; }
const char *vk3_item_text(int id, int f) {   /* a text field: 3 the name, 123 the description, 124 the target */
	unsigned nf; const unsigned char *r = item_rec(id, &nf); if (!r || f < 0 || (unsigned)f >= nf) return "";
	const unsigned o = le32(r + 8 + 4 * (unsigned)f), size = le32(r);
	return o >= 8 + 4 * nf && o < size ? (const char *)r + o : "";
}
const char *vk3_item_name(int id) { return vk3_item_text(id, 3); }

/* ---- LoadingTutorialParamTable (the loading screen's tips, a mod's first): tip k's text (field 1 the number, field 2
 * the text), its line breaks as spaces. The game's own words on Taunt (tip 11) and Crouch (tip 10) ---- */
const char *vk3_tip(int k) {
	static unsigned char *t; static long tn; static int init; static char out[2][400]; static int which;
	if (!init) { init = 1; t = read_all(dump_open("Data/Parameter/LoadingTutorialParamTable.pp"), &tn); if (t && (tn < 24 || memcmp(t, "PAPA", 4))) { free(t); t = NULL; } }
	if (!t) return "";
	const unsigned cnt = le32(t + 16);
	for (unsigned i = 0; i < cnt && 20 + 4ull * (i + 1) <= (unsigned long long)tn; i++) {
		const unsigned o = le32(t + 20 + 4 * i); if (o + 20 > (unsigned)tn) continue;
		const unsigned size = le32(t + o), nf = le32(t + o + 4);
		if (nf < 3 || o + size > (unsigned)tn || 8 + 4 * nf > size || (int)le32(t + o + 8 + 4) != k) continue;
		const unsigned so = le32(t + o + 8 + 8); if (so < 8 + 4 * nf || so >= size) return "";
		char *d = out[which ^= 1]; snprintf(d, sizeof out[0], "%s", (const char *)t + o + so);
		for (char *q = d; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
		return d;
	}
	return "";
}

/* ---- our own words: the new PC interface's (the wheels, the redrawn prompt pictures), which the game has no text for.
 * The active translation's pc/ui_text.txt ("key = text" a line; {1} {2} where the numbers / names go: translation.py
 * builds it from translation/<language>/pc/ui_text.json into the mod), else these English ones. Everything the game
 * itself has (names, descriptions, classes, orders, Taunt, Crouch, targets) comes from the game's data, not from here. ---- */
static const char *const ui_def[][2] = {
	{"cmd.kind.0", "Buff"}, {"cmd.kind.1", "Debuff"}, {"cmd.kind.2", "Recovery"}, {"cmd.kind.3", "Technique"}, {"cmd.kind.4", "Magic"},
	{"cmd.kind.5", "Passive"}, {"cmd.kind.6", "Special"}, {"cmd.kind.skill", "Skill"}, {"cmd.kind.spell_of", "Spell - {1}"},
	{"cmd.kind.item", "Item"}, {"cmd.kind.order", "Party order"}, {"cmd.kind.action", "Action"}, {"cmd.kind.empty", "Empty slot"},
	{"cmd.set1", "SET 1"}, {"cmd.set2", "SET 2"}, {"cmd.spell", "Spell"}, {"cmd.empty", "Empty"}, {"cmd.title", "COMMANDS"},
	{"cmd.title.empty", "EMPTY SLOT"}, {"cmd.sp_cost", "{1} SP"}, {"cmd.sp_of", "SP {1} / {2}"}, {"cmd.hp_of", "HP {1} / {2}"},
	{"cmd.sp_left", "{1} / {2} left"}, {"cmd.sp_short", "Not enough SP ({1})"}, {"cmd.chant", "Chant: {1} stages"},
	{"cmd.target", "Target: {1}"}, {"cmd.target.1", "Self"}, {"cmd.target.2", "One ally"}, {"cmd.target.3", "One enemy"},
	{"cmd.target.4", "All allies"}, {"cmd.target.5", "All enemies"}, {"cmd.empty_hint", "Set a command here in the camp menu (Skill)"},
	{"party.title", "PARTY"}, {"party.choose", "Choose a hero"}, {"party.members", "{1} members"}, {"party.lv", "{1}  Lv.{2}"},
	{"party.ko", "KO"}, {"party.you", "YOU"}, {"party.knocked_out", "KNOCKED OUT"}, {"party.in_control", "IN CONTROL"},
	{"party.member", "PARTY MEMBER"}, {"party.no_sub", "No sub-classes"}, {"party.hp", "HP"}, {"party.sp", "SP"},
	{"party.ko_line", "{1} is knocked out and cannot take control."}, {"party.playing", "You are playing as {1}."},
	{"party.take", "Take control of {1}."},
	{"plate.open", "Open"}, {"plate.talk", "Talk"}, {"plate.grope", "Search"}, {"plate.check", "Examine"}, {"plate.give", "Give"},
	{"plate.accept", "Accept"}, {"plate.complete", "Complete"}, {"plate.decline", "Decline"}, {"plate.skip_event", "Skip Event"},
	{"plate.skip", "Skip"},
};
#define NUI (int)(sizeof ui_def / sizeof ui_def[0])
static char *ui_val[NUI];
static struct { char *key, *val; } *ui_more; static int ui_nmore;   /* the file's keys with no built-in text (the tutorial pictures': vk3_tutorial.h) */
static void ui_load(void) {
	static int init; char **const val = ui_val;
	if (!init) {
		init = 1; long n = 0; unsigned char *f = read_all(dump_open("pc/ui_text.txt"), &n); int got = 0;
		for (long a = 0; f && a < n;) {
			long e = a; while (e < n && f[e] != '\n') e++;
			char line[768]; const long len = e - a < (long)sizeof line - 1 ? e - a : (long)sizeof line - 1; memcpy(line, f + a, (size_t)len); line[len] = 0; a = e + 1;
			char *r = line + strlen(line); while (r > line && (r[-1] == '\r' || r[-1] == ' ')) *--r = 0;
			char *eq = strchr(line, '='); if (!eq || line[0] == '#') continue;
			char *k1 = eq; while (k1 > line && k1[-1] == ' ') k1--; *k1 = 0; char *v = eq + 1; while (*v == ' ') v++;
			int known = 0; for (int i = 0; i < NUI; i++) if (!strcmp(ui_def[i][0], line)) { free(val[i]); val[i] = strdup(v); got++; known = 1; }
			if (!known && *v) { if (!(ui_nmore & 63)) ui_more = realloc(ui_more, sizeof *ui_more * (size_t)(ui_nmore + 64)); ui_more[ui_nmore].key = strdup(line); ui_more[ui_nmore++].val = strdup(v); }
		}
		free(f);
		fprintf(stderr, "vk3 ui text: %d of %d from the translation's pc/ui_text.txt, the rest English\n", got, NUI);
	}
}
const char *vk3_ui(const char *key) {
	ui_load();
	for (int i = 0; i < NUI; i++) if (!strcmp(ui_def[i][0], key)) return ui_val[i] && *ui_val[i] ? ui_val[i] : ui_def[i][1];
	return key;
}
const char *vk3_ui_opt(const char *key) {   /* a text only the translation has, NULL without it */
	ui_load();
	for (int i = 0; i < ui_nmore; i++) if (!strcmp(ui_more[i].key, key)) return ui_more[i].val;
	return NULL;
}
/* our words with {1} {2} filled in (never a printf format from a file) */
const char *vk3_ui_fill(char *o, size_t n, const char *key, const char *a1, const char *a2) {
	const char *f = vk3_ui(key); size_t k = 0;
	for (const char *p = f; *p && k + 1 < n; p++) {
		if (p[0] == '{' && (p[1] == '1' || p[1] == '2') && p[2] == '}') { const char *x = p[1] == '1' ? a1 : a2; for (; x && *x && k + 1 < n; x++) o[k++] = *x; p += 2; }
		else o[k++] = *p;
	}
	o[k] = 0; return o;
}
static const char *ui_num(char *o, size_t n, const char *key, int a, int b) { char x[16], y[16]; snprintf(x, sizeof x, "%d", a); snprintf(y, sizeof y, "%d", b); return vk3_ui_fill(o, n, key, x, y); }

/* ---- the art, once ---- */
static int img_socket, img_skill, img_skill_grey, img_orders, img_items, img_badges, img_orbs, img_weapons, img_status, fnt;
void vk3_art_load(void) {
	static int done; if (done) return; done = 1;
	FILE *a = dump_open("masterPSP2/GxArchivedFile000.dat"), *b = dump_open("masterPSP2/GxArchivedFile010.dat");
	img_skill = tex(a, 31, 128, 64); img_skill_grey = tex(a, 32, 128, 64); img_orders = tex(a, 4, 192, 128); img_items = tex(a, 3, 128, 64);
	img_badges = tex(a, 24, 128, 64); img_orbs = tex(a, 30, 256, 256); img_weapons = tex(a, 37, 128, 128); img_status = tex(a, 34, 256, 256);
	img_socket = tex(b, 19, 128, 128);
	if (a) fclose(a);
	if (b) fclose(b);
	fnt = font_load();
	items = read_all(dump_open("Data/Parameter/ItemDataTable.pp"), &items_n);
	if (items && (items_n < 24 || memcmp(items, "PAPA", 4))) { free(items); items = NULL; }
	if (items) { items_cnt = le32(items + 16); if (20 + 4ull * items_cnt > (unsigned long long)items_n) items_cnt = 0; }
	fprintf(stderr, "vk3 wheels: art %s, font %s, items %u\n", img_socket && img_skill && img_orbs ? "loaded" : "partly missing", fnt ? "loaded" : "missing", items_cnt);
}

/* ---- for the key icons (keyicons.c) ---- */
/* the game's font as loaded above: glyphs (by code, in the table's order) and 14 pages of 512x512 coverage; 0 if missing */
int vk3_font_get(const OverlayGlyph **g, int *n, const unsigned char **pages) {
	vk3_art_load();
	if (!font_g) return 0;
	*g = font_g; *n = font_n; *pages = font_pages; return 1;
}
/* a 2D picture of the dump (BC3, the console's layout) as RGBA, and its texture's hash as the runtime computes it for
 * texture packs (texpack.c, Vita3K's: a square power-of-two BC3 texture hashes its whole first level, 8 bits a texel) */
#define XXH_INLINE_ALL
#include "third_party/xxhash/xxhash.h"
unsigned char *vk3_dump_bc3(const char *arc, int idx, int w, int h, uint64_t *hash) {
	FILE *f = dump_open(arc); unsigned n = 0; unsigned char *d = f ? gdat_entry(f, idx, &n) : NULL, *px = NULL;
	if (f) fclose(f);
	if (d && n >= 12 + (unsigned)(w * h) && (d[0] | d[1] << 8) == w && (d[2] | d[3] << 8) == h) {
		px = bcx(d + 12, n - 12, w, h, entry_dxt3(d));
		if (hash) *hash = ((uint64_t)w << 16 | (uint64_t)h) ^ XXH3_64bits(d + 12, (size_t)w * h);
	}
	free(d); return px;
}

/* ---- drawing ---- */
static float A = 1;   /* the fade in */
#define RGBA(r, g, b, a) ((unsigned)(r) | (unsigned)(g) << 8 | (unsigned)(b) << 16 | (unsigned)((a) * A) << 24)
#define WHITE RGBA(246, 244, 240, 255)
#define SOFT RGBA(206, 204, 200, 255)
#define DIM RGBA(150, 148, 146, 255)
#define RIM RGBA(0, 0, 0, 230)
#define RED_HI RGBA(214, 40, 44, 255)
#define GOLD RGBA(236, 204, 120, 255)
#define SPBLUE RGBA(120, 186, 255, 255)
#define BAD RGBA(255, 96, 90, 255)
static float U;      /* a point of the Vita's 960x544, on this window */
static const float PI = 3.14159265f;

static float tw(float size, const char *s) { float w = 0; ovd_text_size(fnt, size, s, 0, &w, NULL); return w; }
static void text(float size, float x, float y, unsigned col, const char *s) { ovd_text(fnt, size, x, y, col, s, 0, RIM); }
static void text_c(float size, float cx, float y, unsigned col, const char *s) { text(size, cx - tw(size, s) * 0.5f, y, col, s); }
static void text_r(float size, float rx, float y, unsigned col, const char *s) { text(size, rx - tw(size, s), y, col, s); }
static float fit(float size, float room, const char *s) {   /* the size at which s is no wider than room: this one, or a smaller one */
	const float w = tw(size, s); return w > room && w > 0 ? size * room / w : size;
}
static float text_wrap_c(float size, float cx, float y, float wrap, unsigned col, const char *s, int max_lines) {   /* centred lines, word-wrapped; the height used */
	char line[256]; const char *p = s; float yy = y; int lines = 0;
	while (*p && lines < max_lines) {
		int n = 0, last_sp = -1; const char *q = p;
		while (*q && n < (int)sizeof line - 4) { line[n] = *q; line[n + 1] = 0; if (*q == ' ') last_sp = n; if (tw(size, line) > wrap && n > 0) break; n++; q++; }
		if (*q && last_sp > 0 && (int)(q - p) == n) { n = last_sp; q = p + n + 1; }
		line[n] = 0;
		if (lines == max_lines - 1 && *q) { while (n > 0 && tw(size, line) + tw(size, "...") > wrap) line[--n] = 0; strcat(line, "..."); }
		text_c(size, cx, yy, col, line); yy += size * 1.12f; lines++; p = q;
		while (*p == ' ') p++;
	}
	return yy - y;
}
static void socket(float x, float y, float r, int dim) {   /* the game's dark medallion, its silver rim lit from below right (#19: the orb at 63.5, 69, r 37.5 of 128) */
	if (img_socket) { const float c0 = (63.5f - 37.5f) / 128, c1 = (69 - 37.5f) / 128, k = 75.0f / 128; ovd_image(img_socket, x - r, y - r, x + r, y + r, c0, c1, c0 + k, c1 + k, dim ? RGBA(150, 150, 150, 230) : RGBA(255, 255, 255, 255)); }
	else { ovd_circle(x, y, r, RGBA(12, 12, 14, 235), 0); ovd_circle(x, y, r, RGBA(190, 190, 196, 200), 1.6f * U); }
}
static void medallion(float x, float y, float r) {   /* the wheel's middle: dark glass in a double silver rim */
	for (int i = 6; i >= 1; i--) ovd_circle(x, y, r + i * 2.5f * U, RGBA(0, 0, 0, 22), 0);
	for (int i = 0; i < 10; i++) { const float k = (float)i / 9; ovd_circle(x, y, r * (1 - 0.06f * i), RGBA(30 - 22 * k, 30 - 22 * k, 34 - 24 * k, 245), 0); }
	ovd_circle(x, y, r, RGBA(110, 110, 116, 255), 2.0f * U);
	ovd_arc(x, y, r - 1.0f * U, r + 1.0f * U, -2.5f, -0.65f, RGBA(226, 226, 232, 170));   /* the light along its top */
	ovd_arc(x, y, r - 1.0f * U, r + 1.0f * U, 0.6f, 2.5f, RGBA(50, 50, 54, 255));
	ovd_circle(x, y, r - 5 * U, RGBA(170, 170, 176, 55), 1.0f * U);
}
static void backdrop(float w, float h, float cx, float cy, float r) {   /* the game dimmed, darker toward the wheel */
	ovd_rect(0, 0, w, h, RGBA(0, 0, 0, 165), 0, 0);   /* (about 80% dark under the wheel, 60% at the edges: the game stays visible, its text does not fight the labels) */
	for (int i = 0; i < 14; i++) ovd_circle(cx, cy, r * (1.0f - 0.04f * i), RGBA(0, 0, 0, 12), 0);
}
static void cell(int img, int iw, int ih, int c, int cs, float x, float y, float half, unsigned tint) {   /* an icon sheet's cell c (cs px cells, row by row) */
	if (!img) return;
	const int cols = iw / cs; const float u0 = (float)(c % cols * cs) / iw, v0 = (float)(c / cols * cs) / ih;
	ovd_image(img, x - half, y - half, x + half, y + half, u0, v0, u0 + (float)cs / iw, v0 + (float)cs / ih, tint);
}
int vk3_key_overlay(const char *bind, int *w, int *h);   /* keyicons.c */
static void key_badge(float x, float y, const char *k, int on) {   /* a cell's key: the binding's own icon (keyicons.c: the
	 * same keys and mouse buttons as everywhere), 18 px tall, a long one (Backspace) narrowed to 40 px; centred on (x, y) */
	int iw = 0, ih = 0; const int id = k && *k ? vk3_key_overlay(k, &iw, &ih) : 0;
	if (id && ih > 0) {
		float kh = 18 * U, kw = kh * iw / ih; if (kw > 40 * U) { kh *= 40 * U / kw; kw = 40 * U; }
		if (on) ovd_glow(x - kw * 0.5f, y - kh * 0.5f, x + kw * 0.5f, y + kh * 0.5f, 3 * U, 5 * U, RGBA(230, 36, 40, 170));
		ovd_image(id, x - kw * 0.5f, y - kh * 0.5f, x + kw * 0.5f, y + kh * 0.5f, 0, 0, 1, 1, RGBA(255, 255, 255, 255));
		return;
	}
	if (!k || !*k) return;   /* unbound: no key shown */
	const float s = 10.0f * U, w = tw(s, k), r = fmaxf(8.5f * U, w * 0.5f + 4 * U);   /* (no icon could be made: the name in a medallion) */
	ovd_circle(x, y, r, on ? RED_HI : RGBA(22, 22, 24, 245), 0); ovd_circle(x, y, r, RGBA(205, 205, 210, 220), 1.2f * U);
	text_c(s, x, y - s * 0.62f, WHITE, k);
}
static void panel(float x0, float y0, float x1, float y1, float round) {   /* the menus' dark glass with a silver edge */
	ovd_glow(x0, y0, x1, y1, round, 10 * U, RGBA(0, 0, 0, 150));
	ovd_rect_v(x0, y0, x1, y1, RGBA(26, 26, 30, 236), RGBA(6, 6, 8, 236));
	ovd_rect(x0, y0, x1, y1, RGBA(196, 196, 202, 150), round, 1.0f * U);
	ovd_line(x0 + round, y0 + 1.5f * U, x1 - round, y0 + 1.5f * U, RGBA(255, 255, 255, 40), 1.0f * U);
}
static void bar(float x0, float y, float x1, float h, float f, unsigned lo, unsigned hi) {
	if (f < 0) f = 0; if (f > 1) f = 1;
	ovd_rect(x0 - 1 * U, y - 1 * U, x1 + 1 * U, y + h + 1 * U, RGBA(0, 0, 0, 220), 0, 0);
	ovd_rect(x0, y, x1, y + h, RGBA(40, 40, 44, 255), 0, 0);
	if (f > 0) ovd_rect_v(x0, y, x0 + (x1 - x0) * f, y + h, hi, lo);
}
static void bottom_panel(float w, float h, float *y0, float *x0, float *x1) {   /* what is pointed at, in words; no controls listed (the cells show their keys) */
	const float pw = fminf(w - 40 * U, 620 * U); *x0 = w * 0.5f - pw * 0.5f; *x1 = *x0 + pw; *y0 = h - 54 * U;
	panel(*x0, *y0, *x1, h - 10 * U, 6 * U);
}

/* ---- the command wheel ---- */
static const char *target_word(const Vk3Cmd *c) {   /* the game's own words for it first (the skill's field 13), ours by the code */
	if (c->target_txt[0]) return c->target_txt;
	static const char *const k[6] = {"", "cmd.target.1", "cmd.target.2", "cmd.target.3", "cmd.target.4", "cmd.target.5"};
	return c->target >= 1 && c->target <= 5 ? vk3_ui(k[c->target]) : "";
}
static void cmd_icon(const Vk3Cmd *c, float x, float y, float half, int usable) {
	switch (c->kind) {
	case VK3C_SKILL: cell(usable ? img_skill : img_skill_grey ? img_skill_grey : img_skill, 128, 64, c->icon >= 0 && c->icon < 7 ? c->icon : 3, 32, x, y, half, usable ? RGBA(255, 255, 255, 255) : RGBA(170, 170, 170, 200)); break;
	case VK3C_ITEM: cell(img_items, 128, 64, 0, 32, x, y, half, RGBA(255, 255, 255, 255)); break;
	case VK3C_ORDER: cell(img_orders, 192, 128, c->icon == 1 ? 1 : 0, 64, x, y, half * 1.15f, RGBA(255, 255, 255, 255)); break;   /* an attacking order (Attack!..): the crosshair; Defend!, the healing one: the crown */
	case VK3C_TAUNT: cell(img_orders, 192, 128, 2, 64, x, y, half * 1.15f, RGBA(255, 255, 255, 255)); break;
	case VK3C_CROUCH: cell(img_orders, 192, 128, 4, 64, x, y, half * 1.15f, RGBA(255, 255, 255, 255)); break;
	default: break;
	}
}
static void cmd_kind(const Vk3Cmd *c, char *o, size_t n) {
	switch (c->kind) {
	case VK3C_SKILL: {
		static const char *const kk[7] = {"cmd.kind.0", "cmd.kind.1", "cmd.kind.2", "cmd.kind.3", "cmd.kind.4", "cmd.kind.5", "cmd.kind.6"};
		const char *kind = vk3_ui(c->icon >= 0 && c->icon < 7 ? kk[c->icon] : "cmd.kind.skill");
		if (c->spell) vk3_ui_fill(o, n, "cmd.kind.spell_of", kind, NULL); else snprintf(o, n, "%s", kind);
		break; }
	case VK3C_ITEM: snprintf(o, n, "%s", vk3_ui("cmd.kind.item")); break;
	case VK3C_ORDER: snprintf(o, n, "%s", vk3_ui("cmd.kind.order")); break;
	case VK3C_TAUNT: case VK3C_CROUCH: snprintf(o, n, "%s", vk3_ui("cmd.kind.action")); break;
	default: snprintf(o, n, "%s", vk3_ui("cmd.kind.empty")); break;
	}
}
static void draw_cmd(float w, float h, int sel, double t) {
	const Vk3CmdSnap *s = &vk3_cmd_snap;
	const float cx = w * 0.5f, cy = h * 0.5f - 22 * U, Rs = 138 * U, rs = 26 * U, Rc = 86 * U;
	backdrop(w, h, cx, cy, Rs + rs + 110 * U);
	ovd_circle(cx, cy, Rs, RGBA(200, 200, 206, 60), 1.4f * U);   /* the track the slots sit on */
	/* the two sets: a line across, set 1 above it, set 2 below */
	const float lx0 = cx - Rs - rs - 64 * U, lx1 = cx - Rc - 10 * U, rx0 = cx + Rc + 10 * U, rx1 = cx + Rs + rs + 64 * U;
	ovd_rect_h(lx0, cy - 0.6f * U, lx1, cy + 0.6f * U, RGBA(200, 200, 206, 0), RGBA(200, 200, 206, 150));
	ovd_rect_h(rx0, cy - 0.6f * U, rx1, cy + 0.6f * U, RGBA(200, 200, 206, 150), RGBA(200, 200, 206, 0));
	text(9 * U, lx0 + 4 * U, cy - 13 * U, DIM, vk3_ui("cmd.set1")); text(9 * U, lx0 + 4 * U, cy + 3 * U, DIM, vk3_ui("cmd.set2"));
	text_r(9 * U, rx1 - 4 * U, cy - 13 * U, DIM, vk3_ui("cmd.set1")); text_r(9 * U, rx1 - 4 * U, cy + 3 * U, DIM, vk3_ui("cmd.set2"));
	for (int i = 0; i < 8; i++) {
		const Vk3Cmd *c = &s->c[i];
		const float ph = (i < 4 ? -67.5f + 45.0f * i : 247.5f - 45.0f * (i - 4)) * PI / 180, dx = sinf(ph), dy = -cosf(ph);
		const float x = cx + dx * Rs, y = cy + dy * Rs, on = i == sel, r = on ? rs * 1.12f : rs;
		const int empty = c->kind == VK3C_EMPTY, usable = !empty && (c->sp <= 0 || s->sp >= c->sp);
		if (on) { for (int g = 6; g >= 1; g--) ovd_circle(x, y, r + g * 2.2f * U, RGBA(230, 36, 40, 16 + 4 * (6 - g)), 0); }
		socket(x, y, r, empty);
		if (on) ovd_circle(x, y, r + 1.5f * U, RED_HI, 2.0f * U);
		cmd_icon(c, x, y, r * 0.78f, usable);
		key_badge(x - r * 0.74f, y - r * 0.74f, s->key[i], on);
		/* the label, outward: the side slots beside, the top and bottom pairs above and below */
		const float ns = 13.5f * U, ss = 10 * U; char sub[48] = "";
		if (c->kind == VK3C_SKILL && c->sp > 0) ui_num(sub, sizeof sub, "cmd.sp_cost", c->sp, 0);
		else if (c->kind == VK3C_SKILL && c->spell) snprintf(sub, sizeof sub, "%s", vk3_ui("cmd.spell"));
		else if (c->kind != VK3C_EMPTY) cmd_kind(c, sub, sizeof sub);
		const char *nm = empty ? vk3_ui("cmd.empty") : c->name;
		const unsigned nc = empty ? DIM : on ? WHITE : SOFT, sc = c->kind == VK3C_SKILL && c->sp > 0 ? (usable ? SPBLUE : BAD) : DIM;
		const int side = fabsf(dx) > 0.7f;
		const float lh = ns * 1.05f + (sub[0] ? ss * 1.1f : 0);
		float ax, ay; int align;   /* align: -1 right edge at ax, 1 left edge at ax */
		if (side) { ax = x + (dx < 0 ? -1 : 1) * (r + 10 * U); ay = y - lh * 0.5f; align = dx < 0 ? -1 : 1; }
		else { ax = x + (dx < 0 ? 1 : -1) * 6 * U; align = dx < 0 ? -1 : 1; ay = dy < 0 ? y - r - 8 * U - lh : y + r + 8 * U; }
		if (align < 0) { text_r(ns, ax, ay, nc, nm); if (sub[0]) text_r(ss, ax, ay + ns * 1.05f, sc, sub); }
		else { text(ns, ax, ay, nc, nm); if (sub[0]) text(ss, ax, ay + ns * 1.05f, sc, sub); }
	}
	/* the middle: what is pointed at */
	medallion(cx, cy, Rc);
	if (sel >= 0 && sel < 8) {   /* a pointer on the rim, toward it */
		const float ph = (sel < 4 ? -67.5f + 45.0f * sel : 247.5f - 45.0f * (sel - 4)) * PI / 180 - PI / 2;
		ovd_arc(cx, cy, Rc + 3 * U, Rc + 7 * U, ph - 0.22f, ph + 0.22f, RED_HI);
	}
	const Vk3Cmd *c = sel >= 0 && sel < 8 ? &s->c[sel] : NULL;
	char b[160];
	if (!c || c->kind == VK3C_EMPTY) {
		text_c(9.5f * U, cx, cy - 40 * U, DIM, vk3_ui(c ? "cmd.title.empty" : "cmd.title"));
		text_wrap_c(17 * U, cx, cy - 26 * U, 2 * Rc - 34 * U, WHITE, s->hero, 1);
		ui_num(b, sizeof b, "cmd.sp_of", s->sp, s->spm); text_c(12 * U, cx, cy - 2 * U, SPBLUE, b);
		ui_num(b, sizeof b, "cmd.hp_of", s->hp, s->hpm); text_c(12 * U, cx, cy + 13 * U, RGBA(150, 220, 120, 255), b);
		if (c) text_wrap_c(10 * U, cx, cy + 32 * U, 2 * Rc - 40 * U, DIM, vk3_ui("cmd.empty_hint"), 2);
	} else {
		char kind[48]; cmd_kind(c, kind, sizeof kind);
		for (char *p = kind; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
		text_c(9 * U, cx, cy - 56 * U, DIM, kind);
		float y = cy - 44 * U; y += text_wrap_c(17 * U, cx, y, 2 * Rc - 30 * U, WHITE, c->name, 2);
		y += 3 * U;
		if (c->kind == VK3C_SKILL && c->sp > 0) {
			const int ok = s->sp >= c->sp;
			ui_num(b, sizeof b, "cmd.sp_cost", c->sp, 0); text_c(15 * U, cx, y, ok ? SPBLUE : BAD, b); y += 16 * U;
			ui_num(b, sizeof b, ok ? "cmd.sp_left" : "cmd.sp_short", s->sp, s->spm); text_c(9.5f * U, cx, y, ok ? DIM : BAD, b); y += 12 * U;
		}
		if (c->kind == VK3C_SKILL) {
			if (c->spell && c->stages > 1) { ui_num(b, sizeof b, "cmd.chant", c->stages, 0); text_c(10 * U, cx, y, GOLD, b); y += 12 * U; }
			const char *tg = target_word(c); if (tg[0]) { vk3_ui_fill(b, sizeof b, "cmd.target", tg, NULL); text_c(10 * U, cx, y, SOFT, b); }
		}
	}
	if (c && c->kind != VK3C_EMPTY) {   /* what is pointed at: its description (nothing pointed at: no panel) */
		float y0, x0, x1; bottom_panel(w, h, &y0, &x0, &x1);
		text_wrap_c(11.5f * U, w * 0.5f, y0 + 8 * U, x1 - x0 - 30 * U, WHITE, c->desc, c->req[0] ? 1 : 2);
		if (c->req[0]) text_c(10 * U, w * 0.5f, y0 + 22 * U, GOLD, c->req);
	}
	(void)t;
}

/* ---- the party wheel ---- */
/* weapon kind -> GxArchivedFile000 #30's orb: 0 blue greatsword, 1 orange sword, 2 yellow mace, 3 cyan staff, 4 green
 * knuckles, 5 pink spear, 6 grey machine arm, 7 purple katana, 8 red ninja blade, 9 green bow -- as the game's own party
 * list draws them (checked against it with the late-test save, 2026-12-15) */
static const int orb_of[10] = {1, 0, 7, 8, 9, 3, 2, 4, 5, 6};
static const int white_of[11] = {0, 1, 8, 9, 5, 3, 2, 4, 6, 7, 10};     /* ... -> #37's white icon (sword, greatsword, mace, staff, knuckles, bow, spear, machine arm, katana, ninja blade, shield) */
static void member_orb(const Vk3Member *m, float x, float y, float r, int dim) {
	if (m->wcat >= 0 && m->wcat < 10 && img_orbs) cell(img_orbs, 256, 256, orb_of[m->wcat], 64, x, y, r * 1.0f, dim ? RGBA(120, 120, 120, 230) : RGBA(255, 255, 255, 255));
	else socket(x, y, r * 0.8f, dim);
}
static void draw_party(float w, float h, int sel, double t) {
	const Vk3PartySnap *s = &vk3_party_snap; const int n = s->n;
	const float cx = w * 0.5f, cy = h * 0.5f - 22 * U, R = (n <= 2 ? 150 : n <= 4 ? 166 : 178) * U, Rc = 100 * U, cw = 150 * U, ch = 48 * U;
	backdrop(w, h, cx, cy, R + 130 * U);
	for (int k = 0; k < 96; k++) {   /* the oval the cards sit on, faint */
		const float a0 = k * 2 * PI / 96, a1 = (k + 1) * 2 * PI / 96;
		ovd_line(cx + sinf(a0) * R * 1.35f, cy - cosf(a0) * R, cx + sinf(a1) * R * 1.35f, cy - cosf(a1) * R, RGBA(200, 200, 206, 45), 1.2f * U);
	}
	for (int i = 0; i < n; i++) {
		const Vk3Member *m = &s->m[i]; const int on = i == sel;
		const float ph = i * 2 * PI / n, x = cx + sinf(ph) * R * 1.35f, y = cy - cosf(ph) * R;   /* (an oval: the cards are wide) */
		const float x0 = x - cw * 0.5f, y0 = y - ch * 0.5f, x1 = x + cw * 0.5f, y1 = y + ch * 0.5f;
		if (on) ovd_glow(x0, y0, x1, y1, 6 * U, 12 * U, RGBA(230, 36, 40, 200));
		panel(x0, y0, x1, y1, 6 * U);
		if (on) ovd_rect(x0, y0, x1, y1, RED_HI, 6 * U, 2.0f * U);
		else if (m->cur) ovd_rect(x0, y0, x1, y1, GOLD, 6 * U, 1.4f * U);
		member_orb(m, x0 + 23 * U, y, 17 * U, m->ko);
		key_badge(x0 + 8 * U, y0 + 7 * U, m->key, on);
		const float tx = x0 + 46 * U, tr = x1 - 8 * U; char b[64];
		const float mark = m->ko ? tw(9.5f * U, vk3_ui("party.ko")) + 20 * U : m->cur ? tw(8.5f * U, vk3_ui("party.you")) + 5 * U : 0;   /* (the word at the right) */
		{ const float sz = fit(13 * U, tr - tx - mark, m->name); text(sz, tx, y0 + 4 * U + (13 * U - sz) * 0.6f, m->ko ? DIM : WHITE, m->name); }
		if (m->job[0] > 0) { if (m->lv[0] > 0) { char lv[16]; snprintf(lv, sizeof lv, "%d", m->lv[0]); vk3_ui_fill(b, sizeof b, "party.lv", m->jobname[0], lv); } else snprintf(b, sizeof b, "%s", m->jobname[0]); text(fit(9.5f * U, tr - tx, b), tx, y0 + 19 * U, SOFT, b); }
		if (m->ko) {   /* the game's own knocked-out mark (GxArchivedFile000 #34: the skull, cell 37) and the word */
			text_r(9.5f * U, tr, y0 + 5 * U, BAD, vk3_ui("party.ko"));
			if (img_status) cell(img_status, 256, 256, 37, 32, tr - tw(9.5f * U, vk3_ui("party.ko")) - 9 * U, y0 + 11 * U, 7 * U, RGBA(255, 255, 255, 255));
		}
		else if (m->cur) text_r(8.5f * U, tr, y0 + 6 * U, GOLD, vk3_ui("party.you"));
		bar(tx, y0 + 33 * U, tr, 4 * U, m->hpm > 0 ? (float)m->hp / m->hpm : 0, RGBA(60, 150, 50, 255), RGBA(150, 230, 110, 255));
		bar(tx, y0 + 40 * U, tr, 3 * U, m->spm > 0 ? (float)m->sp / m->spm : 0, RGBA(40, 90, 190, 255), RGBA(110, 180, 255, 255));
	}
	/* the middle: who is pointed at, in full */
	medallion(cx, cy, Rc);
	if (sel >= 0 && sel < n) { const float q = sel * 2 * PI / n, ph = atan2f(-cosf(q), sinf(q) * 1.35f); ovd_arc(cx, cy, Rc + 3 * U, Rc + 7 * U, ph - 0.2f, ph + 0.2f, RED_HI); }
	const Vk3Member *m = sel >= 0 && sel < n ? &s->m[sel] : NULL;
	char b[96];
	if (!m) {
		text_c(9.5f * U, cx, cy - 22 * U, DIM, vk3_ui("party.title"));
		text_c(15 * U, cx, cy - 8 * U, WHITE, vk3_ui("party.choose"));
		ui_num(b, sizeof b, "party.members", n, 0); text_c(10 * U, cx, cy + 12 * U, SOFT, b);
	} else {
		float y = cy - 76 * U;
		text_c(9 * U, cx, y, m->ko ? BAD : m->cur ? GOLD : DIM, vk3_ui(m->ko ? "party.knocked_out" : m->cur ? "party.in_control" : "party.member")); y += 12 * U;
		{ const float sz = fit(17 * U, 136 * U, m->name); text_c(sz, cx, y + (17 * U - sz) * 0.6f, WHITE, m->name); y += 22 * U; }
		for (int k = 0; k < 3; k++) {   /* the classes: Main, Sub1, Sub2 badges, as the game's status screen */
			if (m->job[k] <= 0) continue;
			if (m->lv[k] > 0) { char lv[16]; snprintf(lv, sizeof lv, "%d", m->lv[k]); vk3_ui_fill(b, sizeof b, "party.lv", m->jobname[k], lv); } else snprintf(b, sizeof b, "%s", m->jobname[k]);
			const float bw = 26 * U, bh = 13 * U, bs = fit(11 * U, 160 * U - bw, b), wt = tw(bs, b), x0 = cx - (bw + 4 * U + wt) * 0.5f;
			if (img_badges) ovd_image(img_badges, x0, y, x0 + bw, y + bh, k == 2 ? 0 : k == 1 ? 0.5f : 0, k == 2 ? 0.5f : 0, k == 2 ? 0.5f : k == 1 ? 1 : 0.5f, k == 2 ? 1 : 0.5f, RGBA(255, 255, 255, 255));
			text(bs, x0 + bw + 4 * U, y, k ? SOFT : WHITE, b); y += 14 * U;
		}
		if (m->job[1] <= 0 && m->job[2] <= 0) { text_c(9 * U, cx, y, DIM, vk3_ui("party.no_sub")); y += 12 * U; }
		y += 3 * U;
		const float bx0 = cx - 62 * U, bx1 = cx + 62 * U;
		snprintf(b, sizeof b, "%d / %d", m->hp, m->hpm); text(9.5f * U, bx0, y, RGBA(150, 230, 110, 255), vk3_ui("party.hp")); text_r(9.5f * U, bx1, y, WHITE, b); y += 11 * U;
		bar(bx0, y, bx1, 4 * U, m->hpm > 0 ? (float)m->hp / m->hpm : 0, RGBA(60, 150, 50, 255), RGBA(150, 230, 110, 255)); y += 7 * U;
		snprintf(b, sizeof b, "%d / %d", m->sp, m->spm); text(9.5f * U, bx0, y, SPBLUE, vk3_ui("party.sp")); text_r(9.5f * U, bx1, y, WHITE, b); y += 11 * U;
		bar(bx0, y, bx1, 4 * U, m->spm > 0 ? (float)m->sp / m->spm : 0, RGBA(40, 90, 190, 255), RGBA(110, 180, 255, 255)); y += 9 * U;
		if (m->weapon[0]) {
			/* the circle narrows here: a name too long for it goes on two lines, broken where they come out most alike */
			const float is = 7 * U, ic = 2 * is + 3 * U, in = Rc - 13 * U;   /* (in: inside the inner rim, with some air) */
			char ln[2][64]; snprintf(ln[0], sizeof ln[0], "%s", m->weapon); ln[1][0] = 0;
			const float d1 = y + 11 * U - cy, d2 = y + 22 * U - cy, r1 = 2 * sqrtf(fmaxf(in * in - d1 * d1, 0)) - ic, r2 = 2 * sqrtf(fmaxf(in * in - d2 * d2, 0));
			if (tw(10 * U, m->weapon) > r1) {
				float best = 1e9f; int at = -1;
				for (int i = 1; m->weapon[i]; i++) if (m->weapon[i] == ' ' && m->weapon[i + 1]) {
					char a[64]; snprintf(a, sizeof a, "%.*s", i, m->weapon);
					const float e = fmaxf(tw(10 * U, a) + ic, tw(10 * U, m->weapon + i + 1)); if (e < best) { best = e; at = i; }
				}
				if (at > 0) { snprintf(ln[1], sizeof ln[1], "%s", m->weapon + at + 1); ln[0][at] = 0; }
			}
			const float s1 = fit(10 * U, r1, ln[0]), wt = tw(s1, ln[0]), x0 = cx - (ic + wt) * 0.5f;
			if (m->wcat >= 0 && m->wcat <= 10) cell(img_weapons, 128, 128, white_of[m->wcat], 32, x0 + is, y + 6 * U, is, RGBA(255, 255, 255, 255));
			text(s1, x0 + ic, y, SOFT, ln[0]);
			if (ln[1][0]) text_c(fit(10 * U, r2, ln[1]), cx, y + 11 * U, SOFT, ln[1]);
		}
	}
	if (m) {   /* who is pointed at (nothing: no panel) */
		float y0, x0, x1; bottom_panel(w, h, &y0, &x0, &x1);
		vk3_ui_fill(b, sizeof b, m->ko ? "party.ko_line" : m->cur ? "party.playing" : "party.take", m->name, NULL);
		text_wrap_c(11.5f * U, w * 0.5f, y0 + 10 * U, x1 - x0 - 30 * U, WHITE, b, 2);
	}
	(void)t;
}

/* ---- the battle bar: both command sets at once, the action-RPG way: one row at the bottom, set 1 (1 2 3 4) then set 2
 * (F1 F2 F3 F4), centred in the gap between the hero's HP (left) and Boost (right), clear of both. A slot: the command's
 * icon in the game's medallion (as its HUD has the weapon), its key on a tab over the medallion's top, a skill's SP cost
 * at its lower right (red when short), the name under it in the game's font (two lines, then smaller, then cut). Behind
 * the row one dark band fading out at both ends, as the game puts its command words on. Everything is in points of the
 * Vita's 960x544 picture (U a point on this window): the same share of the screen at 720p, 1080p, 1440p, 4K. A slot just
 * used flashes red like the cross's lit arm. Keyboard and mouse only, while the battle HUD is up (hooks.c, vk3_bar_tick;
 * the game's own pop-up cross is hidden meanwhile). The runtime calls this each frame the menus and the wheels are
 * closed (patch 0011) ---- */
static void key_small(float x, float y, const char *k, float kh, float maxw, unsigned tint) {   /* a key's icon kh tall (a long one narrowed to maxw), centred on (x, y) */
	int iw = 0, ih = 0; const int id = k && *k ? vk3_key_overlay(k, &iw, &ih) : 0;
	if (id && ih > 0) { float h = kh, w = h * iw / ih; if (w > maxw) { h *= maxw / w; w = maxw; } ovd_image(id, x - w * 0.5f, y - h * 0.5f, x + w * 0.5f, y + h * 0.5f, 0, 0, 1, 1, tint); return; }
	if (k && *k) text_c(kh * 0.6f, x, y - kh * 0.36f, WHITE, k);
}
static int wrap_lines(float size, float wrap, const char *s) {   /* how many lines text_wrap_c would need */
	char line[256]; const char *p = s; int lines = 0;
	while (*p && lines < 9) {
		int n = 0, last_sp = -1; const char *q = p;
		while (*q && n < (int)sizeof line - 4) { line[n] = *q; line[n + 1] = 0; if (*q == ' ') last_sp = n; if (tw(size, line) > wrap && n > 0) break; n++; q++; }
		if (*q && last_sp > 0 && (int)(q - p) == n) q = p + last_sp + 1;
		lines++; p = q; while (*p == ' ') p++;
	}
	return lines;
}
/* ---- the menu pointer (stage 3): the game's own menu cursor as the mouse's pointer ----
 * The cursor the game's lists point at their rows with (the orange arrowhead with a ball at its tail: GxArchivedFile000.dat
 * #54, 64x32, BC2; its tip at 47.5, 14.5), turned on loading to point up and to the left like a pointer, at the size the
 * game draws it (one texel a picture point, times PTR_SIZE), with a soft shadow. The left button held presses it in, a
 * click sends a ring out from the tip. Drawn at the present with the mouse's place read there (window_menu_pointer, runtime
 * patch 0013), so it lags the hand by no game frame; the OS arrow is hidden meanwhile (window_menu_pointer_hint(1)). */
int window_menu_pointer(float *x, float *y) __attribute__((weak));
#define VK3_SMOOTH_ART
#include "vk3_smooth.h"
#define PTR_W 64              /* the turned picture's side, in source texels */
#define PTR_TIP 12.0f         /* the tip's place in it (x and y) */
#define PTR_UP 8              /* the source enlarged with smooth edges (as the menus' icons at install), before it is turned */
#define PTR_SIZE 0.85f        /* picture points a source texel */
static int img_ptr[3];            /* 1, 2 and 4 texels a source texel: the one nearest the screen's size is drawn, so it is sharp at 720p and at 4K */
static volatile int ptr_state;   /* 0 not tried, 1 loaded, -1 missing */
int vk3_ptr_art_load(void) {
	if (ptr_state) return ptr_state > 0;
	const int sw = 64, sh = 32; const float tx = 47.5f, ty = 14.5f, ang = -130 * 3.14159265f / 180, c = cosf(ang), s = sinf(ang);
	FILE *f = dump_open("masterPSP2/GxArchivedFile000.dat"); unsigned n = 0; unsigned char *d = f ? gdat_entry(f, 54, &n) : NULL, *src = NULL;
	if (f) fclose(f);
	if (d && n >= 12 + (unsigned)(sw * sh) && (d[0] | d[1] << 8) == sw && (d[2] | d[3] << 8) == sh) src = bcx(d + 12, n - 12, sw, sh, entry_dxt3(d));
	free(d);
	const int U = PTR_UP, BW = sw * U, BH = sh * U; const size_t BN = (size_t)BW * BH; float *big = src ? malloc(sizeof(float) * BN * 4) : NULL, *one = src ? malloc(sizeof(float) * sw * sh) : NULL;
	if (big && one) {
		for (int k = 0; k < 4; k++) { for (int i = 0; i < sw * sh; i++) one[i] = src[i * 4 + k] / 255.0f * (k < 3 ? src[i * 4 + 3] / 255.0f : 1); up1(one, sw, sh, U, big + BN * k); }
		smooth_edges(big, 4, BW, BH, U, 0.9f * U, 3, 2.0f);
		for (int v = 0; v < 3; v++) {
			const int S = 1 << v, N = PTR_W * S, Q = 8 / S; unsigned char *o = calloc((size_t)N * N, 4);
			for (int y = 0; o && y < N; y++) for (int x = 0; x < N; x++) {
				float acc[4] = {0, 0, 0, 0};   /* the mean of the area under this texel, turned back about the tip */
				for (int j = 0; j < Q; j++) for (int i = 0; i < Q; i++) {
					const float rx = (x + (i + 0.5f) / Q) / S - PTR_TIP, ry = (y + (j + 0.5f) / Q) / S - PTR_TIP, X = (tx + c * rx + s * ry) * U - 0.5f, Y = (ty - s * rx + c * ry) * U - 0.5f;
					if (X < -1 || Y < -1 || X > BW || Y > BH) continue;
					for (int k = 0; k < 4; k++) acc[k] += at(big + BN * k, BW, BH, X, Y);
				}
				unsigned char *p = o + (y * N + x) * 4; const float a = acc[3];
				if (a > 0) { for (int k = 0; k < 3; k++) { const float q = acc[k] / a; p[k] = (unsigned char)((q > 1 ? 1 : q) * 255 + 0.5f); } p[3] = (unsigned char)(a / (Q * Q) * 255 + 0.5f); }
			}
			if (o) img_ptr[v] = overlay_image_add(o, N, N);
			free(o);
		}
	}
	free(big); free(one); free(src);
	ptr_state = img_ptr[0] && img_ptr[1] && img_ptr[2] ? 1 : -1;
	fprintf(stderr, "vk3 wheels: menu pointer %s\n", ptr_state > 0 ? "loaded" : "not found (the OS arrow stays)");
	return ptr_state > 0;
}
int vk3_card_plate(float x, float y, float q[8]);   /* hooks.c */
/* the quest card's plate under the pointer: an orange rim and a soft glow out from it, as round the menus' lit rows */
static void card_rim(float x, float y, float px, float py, float ux, float uy, float u) {
	float q[8]; if (vk3_card_plate(x, y, q) < 0) return;
	for (int i = 0; i < 18; i++) {
		const float d = i * 0.5f, f = 1 - i / 18.0f; const unsigned col = i < 4 ? RGBA(255, 138, 62, 255) : RGBA(255, 128, 56, 150 * f * f);
		const float c[8] = { q[0] - 1.25f * d, q[1] - d, q[2] + 0.8f * d, q[3] - d, q[4] + 1.25f * d, q[5] + d, q[6] - 0.8f * d, q[7] + d };
		for (int k = 0; k < 4; k++) { const int n = (k + 1) & 3; ovd_line(px + c[2 * k] * ux, py + c[2 * k + 1] * uy, px + c[2 * n] * ux, py + c[2 * n + 1] * uy, col, 0.6f * u); }
	}
}
/* (places go by each axis' own scale, sizes by the smaller one: with the picture stretched to the window -- Display > Stretch --
 * the two differ, and the pointer was drawn left of the mouse's real place: a player's report, 2026-12-25) */
static void ptr_draw(float px, float py, float pw, float ph, double t) {
	float x = 0, y = 0; int st = window_menu_pointer ? window_menu_pointer(&x, &y) : 0;
	static int test = -1; static float tx, ty; static int th;   /* RECOMP_VK3_PTR_SHOW=x:y[:1] (a check without a mouse: the pointer there, 1 held) */
	if (test < 0) { const char *e = getenv("RECOMP_VK3_PTR_SHOW"); test = e && sscanf(e, "%f:%f:%d", &tx, &ty, &th) >= 2; }
	if (!st && test) { x = tx; y = ty; st = 1 | (th ? 2 : 0); }
	if (!st || ptr_state <= 0) return;
	static int held_was; static double click_t = -1;
	if ((st & 2) && !held_was) click_t = t;
	held_was = st & 2;
	A = 1; const float ux = pw / 960, uy = ph / 544, u = ux < uy ? ux : uy, X = px + x * ux, Y = py + y * uy;
	card_rim(x, y, px, py, ux, uy, u);
	const float k = PTR_SIZE * u * ((st & 2) ? 0.88f : 1.0f), x0 = X - PTR_TIP * k, y0 = Y - PTR_TIP * k, e = PTR_W * k;
	const int pic = img_ptr[k > 2.4f ? 2 : k > 1.2f ? 1 : 0];
	if (click_t >= 0 && t - click_t < 0.3) {   /* the click: a ring out from the tip */
		const float q = (float)(t - click_t) / 0.3f;
		ovd_circle(X, Y, (3 + 11 * q) * u, RGBA(255, 196, 92, 200 * (1 - q)), 1.6f * u);
	}
	ovd_image(pic, x0 + 1.5f * u, y0 + 2.0f * u, x0 + e + 1.5f * u, y0 + e + 2.0f * u, 0, 0, 1, 1, RGBA(0, 0, 0, 120));   /* the shadow */
	ovd_image(pic, x0, y0, x0 + e, y0 + e, 0, 0, 1, 1, RGBA(255, 255, 255, 255));
}

static void bar_draw(float px, float py, float pw, float ph, double t);
void game_hud_draw(float px, float py, float pw, float ph, double t) {
	bar_draw(px, py, pw, ph, t);
	ptr_draw(px, py, pw, ph, t);   /* (over everything of ours) */
}
static void bar_draw(float px, float py, float pw, float ph, double t) {
	static Vk3BarSnap s; memcpy(&s, &vk3_bar_snap[vk3_bar_cur], sizeof s);
	static float fade; static double last_t; static unsigned seen[8]; static double flash_t[8];
	if (last_t <= 0 || t < last_t || t - last_t > 0.5) fade = (float)s.on;   /* (the first frame, or after a gap: as it is now) */
	else fade += (s.on ? 1 : -1) * (float)(t - last_t) / 0.15f;
	last_t = t; fade = fade < 0 ? 0 : fade > 1 ? 1 : fade;
	for (int k = 0; k < 8; k++) { if (s.used[k] != seen[k]) { flash_t[k] = t; seen[k] = s.used[k]; } }
	if (fade <= 0 || !fnt) return;
	const float ux = pw / 960, uy = ph / 544; A = fade; U = ux < uy ? ux : uy;   /* (as ptr_draw's: places by axis, sizes by the smaller) */
	/* the gap: the HP's medallion ends near x 255 of the picture, Boost starts near 852 (both the game's own HUD) */
	const float gl = 295, gr = 812, ggap = 22, pitch = (gr - gl - ggap) / 8;
	const float cy = 489, r = 16.5f, kh = 13, ns = 9.5f, ss = 9;
	#define PX(v) (px + (v) * ux)
	#define PY(v) (py + (v) * uy)
	/* the band behind the row */
	{ const float y0 = PY(458), y1 = PY(539), x0 = PX(gl - 30), x1 = PX(gr + 30), f = 60 * U;
	  ovd_rect_h(x0, y0, x0 + f, y1, RGBA(0, 0, 0, 0), RGBA(0, 0, 0, 120)); ovd_rect(x0 + f, y0, x1 - f, y1, RGBA(0, 0, 0, 120), 0, 0); ovd_rect_h(x1 - f, y0, x1, y1, RGBA(0, 0, 0, 120), RGBA(0, 0, 0, 0));
	  const float mx = PX(gl + 4 * pitch + ggap * 0.5f);   /* the line between the sets */
	  ovd_rect_v(mx - 0.5f * U, PY(468), mx + 0.5f * U, PY(489), RGBA(200, 200, 206, 0), RGBA(200, 200, 206, 110));
	  ovd_rect_v(mx - 0.5f * U, PY(489), mx + 0.5f * U, PY(530), RGBA(200, 200, 206, 110), RGBA(200, 200, 206, 0)); }
	for (int k = 0; k < 8; k++) {
		const Vk3Cmd *c = &s.c[k];
		const float x = PX(gl + (k + 0.5f) * pitch + (k >= 4 ? ggap : 0)), y = PY(cy), rr = r * U;
		const int empty = c->kind == VK3C_EMPTY, usable = !empty && (c->kind != VK3C_SKILL || c->sp <= 0 || s.sp >= c->sp);
		const float fl = flash_t[k] > 0 ? 1 - (float)(t - flash_t[k]) / 0.4f : 0;
		const char *key = s.page2 ? (k < 4 ? "" : s.key14[k - 4]) : s.key[k];   /* (the page flipped: 1-4 are set 2's) */
		if (fl > 0) for (int g = 6; g >= 1; g--) ovd_circle(x, y, rr + g * 2.2f * U, RGBA(230, 36, 40, (int)((16 + 4 * (6 - g)) * fl)), 0);
		socket(x, y, rr, empty);
		if (fl > 0) ovd_circle(x, y, rr + 1.2f * U, RGBA(214, 40, 44, (int)(255 * fl)), 1.8f * U);
		if (!empty) cmd_icon(c, x, y, rr * 0.8f, usable);
		/* the key: a tab over the medallion's top */
		key_small(x, y - rr, key, kh * U, (pitch - 6) * ux, empty ? RGBA(200, 200, 200, 200) : RGBA(255, 255, 255, 255));
		if (!empty && c->kind == VK3C_SKILL && c->sp > 0) { char b[16]; snprintf(b, sizeof b, "%d", c->sp); text_r(ss * U, x + rr + 3 * U, y + rr - ss * U * 0.95f, usable ? SPBLUE : BAD, b); }
		/* the name, under it */
		if (!empty) {
			const float wrap = (pitch - 4) * ux; float sz = ns * U;
			if (wrap_lines(sz, wrap, c->name) > 2) sz = ns * 0.86f * U;
			text_wrap_c(sz, x, y + rr + 3 * U, wrap, usable ? WHITE : RGBA(170, 168, 164, 255), c->name, 2);
		}
	}
	#undef PX
	#undef PY
	A = 1;
}

int game_wheel_draw(const char *title, int n, int sel, float w, float h, float u, float alpha, double t) {
	A = alpha < 0 ? 0 : alpha > 1 ? 1 : alpha; U = u;
	if (!strcmp(title, "Commands") && n == 8) { draw_cmd(w, h, sel, t); return 1; }
	if (!strcmp(title, "Party") && n == vk3_party_snap.n) { draw_party(w, h, sel, t); return 1; }
	return 0;
}
