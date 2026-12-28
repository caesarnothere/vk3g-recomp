/*
 * Valhalla Knights 3 GOLD (PCSG00307): its hooks, built into this game alone. packs/PCSG00307/pack.toml's HOOKS= places
 * them on the game's functions; what every game's hooks share is runtime/core/hooks.h.
 */
#include "hooks.h"
#include "tr_eboot.h"
#include "vk3_wheels.h"   /* the two wheels: wheels.c draws them in the game's own look */
#include <stdbool.h>

/*
 * The English translation of the program's own strings (default names, menus, system messages;
 * translation/en through tools/vk3/translation.py pack-header): written over the Japanese in guest memory once, at the first frame,
 * each only where the Japanese still has the CRC32 recorded with it and the English fits its place (so another build
 * of the game is left alone). The active translation's pc/program.txt goes first (translation.py apply writes it: the same
 * strings, with the official names where the player has them), the built-in table fills what it leaves. The data files' translation is a mod (vitarecomp add-mod). RECOMP_VK3_ENGLISH=0: off.
 */
static uint32_t vk3_crc32(const uint8_t *p, size_t n) {
	uint32_t c = 0xffffffffu;
	while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & -(c & 1)); }
	return ~c;
}

static bool vk3_put_string(uint32_t va, uint32_t crc, const char *en) {
	uint8_t *g = (uint8_t *)G(va);
	const size_t have = strlen((const char *)g), want = strlen(en);
	if (vk3_crc32(g, have) != crc || want > have) return false;
	memcpy(g, en, want);
	memset(g + want, 0, have - want);
	return true;
}

/* The language of this run: English, or the game as it is in Japanese (the "vk3_language" setting, F10 -> Language; RECOMP_VK3_LANG=en|ja
 * for test runs), chosen before any file is opened (runtime patch 0033). In Japanese the translation's mod is left out; its folder "ja"
 * has the signs drawn sharp and the PC interface's words (translation/ja), the pictures without words are the same for both. */
int vk3_ja;
static void vk3_env(const char *k, const char *v) {
#ifdef _WIN32
	_putenv_s(k, v);
#else
	setenv(k, v, 1);
#endif
}
void game_settings_ready(void) {
	const char *e = getenv("RECOMP_VK3_LANG"); vk3_ja = e && *e ? !strcmp(e, "ja") : settings_int("vk3_language", 0) == 1;
	if (!vk3_ja) return;
	vk3_env("RECOMP_REPATCH_SKIP", "english"); vk3_env("RECOMP_VK3_ENGLISH", "0");
	const char *t = getenv("RECOMP_TEXTURE_PACK"), *m = t ? strstr(t, "repatch/english/textures") : NULL;
	if (m) { char b[2400]; snprintf(b, sizeof b, "%.*srepatch/english/ja/textures;%s", (int)(m - t), t, t); vk3_env("RECOMP_TEXTURE_PACK", b); }
	fprintf(stderr, "vk3 language: Japanese\n");
}

static void vk3_apply_strings(void) {
	const char *e = getenv("RECOMP_VK3_ENGLISH");
	if (e && *e == '0') return;
	enum { N = sizeof vk3_tr_strings / sizeof *vk3_tr_strings };
	unsigned mod = 0, own = 0; long n = 0;
	char *f = (char *)vk3_game_file("pc/program.txt", &n);
	for (long a = 0; f && a < n;) {   /* "va crc text", \\n \\r \\\\ in the text */
		char *const l = f + a; long z = a; while (z < n && f[z] != '\n') z++;
		a = z + 1; if (z == n) break;
		f[z] = 0; if (z - (l - f) < 19 || l[8] != ' ' || l[17] != ' ') continue;
		char *w = l + 18; for (const char *r = w; ; r++, w++) { if (*r == '\\' && r[1]) { r++; *w = *r == 'n' ? '\n' : *r == 'r' ? '\r' : *r; } else if (!(*w = *r)) break; }
		const uint32_t va = (uint32_t)strtoul(l, NULL, 16);
		/* only the places the built-in table knows: a file cannot write anywhere else */
		for (int lo = 0, hi = N - 1; lo <= hi;) {
			const int m = (lo + hi) / 2;
			if (vk3_tr_strings[m].va == va) { mod += vk3_put_string(va, vk3_tr_strings[m].crc, l + 18); break; }
			if (vk3_tr_strings[m].va < va) lo = m + 1; else hi = m - 1;
		}
	}
	free(f);
	for (int i = 0; i < N; i++) own += vk3_put_string(vk3_tr_strings[i].va, vk3_tr_strings[i].crc, vk3_tr_strings[i].en);
	fprintf(stderr, "vk3 english: %u program strings from the translation's pc/program.txt, %u built in, %u left (not as recorded)\n", mod, own, N - mod - own);
}

/* fn_810082fc(node, text) gives a text node its text. A word the Japanese has fewer bytes for ("Hd" for the one character of
 * "head") is stored short; here its whole word is put in instead (tr_eboot.h vk3_tr_long, by the string's address). */
void recomp_hook_vk3_settext(Cpu *c) {
	enum { N = sizeof vk3_tr_long / sizeof *vk3_tr_long };
	static uint32_t at[N]; static int on = -1;
	const uint32_t t = c->r[1]; if (t < vk3_tr_long[0].va || t > vk3_tr_long[N - 1].va || !on) return;
	if (on < 0) {
		const char *e = getenv("RECOMP_VK3_ENGLISH"); on = !(e && *e == '0'); if (!on) return;
		extern uint32_t guest_alloc(uint32_t size, uint32_t align);
		size_t n = 0; for (int i = 0; i < N; i++) n += strlen(vk3_tr_long[i].en) + 1;
		uint32_t p = guest_alloc((uint32_t)n, 16);
		for (int i = 0; i < N && p; i++) { const size_t k = strlen(vk3_tr_long[i].en) + 1; memcpy(G(p), vk3_tr_long[i].en, k); at[i] = p; p += (uint32_t)k; }
	}
	for (int a = 0, b = N - 1; a <= b;) { const int m = (a + b) / 2; if (vk3_tr_long[m].va == t) { if (at[m]) c->r[1] = at[m]; return; } if (vk3_tr_long[m].va < t) a = m + 1; else b = m - 1; }
}

/*
 * Frame pacing: 30 fps (the console's) or 60 / 100 / 120 / 144 / unlocked (the "frame_rate" setting; the pack's
 * RECOMP_FRAME_RATES offers them; 2026-12-23).
 *
 * The engine (OROCHI 3) runs on the clock: each frame the system update fn_8125be7c sets its _deltaTime (+0xac) to
 * 1 / the measured frame rate (renderer +0xa0). The renderer's frame mode (+0x84, fn_8126ecaa: 0/2 = 60, 3 = 30, 4 = 20)
 * is the target rate and also the rate the animations are written in, so the game's own mode 3 stays at every rate.
 * fn_812705fe (r0: the renderer), once a frame before it queues the frame to libgxm, paces with sceDisplayGetVcount: mode 3
 * waits for the second vblank after the last frame's (the count at +0x4a60).
 *  - 30: the frame is held to the mode's period (33.3 ms) on the host's clock, as the console's slower frames held it.
 *  - 60 and above: the game's wait is ended at once; the runtime's vblank grid, at the setting's rate, paces.
 * What counts frames instead of time is corrected at the count itself: vk3_frame below.
 * RECOMP_VK3_PACE_TRACE=n logs the time, the frame, the mode and the frame rate every n frames.
 */
static uint32_t vk3_game_mode = 3;     /* the mode the game set (it sets 3) */
static int vk3_forced;                 /* we wrote 0 over it */
static uint64_t vk3_next_us;           /* when the next 30 fps frame may start */

static uint32_t vk3_mode_hz(uint32_t mode) { return mode == 0 || mode == 2 ? 60 : mode == 3 ? 30 : mode == 4 ? 20 : 60; }

void guest_clock_add_vblanks(uint32_t n);   /* runtime display.c (our patch 0004) */
int display_speed(void);                    /* runtime display.c (our patch 0005): the fast-forward, 1 normal */

static void vk3_keyicons(void);   /* (below: the key icons follow the bindings and the device, checked each frame) */
static void vk3_bar_tick(void);   /* (below: the battle bar's data) */
static uint32_t vk3_bar_menu;     /* (below: the menu that last filled its bar) */
uint32_t guest_call(Cpu *parent, uint32_t fn, uint32_t a0, uint32_t a1);
uint32_t guest_call4(Cpu *parent, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);
/* ---- the camp's Slots screen (Members > Slots): fn_811628ac opens it, loading its layout Menu/camp_menu_memb/
 * camp_menu_memb_short (the path at DAT_8165b378) into the screen's layer 0 (fn_8100ad1a). The layer (fn_8100978f(menu, 0))
 * keeps its nodes at +0x10c; a picture's node (class 0x81607e58) points at +0x7c to what is drawn: +0x38/+0x3c the place,
 * +0x48/+0x4c the size, +0xa8 the texture, +0xac..+0xb8 u0 v0 u1 v1. Both command crosses draw the icon atlas's D-pad cell
 * (u 0-0.125, v 0-0.5); keyicons.c draws set 1's keys there and set 2's at u 0.5-0.625, and set 2's cross (the lower one)
 * is pointed at it -- only while those pictures are in use (the gamepad keeps the game's D-pad on both). ---- */
int vk3_keyicons_short_on(void);   /* keyicons.c */
static uint32_t vk3_short_menu; static uint64_t vk3_short_at;
static struct { uint32_t node, draw, tex; } vk3_short_set2;
void recomp_hook_vk3_short_open(Cpu *c) { vk3_short_menu = c->r[0]; vk3_short_at = display_frames(); vk3_short_set2.node = 0; }
static int vk3_uv_is(uint32_t t, float u0, float v0, float u1, float v1) { return rdf(t + 0xac) == u0 && rdf(t + 0xb0) == v0 && rdf(t + 0xb4) == u1 && rdf(t + 0xb8) == v1; }
static void vk3_uv_set(uint32_t t, float u0, float v0, float u1, float v1) { float f[4] = {u0, v0, u1, v1}; for (int k = 0; k < 4; k++) { uint32_t w; memcpy(&w, &f[k], 4); WR32(t + 0xac + 4 * k, w); } }
static void vk3_short_tick(Cpu *c) {
	if (!vk3_short_menu) return;
	const int on = vk3_keyicons_short_on();
	if (!vk3_short_set2.node && on && display_frames() - vk3_short_at < 120) {   /* find set 2's cross, just after the screen opened */
		const uint32_t lo = guest_call(c, 0x8100978f, vk3_short_menu, 0), lt = lo >= 0x81000000u ? RD32(lo + 0x10c) : 0;
		uint32_t best = 0, bt = 0; float by = 0, other = 1e9f; int n = 0;
		for (uint32_t i = 0, z = 0; lt >= 0x81000000u && i < 600 && z < 6; i++) {
			const uint32_t nd = RD32(lt + 4 * i); if (nd < 0x81000000u) { z++; continue; } z = 0;
			if (RD32(nd) != 0x81607e58u) continue;
			const uint32_t t = RD32(nd + 0x7c); if (t < 0x81000000u || !vk3_uv_is(t, 0, 0, 0.125f, 0.5f)) continue;
			const float y = rdf(t + 0x3c); n++;
			if (!best || y > by) { if (best) other = by; best = nd; bt = t; by = y; } else if (y < other) other = y;
		}
		if (n == 2 && by > other) { vk3_short_set2.node = best; vk3_short_set2.draw = bt; vk3_short_set2.tex = RD32(bt + 0xa8); }
		if (getenv("RECOMP_VK3_KBM_TRACE") && (n == 2 || display_frames() - vk3_short_at == 119)) fprintf(stderr, "vk3 short: frame %llu: %d D-pad pictures, set 2's %s\n", (unsigned long long)display_frames(), n, vk3_short_set2.node ? "found" : "not found");
	}
	if (!vk3_short_set2.node) return;
	const uint32_t nd = vk3_short_set2.node, t = vk3_short_set2.draw;   /* still that picture? (the screen may be gone) */
	if (RD32(nd) != 0x81607e58u || RD32(nd + 0x7c) != t || RD32(t + 0xa8) != vk3_short_set2.tex) { vk3_short_set2.node = 0; vk3_short_menu = 0; return; }
	if (on && vk3_uv_is(t, 0, 0, 0.125f, 0.5f)) vk3_uv_set(t, 0.5f, 0, 0.625f, 0.5f);
	else if (!on && vk3_uv_is(t, 0.5f, 0, 0.625f, 0.5f)) vk3_uv_set(t, 0, 0, 0.125f, 0.5f);
	else if (!vk3_uv_is(t, 0, 0, 0.125f, 0.5f) && !vk3_uv_is(t, 0.5f, 0, 0.625f, 0.5f)) { vk3_short_set2.node = 0; vk3_short_menu = 0; }
}

/* The shops' minigames (Hell's High, Eternal Heaven): played on the Vita's screen by touch only (their own tutorial says
 * "touch the screen"), so with keyboard and mouse the mouse is the touch panel there -- a click a touch where the
 * pointer is, no Alt -- and the look again once the game is over (runtime patch 0012, window_touch_pointer_hint).
 * The sign: the minigame's own pictures held. Its menu (MENU_TYPE_FACILITY_HELLS_HIGH_MAIN 0x30, fn_81126734 /
 * ..._EROTICA_HEAVEN_MAIN 0x2e, fn_8112514a) lives only ~10 frames: it takes the minigame's pictures from the menu
 * manager (fn_8103c8e4(); fn_8100bbfe(m, id) counts them up in m+0x5c [id]) and the game itself then runs in the event's
 * script; the pictures are let go as the result window closes. Hell's High's: 0x2b 0x2c 0x34-0x3b 0x25 (table
 * 0x81565c1c), Eternal Heaven's: 0x2b-0x33 0x27 0x23 0x20 0x25 (0x815658f8); 0x2d-0x3b are theirs alone (0x2b, 0x2c,
 * 0x20-0x27 are shared). Checked in Hell's High (2026-12-16): held from the first whip to the result. Not for a gamepad
 * (it has its own touch cursor). The log says each change ("vk3 touch: ..."). */
void window_touch_pointer_hint(void) __attribute__((weak));
void display_set_speed(int k);   /* (runtime gfx/display.c) */
static float vk3_per30 = 1.0f;              /* frames in 1/30 s, evened out */
/* n frames of the console's 1/30 s in frames of the present rate: every time our own input counts that the player feels (a key held, a repeat) */
#define VK3_T(n) ((uint64_t)((float)(n) * vk3_per30 + 0.5f))
#include "vk3_framescan.h"   /* (test runs: which words count frames) */
static int vk3_device(void);
static int vk3_hold30;
static void vk3_touch_tick(Cpu *c) {
	static int was = -1;
	const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0), rc = m ? RD32(m + 0x5c) : 0;
	uint32_t id = 0;
	if (rc >= 0x81000000u) for (uint32_t i = 0x2d; i <= 0x3b && !id; i++) if (RD32(rc + i * 4)) id = i;
	const int on = id != 0; vk3_hold30 = on;   /* (its rules, sounds and key times are all counts of frames: it plays at the console's 30 fps) */
	if (on && was == 0 && getenv("RECOMP_VK3_PLAY_MINIGAME")) display_set_speed(1);   /* (a test's: fast-forward to the minigame, then the player's speed to try it by hand) */
	if (on != was) { fprintf(stderr, "vk3 touch: frame %llu: %s\n", (unsigned long long)display_frames(), on ? (id >= 0x34 ? "Hell's High minigame: the mouse is the touch screen" : "Eternal Heaven minigame: the mouse is the touch screen") : "no shop minigame: the mouse plays"); was = on; }
	if (on && vk3_device() != 2 && window_touch_pointer_hint) window_touch_pointer_hint();
}

/* The mouse in the menus (stage 3, 2026-12-16): a free pointer over the game's own menus, which know no touch (runtime
 * patch 0013, window_menu_pointer_hint). Only over a menu we have described (its items' places); elsewhere the mouse keeps
 * to what it did. vk3_menu_ptr_tick finds the open menu each frame (the menu manager fn_8103c8e4()'s +0x74, its class by
 * vtable); game_kbm_input asks for the pointer while it is there and in front. So far: the camp's top (CAMP_TOP 6, vtable 0x81610318). */
void window_menu_pointer_hint(int own_cursor) __attribute__((weak));
static uint32_t vk3_menu_obj, vk3_menu_cls;   /* the described menu open now (0: none) and its vtable */
static int vk3_trace(void);   /* (below: RECOMP_VK3_KBM_TRACE=1) */
static const uint32_t *vk3_pk; static int vk3_pk_n;   /* (RECOMP_VK3_POKE's held words: offset, value) */
static long vk3_cm_req = -1, vk3_cm_req_type;   /* a menu to open (RECOMP_VK3_CALL_MENU's way) asked by the survey below */
static volatile int vk3_sv_on, vk3_sv_px = -1, vk3_sv_py = -1; static volatile int vk3_sv_wheel; static volatile uint32_t vk3_sv_press;   /* the survey's pointer (-1: off the picture), its clicks */
static uint64_t vk3_mp_from, vk3_mp_until, vk3_mp_next; static uint32_t vk3_mp_bits;   /* (the menu pointer's timed press, below) */
/* the open menus' stack (the manager's MENU_TYPE_* numbers, +0xb0..+0xb4) as one number: 0 none open */
static uint32_t vk3_menu_stack_sig(Cpu *c) {
	const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0), sb = m ? RD32(m + 0xb0) : 0, se = m ? RD32(m + 0xb4) : 0;
	if (sb < 0x81000000u || se <= sb || se - sb >= 0x100) return 0;
	uint32_t h = 2166136261u; for (uint32_t p = sb; p < se; p += 4) h = (h ^ RD32(p)) * 16777619u;
	return h | 1;
}
/* the help bar on screen (recomp_hook_vk3_helpbar's last fill): each slot's plate (its right end, x), whether it has a
 * label (a key the menu takes there), the labels' y; live while the open menus are the ones it was filled under */
static struct { uint32_t sig, lab[7]; float plate[7], y; int has[7], live; } vk3_hb;
/* The menus' shared list (stage 3, 2026-12-17; work/stage3/survey1..3): no menu knows touch and each moves its own cursor,
 * but 70 of the menu manager's 116 views share one list base (fn_8119d3fe: key handler 0x8119d9f0 at vtable +0x38, the
 * index [[view+0xac]+0x14]) and 66 draw their cursor with one shared class (vtable 0x81607cb0, fn_8100285c, 0x150 bytes,
 * owned by the view at its own offset). The cursor holds where it stands: +0xb0 + 8*i the place of its layer i (fn_81002a5e;
 * the view's update copies the selected row node's x,y there). One layer: the place is the selected row's node -- the other
 * rows are the nodes next to it in the view's layout, as long as they keep the same step (options: nodes 0..10, 26 apart).
 * Several layers (+0x8c, e.g. 10 in the item lists): one per visible row, the lit one has bit 0x10 of its node 0's +0x10
 * clear. The list in front: of the open views with such a list, the last to open or to move its cursor. The hit box about a
 * row: the cursor's own drawn parts (its highlight bar), at most the step between rows. Views: mgr+0x3c [i], open while
 * mgr+0x5c [i] > 0 (fn_8100bbfe / fn_8100bc1a). */
typedef struct {
	int ok, vi, n, cur, vert;   /* a list in front; its view; its rows; the lit row (-1: none); index + 1 is down (else right) */
	int page, pages;            /* a list in pages (the shop's goods: ← / → turn them): this page, how many; 0: not in pages */
	int ix, lo, hi;             /* the shared list's index [[view+0xac]+0x14] and the range it wraps round in, view +0xb4 .. +0xb8
	                             * (fn_8119d9f0: ↑ at lo goes to hi, ↓ at hi to lo); ix -1: not that list */
	int tx, tix[24];            /* tx: tix[row] = the row's index (the looks: only some of the items have a place); else worked out */
	int gr;                     /* a grid: rows in a column, the columns one after another (the titles: 8, two columns); 0 none */
	int col;                    /* only ↑ / ↓ walk the rows, wherever they stand: ← / → change a value (the character making) */
	int sex;                    /* the character making's gender list, open beside the races */
	int spend;                  /* a click on a row's value is → (the bonus points: one more point; the wheel over it ← / →) */
	int arrows;                /* with any: x/y[0] its ▲ (+1), x/y[1] its ▼ (-1) -- the number window's arrows, clicked
	                             * or held; a click elsewhere is still ○ */
	uint32_t own; float ol[24], or_[24];   /* rows with a box of their own (bit i): the order list's button, the stats' plates; from their place */
	int any;                    /* no rows: a left click anywhere is ○ (the number window) */
	uint32_t nav;               /* a move table (the skill tree): rows of 4 slot numbers, up / down / left / right; 0: none */
	int vals;                   /* rows with values that ← / → change (vk3_vals_tick): vn[i] values at vx[i][k], vc[i] the chosen (-1: none) */
	int vn[24], vc[24]; float vx[24][4];
	uint32_t view;              /* the shared list's view (ix >= 0) */
	float x[24], y[24];         /* each row's place (the cursor's place on it) */
	float l, r, t, b;           /* the hit box about a row's place */
} Vk3Ls;
/* (the lists are described on the game's thread (vk3_list_tick) and read where it reads its controls: another thread. Each keeps its own
 * copy, handed over whole -- before, a click met the list half made, "none", and was lost now and then: 2026-12-22 s5_op) */
typedef struct { int n; float x[32], y[32], hw[32], hh[32]; int kind[32]; } Vk3Rar;   /* (kind: the column of tex) */
static Vk3Ls vk3_lw, vk3_lpub, vk3_ls;      /* made by the tick; handed over; the reader's */
static Vk3Rar vk3_rarw, vk3_rarpub, vk3_rar;
static int vk3_ls_lock;
static void vk3_ls_give(void) { while (__atomic_exchange_n(&vk3_ls_lock, 1, __ATOMIC_ACQUIRE)) ; vk3_lpub = vk3_lw; vk3_rarpub = vk3_rarw; __atomic_store_n(&vk3_ls_lock, 0, __ATOMIC_RELEASE); }
static void vk3_ls_take(void) { while (__atomic_exchange_n(&vk3_ls_lock, 1, __ATOMIC_ACQUIRE)) ; vk3_ls = vk3_lpub; vk3_rar = vk3_rarpub; __atomic_store_n(&vk3_ls_lock, 0, __ATOMIC_RELEASE); }
static struct { int n, cur; uint32_t view; uint64_t at; float x[3], y[3], hw[3], hh[3]; } vk3_tmenu;   /* the title's menu (recomp_hook_vk3_title) */
static uint32_t vk3_ls_cursor[0x74][4]; static uint8_t vk3_ls_scanned[0x74];
static uint64_t vk3_ls_act[0x74], vk3_ls_open[0x74]; static int32_t vk3_ls_state[0x74];
/* Arrows drawn in the front list's rows (the character making, 2026-12-22): found by their pictures in the view's layout, as
 * vk3_arw_lay does (the file's signature: textures, parts, frames, tracks): ‹ › change the row's value (← / →), ▲ ▼ stand
 * over / under a list with more rows. */
static const struct { uint32_t sig[4]; int8_t tex[4]; } vk3_rar_lay[] = {   /* (tex: ‹ › ▲ ▼; -1 none) */
	{ {17, 188, 22, 49}, {10, 11, 12, 2} },   /* Menu/chmake/chmake_set_out.ana: chmake_mark_00 / _01, chmake_set_out_arw_01 / _00 */
	{ {14, 54, 14, 32}, {9, 10, -1, -1} },    /* chmake_set_kikai_out.ana: chmake_mark_00 / _01 */
	{ {14, 79, 24, 62}, {8, 9, -1, -1} },     /* chmake_set_job.ana: chmake_mark_00 / _01 */
};
static void vk3_rar_find(uint32_t v) {
	vk3_rarw.n = 0;
	const uint32_t la = RD32(v + 0x80);
	for (int Li = 0; la >= 0x81000000u && la < 0xe0000000u && Li < 6; Li++) {
		const uint32_t ly = RD32(la + 4 * (uint32_t)Li), t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
		if (t < 0x81000000u || t >= 0xe0000000u) break;
		for (int i = 0; i < 512 && vk3_rarw.n < 32; i++) {
			const uint32_t nd = RD32(t + 4 * (uint32_t)i); if (nd < 0x81000000u || nd >= 0xe0000000u || (RD32(nd) >> 24) != 0x81) break;
			if ((RD32(nd + 0x10) & 0x10) || !(rdf(nd + 0x2c) > 0.05f) || (int32_t)RD32(nd + 0x58) < 0) continue;
			const uint32_t L = RD32(nd + 0xc); if (L < 0x81000000u || L >= 0xe0000000u) continue;
			int q = -1; for (int k = 0; k < (int)(sizeof vk3_rar_lay / sizeof vk3_rar_lay[0]) && q < 0; k++)
				if (RD32(L + 4) == vk3_rar_lay[k].sig[0] && RD32(L + 8) == vk3_rar_lay[k].sig[1] && RD32(L + 0xc) == vk3_rar_lay[k].sig[2] && RD32(L + 0x10) == vk3_rar_lay[k].sig[3]) q = k;
			if (q < 0) break;   /* (a layer is one layout: none of ours) */
			const int32_t fi = (int32_t)RD32(nd + 0x5c) + (int32_t)RD32(nd + 0x8c); if (fi < 0 || fi >= (int32_t)vk3_rar_lay[q].sig[2]) continue;
			const uint32_t fr = RD32(L + 0x18), lst = fr >= 0x81000000u && fr < 0xe0000000u ? RD32(fr + 4 * (uint32_t)fi) : 0; if (lst < 0x81000000u || lst >= 0xe0000000u) continue;
			const int32_t pi = (int32_t)RD32(lst); if (pi < 0 || pi >= (int32_t)vk3_rar_lay[q].sig[1]) continue;
			const uint32_t pt = RD32(L + 0x14) + 0x60 * (uint32_t)pi; int kd = -1;
			for (int k = 0; k < 4; k++) if (vk3_rar_lay[q].tex[k] >= 0 && RD32(pt) == (uint32_t)vk3_rar_lay[q].tex[k]) kd = k;
			const float x = rdf(nd + 0x18) + rdf(pt + 0x20), y = rdf(nd + 0x1c) - rdf(pt + 0x24);
			if (kd < 0 || !(x > 0 && x < 960 && y > 0 && y < 544)) continue;
			const float w = fabsf(rdf(pt + 0x18) - rdf(pt + 0x10)) * fabsf(rdf(pt + 0x40)), h = fabsf(rdf(pt + 0x1c) - rdf(pt + 0x14)) * fabsf(rdf(pt + 0x44));
			vk3_rarw.x[vk3_rarw.n] = x; vk3_rarw.y[vk3_rarw.n] = y; vk3_rarw.hw[vk3_rarw.n] = w / 2; vk3_rarw.hh[vk3_rarw.n] = h / 2 < 13 ? h / 2 : 13; vk3_rarw.kind[vk3_rarw.n++] = kd;
		} }
}
static uint32_t vk3_cur_layer(uint32_t o, int i) {   /* the cursor's layer i, group 0 (fn_81009798 / fn_8100978e as fn_81003394 picks) */
	if ((int32_t)RD32(o + 0x8c) > 0) { const uint32_t g = RD32(o + 0x90), b = g >= 0x81000000u ? RD32(g) : 0; return b >= 0x81000000u ? b + 0x140u * (uint32_t)i : 0; }
	const uint32_t la = RD32(o + 0x80); return la >= 0x81000000u && !i ? RD32(la) : 0;
}
static int vk3_cur_lit(uint32_t o, int i) {
	const uint32_t L = vk3_cur_layer(o, i), nt = L >= 0x81000000u ? RD32(L + 0x10c) : 0, n0 = nt >= 0x81000000u ? RD32(nt) : 0;
	return n0 >= 0x81000000u && n0 < 0xe0000000u && !(RD32(n0 + 0x10) & 0x10);
}
static int vk3_node_ok(uint32_t n) { return n >= 0x81000000u && n < 0xe0000000u && (RD32(n) >> 24) == 0x81; }
/* a layout node's drawn parts, added to the box x0..x1 x y0..y1 (frame: node +0x5c + +0x8c, -1 none; L = node+0xc: parts
 * L+0x14, 0x60 each, part lists L+0x18 [frame] ending -1; a part: +0x10..+0x1c its rect in the atlas, +0x20/+0x24 its
 * offset, y up, +0x40/+0x44 its scale); only parts whose middle is within ylo..yhi and at most maxh high */
static float vk3_iv[96][2]; static int vk3_niv;   /* (the x spans of the parts found, for vk3_row_box) */
static void vk3_node_parts(uint32_t n, float ylo, float yhi, float maxh, float *x0, float *x1, float *y0, float *y1) {
	const int32_t fi = (int32_t)RD32(n + 0x5c) + (int32_t)RD32(n + 0x8c); if (fi < 0 || fi >= 4096 || (RD32(n + 0x10) & 0x10)) return;
	if ((int32_t)RD32(n + 0x58) < 0) return;   /* (a place-marker node, no animation: not drawn; its "frame 0" is the layout's first list) */
	const uint32_t ly = RD32(n + 0xc); if (ly < 0x81000000u || ly >= 0xe0000000u) return;
	const uint32_t parts = RD32(ly + 0x14), fr = RD32(ly + 0x18), lst = fr >= 0x81000000u && fr < 0xe0000000u ? RD32(fr + 4 * (uint32_t)fi) : 0;
	for (int j = 0; lst >= 0x81000000u && lst < 0xe0000000u && j < 8; j++) {
		const int32_t pi = (int32_t)RD32(lst + 4 * (uint32_t)j); if (pi < 0) break;
		const uint32_t pt = parts + 0x60 * (uint32_t)pi;
		const float w = fabsf(rdf(pt + 0x18) - rdf(pt + 0x10)) * fabsf(rdf(pt + 0x40)), h = fabsf(rdf(pt + 0x1c) - rdf(pt + 0x14)) * fabsf(rdf(pt + 0x44));
		const float cx = rdf(n + 0x18) + rdf(pt + 0x20), cy = rdf(n + 0x1c) - rdf(pt + 0x24);
		if (!(w > 0 && w < 900 && h > 0 && h <= maxh && cx > -100 && cx < 1060 && cy >= ylo && cy <= yhi)) continue;
		if (cx - w / 2 < *x0) *x0 = cx - w / 2; if (cx + w / 2 > *x1) *x1 = cx + w / 2; if (cy - h / 2 < *y0) *y0 = cy - h / 2; if (cy + h / 2 > *y1) *y1 = cy + h / 2;
		if (vk3_niv < 96) { vk3_iv[vk3_niv][0] = cx - w / 2; vk3_iv[vk3_niv][1] = cx + w / 2; vk3_niv++; }
	}
}
/* the lit row's width on screen: the cursor's own drawn parts (layer i, both groups: the arrow, a bar) and the view's layout
 * parts at the row's height (its plate, text, icons), at most a row high -- only the run of them joined to the cursor (gaps
 * under 24 points), not what stands in another column or panel at the same height */
static int vk3_row_box(uint32_t o, int i, uint32_t v, float px, float py, float gap, float *l, float *r) {
	float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
	const float ylo = py - gap / 2, yhi = py + gap / 2, maxh = gap * 1.5f;
	vk3_niv = 0;
	for (int gi = 0; gi < 2 && o; gi++) {   /* (no cursor object: the view's own parts alone) */
		uint32_t L = vk3_cur_layer(o, i);
		if (gi) { if ((int32_t)RD32(o + 0x8c) > 0) { const uint32_t g = RD32(o + 0x90), bs = g >= 0x81000000u ? RD32(g + 4) : 0; L = bs >= 0x81000000u ? bs + 0x140u * (uint32_t)i : 0; }
		          else { const uint32_t la = RD32(o + 0x80); L = la >= 0x81000000u && !i ? RD32(la + 4) : 0; } }
		const uint32_t nt = L >= 0x81000000u && L < 0xe0000000u ? RD32(L + 0x10c) : 0;
		for (int k = 0; nt >= 0x81000000u && nt < 0xe0000000u && k < 32; k++) { const uint32_t n = RD32(nt + 4 * k); if (!vk3_node_ok(n)) break; vk3_node_parts(n, ylo, yhi, maxh, &x0, &x1, &y0, &y1); }
	}
	float a0 = px, a1 = px; if (x1 > x0) { if (x0 < a0) a0 = x0; if (x1 > a1) a1 = x1; }   /* (the seed: the cursor's parts and its place) */
	const uint32_t la = RD32(v + 0x80);
	for (int Li = 0; la >= 0x81000000u && la < 0xe0000000u && Li < 6; Li++) {
		const uint32_t ly = RD32(la + 4 * (uint32_t)Li), t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
		if (t < 0x81000000u || t >= 0xe0000000u) break;
		for (int k = 0; k < 512; k++) { const uint32_t n = RD32(t + 4 * (uint32_t)k); if (!vk3_node_ok(n)) break; vk3_node_parts(n, ylo, yhi, maxh, &x0, &x1, &y0, &y1); }
	}
	for (int grown = 1; grown; ) { grown = 0; for (int k = 0; k < vk3_niv; k++) if (vk3_iv[k][1] >= a0 - 24 && vk3_iv[k][0] <= a1 + 24 && (vk3_iv[k][0] < a0 || vk3_iv[k][1] > a1)) {
		if (vk3_iv[k][0] < a0) a0 = vk3_iv[k][0]; if (vk3_iv[k][1] > a1) a1 = vk3_iv[k][1]; grown = 1; } }
	x0 = a0; x1 = a1;
	{ static int dbg = -1; if (dbg < 0) dbg = getenv("RECOMP_VK3_ROWBOX_TRACE") != 0;   /* (research: the parts a row's box is made of) */
	  if (dbg) { fprintf(stderr, "vk3 rowbox: %.0f,%.0f gap %.0f -> %.0f..%.0f:", px, py, gap, x0, x1); for (int k = 0; k < vk3_niv; k++) fprintf(stderr, " [%.0f %.0f]", vk3_iv[k][0], vk3_iv[k][1]); fprintf(stderr, "\n"); } }
	if (x1 - x0 < 16 || x1 - x0 > 960) return 0;
	*l = x0 - px; *r = x1 - px; return 1;
}
/* the list that takes the keys: the game calls the shared list base's key handler (fn_8119d9f0, vtable +0x38; codes 4..9
 * the arrows and more) only on the list in front -- views may be open and keep a cursor's place while another list has
 * the keys (the item list's views 4 and 10: the "use on whom" member list waits hidden, then the item list waits behind
 * it; 2026-12-17). Hook vk3_list_key (pack.toml). */
/* (A list's own "active" byte -- the item list's +0xbc, the member list's +0xe0 -- is set by each class's own non-virtual
 * setter, called by its controller (fn_811487be from CAMP_ITEM_LIST): no shared place to learn focus from but the keys.) */
static struct { uint32_t view; int on; uint64_t at; } vk3_vact[16];
static void vk3_view_mark(uint32_t v, int on, uint64_t f) {
	int k = 0, old = 0; for (; k < 16 && vk3_vact[k].view != v; k++) if (vk3_vact[k].at < vk3_vact[old].at) old = k;
	if (k == 16) k = old;
	vk3_vact[k].view = v; vk3_vact[k].on = on; vk3_vact[k].at = f;
}
static int vk3_view_state(uint32_t v, uint64_t *at) { for (int k = 0; k < 16; k++) if (vk3_vact[k].view == v && v) { *at = vk3_vact[k].at; return vk3_vact[k].on; } return -1; }
/* The pointer's jump (2026-12-22, the user: the light walked through every row): the arrow pressed for a far row finds the index
 * already next to that row, so the game's own single step (its sound, its description) lands on it. Asked by the reader's thread
 * (vk3_list_frame), done here, on the game's, before fn_8119d9f0 steps: codes 8 / 9 are index + 1 / - 1 in the range +0xb4..+0xb8,
 * 4 / 5 (fn_8119d980 / fn_8119d90c, most lists) the next / the one before among the rows of the page ([+0xac]+8..+0xc, 16
 * bytes each: the row before, the next...; the page [[+0xb0]+8]) while there are items (+0xa8). */
static volatile uint32_t vk3_jmp_view; static volatile int vk3_jmp_to, vk3_jmp_no;   /* (no: 1 landed, 2 refused -- no item there) */ static volatile uint64_t vk3_jmp_at;
static volatile uint32_t vk3_set_view; static volatile int vk3_set_to;   /* (an index to be put there by the tick) */
/* The pointer's arrow in the very frame it is wanted (2026-12-22, the user: the light trailed behind the hand -- an arrow pressed on the
 * pad took 2 frames to arrive and 3 to repeat). fn_8112b780 copies the pad (fn_810c3b8e: +0 held, +2 pressed, +4 pressed or repeating;
 * up right down left bits 12..15) for the menus each frame they may take keys: the arrow goes in just before it, held by nobody. While
 * the game blocks its menus' keys it is not called and the arrow waits. 1: wanted, 2: given, 0: given and the lists read again since. */
static volatile int vk3_now_st; static volatile uint32_t vk3_now_bits;
/* ... and where to is asked here too, every frame the menu takes keys: the row the pointer is on (vk3_hv, from the reader) against the lit
 * one as the lists stand now, one arrow with the index put beside that row -- so the light is under the pointer in the next picture
 * however fast the hand goes. One try for a row from a row; what does not move is left to the reader's slower way. */
static struct { volatile int on; volatile float x, y; } vk3_hv; static uint8_t vk3_own_keys[256] = { [11] = 1, [23] = 1, [24] = 1 };
static int vk3_hv_row(const __typeof__(vk3_lpub) *L, float x, float y) { for (int i = 0; i < L->n; i++) if (fabsf(L->x[i] - x) < 1 && fabsf(L->y[i] - y) < 1) return i; return -1; }
/* The one way for every menu (2026-12-22, after the user's "why a crutch for each menu"): fn_8136ae74 runs each open menu's controller once a
 * frame (its vtable +0x38), and that asks fn_8112ba5e for the arrows in the copied pad. So before its own turn the controller is run with one
 * arrow in the pad again and again, all within the frame, until the list's index is the row under the pointer: the game's own steps, with what
 * each menu skips, wraps or redraws. Nothing about a menu is assumed but where its rows stand. Sounds of the steps: the first only. */
static volatile int vk3_keys_ok, vk3_mute, vk3_hv_no; static volatile float vk3_hv_nx, vk3_hv_ny; static uint32_t vk3_ctl[256];
static uint32_t vk3_nav_step(uint32_t nav, int a, int b, int *dist);
void recomp_hook_vk3_menu_nokeys(Cpu *c) { (void)c; vk3_keys_ok = 0; }
void recomp_hook_vk3_sound(Cpu *c) { vk3_snd_n++; if (vk3_mute && c->r[0] != 0xffffffffu && vk3_mute++ > 1) c->r[0] = 0xffffffffu; }   /* (-1: the game's own "nothing") */
/* (the menus run on one thread, the frame's end -- vk3_list_tick, which reads the lists -- on another: a walk half done was read as the list.
 * One at a time, whoever comes second leaves it for its next frame; and for 2 frames after a walk, until the list has drawn itself anew,
 * the rows stay as they were with the reached one lit) */
static int vk3_walk_lock; static volatile uint64_t vk3_walk_at; static volatile uint32_t vk3_walk_view; static volatile int vk3_walk_cur, vk3_walk_ix;
/* walks to the row with index `to`; 1 there, 0 no key taken, -1 it cannot be reached */
static int vk3_walk(Cpu *c, uint32_t o, const __typeof__(vk3_lpub) *L, const int *ix, int t, uint32_t lb, int *steps) {
	int many = 0; for (int i = 1; i < L->n; i++) if (fabsf(L->x[i] - L->x[0]) > 2 && fabsf(L->y[i] - L->y[0]) < 400) many = 1;
	for (int order = L->col || L->gr || (!many && !L->nav); order < (L->nav ? 1 : many && !L->col && !L->gr ? 3 : 2); order++) {   /* (2: along the longer side first -- the shortcuts' cross: from its top the right one is → though it stands lower) */
		uint64_t seen = 0;
		for (int k = 0; k < 40; k++) {
			const int now = (int32_t)RD32(lb + 0x14); int a = -1; if (now == ix[t]) return 1;
			if (now < 0 || now > 63 || (seen >> now & 1)) break;
			seen |= 1ull << now; for (int i = 0; i < L->n; i++) if (ix[i] == now) { a = i; break; }
			const int d = a >= 0 ? t - a : ix[t] - now; const float dx = a >= 0 ? L->x[t] - L->x[a] : 0, dy = a >= 0 ? L->y[t] - L->y[a] : (float)d; uint32_t b; int dist = 0;
			if (L->nav && !order) { b = vk3_nav_step(L->nav, now, ix[t], &dist); if (!b) return -1; }
			else if (order == 2) b = fabsf(dx) > fabsf(dy) ? (dx > 0 ? 0x20u : 0x80u) : (dy > 0 ? 0x40u : 0x10u);
			else if (!order) b = fabsf(dy) > 2 ? (dy > 0 ? 0x40u : 0x10u) : (dx > 0 ? 0x20u : 0x80u);
			else b = L->vert || L->gr || L->col || fabsf(dy) > 2 ? (d > 0 ? 0x40u : 0x10u) : (d > 0 ? 0x20u : 0x80u);
			const uint16_t m = b == 0x10u ? 0x1000 : b == 0x20u ? 0x2000 : b == 0x40u ? 0x4000 : 0x8000;
			memset(G(0x81657ed8u), 0, 24); *(uint16_t *)G(0x81657edau) = m; *(uint16_t *)G(0x81657edcu) = m;
			guest_call(c, RD32(RD32(o) + 0x38), o, 0);
			if ((int32_t)RD32(lb + 0x14) == now) { if (!*steps && !many) return 0; break; }
			++*steps; }
	}
	return (int32_t)RD32(lb + 0x14) == ix[t] ? 1 : *steps ? -1 : 0;
}
void recomp_hook_vk3_menu_ctl(Cpu *c) {
	static uint32_t off_v; static int off, was_ix; static uint32_t was_v;
	static __typeof__(vk3_lpub) own; const __typeof__(vk3_lpub) *L = &own; const uint32_t o = c->r[0];
	if (!vk3_keys_ok) return;
	while (__atomic_exchange_n(&vk3_ls_lock, 1, __ATOMIC_ACQUIRE)) ;
	own = vk3_lpub; __atomic_store_n(&vk3_ls_lock, 0, __ATOMIC_RELEASE);
	const uint32_t v = L->view;
	if ( !L->ok || !v || L->vi < 0 || L->vi >= 200 || L->n < 2 || L->n > 24 || o < 0x81000000u) return;
	const uint32_t lb = RD32(v + 0xac); if (lb < 0x81000000u || lb >= 0xe0000000u) return;
	const int now = (int32_t)RD32(lb + 0x14); int ix[24];
	/* (a list that scrolls: its index stands so far from the lit place; taken while both rest) */
	if (now == L->ix && was_v == v && was_ix == now && L->cur >= 0) { off = L->ix - L->cur; off_v = v; }
	was_v = v; was_ix = now;
	static uint64_t ctl_at[256]; if (vk3_ctl[L->vi] == o) ctl_at[L->vi] = display_frames();   /* (its controller still runs; the shop's counters share a list, each with a controller of its own) */
	if (!vk3_hv.on || vk3_now_st) return;
	const int t = vk3_hv_row(L, vk3_hv.x, vk3_hv.y); if (t < 0 || (vk3_ctl[L->vi] && vk3_ctl[L->vi] != o && display_frames() - ctl_at[L->vi] < 3)) return;
	const int grid = L->gr > 0 && L->cur >= 0 && !L->nav && L->ix == L->cur % L->gr && L->n > L->gr, dcol = grid ? t / L->gr - L->cur / L->gr : 0;
	for (int i = 0; i < L->n; i++) ix[i] = L->tx ? L->tix[i] : L->nav ? i : grid ? (i / L->gr == t / L->gr ? i % L->gr : -1) : L->hi > L->lo && off_v == v ? i + off : i;
	if (!L->tx && !L->nav && !grid && off_v == v && off && L->hi <= L->lo) return;   /* (places that are not indices, and nobody said how) */
	if (__atomic_exchange_n(&vk3_walk_lock, 1, __ATOMIC_ACQUIRE)) return;
	uint32_t keep[6]; memcpy(keep, G(0x81657ed8u), 24); int steps = 0, got = 1; vk3_mute = 1;
	if (dcol) { memset(G(0x81657ed8u), 0, 24); *(uint16_t *)G(0x81657edau) = *(uint16_t *)G(0x81657edcu) = dcol > 0 ? 0x2000 : 0x8000; guest_call(c, RD32(RD32(o) + 0x38), o, 0); }   /* (the column first; the row in the next frame) */
	else if (ix[t] < 0) got = 0;
	else if (now != ix[t]) { got = vk3_walk(c, o, L, ix, t, lb, &steps);
		if (got < 0) { int s = -1, k = 0; for (int i = 0; i < L->n; i++) if (ix[i] == now) s = i;   /* (a row the game steps over: back to where the light was) */
			if (s >= 0) vk3_walk(c, o, L, ix, s, lb, &k);
			vk3_hv_nx = L->x[t]; vk3_hv_ny = L->y[t]; __atomic_store_n(&vk3_hv_no, 1, __ATOMIC_RELEASE); }
		if (steps) { vk3_ctl[L->vi] = o; ctl_at[L->vi] = display_frames(); } }
	vk3_mute = 0; memcpy(G(0x81657ed8u), keep, 24);
	if (steps) { const int at = (int32_t)RD32(lb + 0x14); int a = -1; for (int i = 0; i < L->n; i++) if (ix[i] == at) { a = i; break; }
		if (a >= 0) { vk3_walk_cur = a; vk3_walk_ix = at; vk3_walk_view = v; vk3_walk_at = display_frames(); } }
	__atomic_store_n(&vk3_walk_lock, 0, __ATOMIC_RELEASE);
	if (vk3_trace() && (steps || dcol)) fprintf(stderr, "vk3 ptr: frame %llu: walk: list view %d, index %d -> %d, row %d %s, %d steps\n", (unsigned long long)display_frames(), L->vi, now, (int)RD32(lb + 0x14), t, dcol ? "column" : got > 0 ? "reached" : "not reached", steps);
}
void recomp_hook_vk3_menu_pad(Cpu *c) {
	vk3_keys_ok = 1;
	if (vk3_now_st != 1) return;
	const uint32_t pad = guest_call(c, 0x810c3b8f, 0, 0); if (pad < 0x81000000u) return;
	if (vk3_set_view) { const uint32_t lb = RD32(vk3_set_view + 0xac); if (lb >= 0x81000000u && lb < 0xe0000000u) WR32(lb + 0x14, (uint32_t)vk3_set_to); vk3_set_view = 0; }
	const uint32_t b = vk3_now_bits, m = (b & 0x10u ? 0x1000u : 0) | (b & 0x20u ? 0x2000u : 0) | (b & 0x40u ? 0x4000u : 0) | (b & 0x80u ? 0x8000u : 0);
	*(uint16_t *)G(pad + 2) |= (uint16_t)m; *(uint16_t *)G(pad + 4) |= (uint16_t)m;
	vk3_now_st = 2;
	if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: arrow 0x%x given\n", (unsigned long long)display_frames(), b);
}
void recomp_hook_vk3_list_key(Cpu *c) {
	if (getenv("RECOMP_VK3_KEY_STACK")) { static uint32_t seen; if (seen != c->r[0]) { seen = c->r[0]; fprintf(stderr, "vk3 stack: list 0x%x lr %x:", c->r[0], c->r[14]);   /* (research: the return addresses above it) */
		for (uint32_t i = 0, k = 0; i < 400 && k < 24; i++) { const uint32_t w = RD32(c->r[13] + 4 * i); if ((w & 1) && w > 0x81000000u && w < 0x81454000u) { fprintf(stderr, " %x", w); k++; } } fprintf(stderr, "\n"); } }
	const uint64_t f = display_frames(); vk3_view_mark(c->r[0], 1, f);
	const uint32_t code = c->r[1];
	if (vk3_jmp_view && c->r[0] == vk3_jmp_view && (code == 8 || code == 9 || code == 4 || code == 5)) {
		const uint32_t v = c->r[0], lb = RD32(v + 0xac), pg = RD32(v + 0xb0); int lo = (int32_t)RD32(v + 0xb4), hi = (int32_t)RD32(v + 0xb8); const int to = vk3_jmp_to;
		const int ok = f - vk3_jmp_at <= 8 && lb >= 0x81000000u && lb < 0xe0000000u;
		if (ok && code < 8) { const int rows = (int32_t)(RD32(lb + 0xc) - RD32(lb + 8)) / 16, items = (int32_t)RD32(v + 0xa8), page = pg >= 0x81000000u && pg < 0xe0000000u ? (int32_t)RD32(pg + 8) : 0;
			lo = 0; hi = rows - 1; if (items - page * rows - 1 < hi) hi = items - page * rows - 1; }
		if (ok && to >= lo && to <= hi) {
			int from = !(code & 1) ? to - 1 : to + 1;
			if (code < 8) { const uint32_t e = RD32(lb + 8); const int now = (int32_t)RD32(lb + 0x14); from = -1;   /* (the row whose own next / before is the one wanted: the nearest) */
				for (int i = lo; i <= hi; i++) if ((int32_t)RD32(e + 16 * (uint32_t)i + (code == 4 ? 4 : 0)) == to && i != to && (from < 0 || abs(i - now) < abs(from - now))) from = i; }
			if (from >= lo && from <= hi) {
				if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: jump: index %d -> %d\n", (unsigned long long)f, (int)RD32(lb + 0x14), to);
				WR32(lb + 0x14, (uint32_t)from); vk3_jmp_no = 1; }
		}
		else if (ok && code < 8 && hi >= lo) {   /* (an empty place under the list: the step comes back to where the light is) */
			const uint32_t e = RD32(lb + 8); const int now = (int32_t)RD32(lb + 0x14); vk3_jmp_no = 2;
			for (int i = lo; i <= hi; i++) if ((int32_t)RD32(e + 16 * (uint32_t)i + (code == 4 ? 4 : 0)) == now) { WR32(lb + 0x14, (uint32_t)i); break; }
		}
		vk3_jmp_view = 0;
	}
	if (vk3_trace()) fprintf(stderr, "vk3 key: frame %llu: list 0x%x code %u\n", (unsigned long long)f, c->r[0], c->r[1]);
}
/* the choice window's step up / down (fn_811ac21c, fn_811ac260: the lit choice +0xc0) and the talk's (fn_811b2d50, step 5, on 0xc up and
 * 0xe down: +0x4c), jumped to the same way */
static void vk3_jmp_choice(uint32_t w, uint32_t at, int dn) {
	if (!w || vk3_jmp_view != w) return;
	const int from = dn ? vk3_jmp_to - 1 : vk3_jmp_to + 1; vk3_jmp_view = 0;
	if (display_frames() - vk3_jmp_at > 8 || from < 0 || from > 8) return;
	if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: jump: choice %d -> %d\n", (unsigned long long)display_frames(), (int)RD32(w + at), dn ? from + 1 : from - 1);
	WR32(w + at, (uint32_t)from);
}
void recomp_hook_vk3_choice_up(Cpu *c) { vk3_jmp_choice(c->r[0], 0xc0, 0); }
void recomp_hook_vk3_choice_down(Cpu *c) { vk3_jmp_choice(c->r[0], 0xc0, 1); }
void recomp_hook_vk3_talk_choice(Cpu *c) {
	const uint32_t w = c->r[0]; if (!w || vk3_jmp_view != w || RD32(w + 8) != 5) return;
	const uint32_t pad = guest_call(c, 0x810c3b8f, 0, 0);
	if (guest_call(c, 0x810c3d69, pad, 0xc)) vk3_jmp_choice(w, 0x4c, 0);
	else if (guest_call(c, 0x810c3d69, pad, 0xe)) vk3_jmp_choice(w, 0x4c, 1);
}
/* the camp's tabs: fn_81168ac4 turns to the next one, 6 frames a tab, and takes no step before it is there. For an icon further
 * along the row it finds the tab before the wanted one already turned to (the rows of the tab left put away as it does itself) */
static volatile int vk3_tab_to = -1; static volatile uint64_t vk3_tab_at;
void recomp_hook_vk3_tab_next(Cpu *c) {
	const uint32_t o = c->r[0]; const int to = vk3_tab_to; if (to < 0) return;
	const uint32_t lo = guest_call(c, 0x8100978f, o, 0), t = lo ? RD32(lo + 0x10c) : 0, n7 = t ? RD32(t + 28) : 0; const int tab = (int32_t)RD32(o + 0xa8);
	if (!n7 || tab < 0 || tab > 6 || (int)rdf(n7 + 0x60) != tab * 6) return;
	vk3_tab_to = -1; if (display_frames() - vk3_tab_at > 12 || to > 6 || to == tab) return;
	for (uint32_t i = 0; i < RD32(0x8156fde8 + 4 * (uint32_t)tab) && i < 4; i++) guest_call(c, 0x81007477, RD32(t + 4 * RD32(0x8156fd48 + 4 * ((uint32_t)tab * 4 + i))), 0);
	const int from = (to + 6) % 7; const float at = (float)(from * 6);
	WR32(o + 0xa8, (uint32_t)from); memcpy(G(n7 + 0x60), &at, 4);
	if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: jump: tab %d -> %d\n", (unsigned long long)display_frames(), tab, to);
}
/* a window over a list (a question, a number, the title): it is a plain column, whatever the list below was -- the skill tree's move table
 * stayed, and "Learn?" took no click on "No" (the user, 2026-12-22) */
static void vk3_ls_plain(void) { vk3_lw.nav = 0; vk3_lw.gr = vk3_lw.col = vk3_lw.tx = vk3_lw.spend = vk3_lw.vals = vk3_lw.any = vk3_lw.arrows = 0; vk3_lw.own = 0; vk3_lw.page = vk3_lw.pages = 0; vk3_lw.ix = -1; vk3_lw.lo = vk3_lw.hi = 0; memset(vk3_lw.vn, 0, sizeof vk3_lw.vn); }
static void vk3_list_tick(Cpu *c, uint32_t m) {
	const uint64_t f = display_frames();
	const uint32_t vs = m ? RD32(m + 0x3c) : 0, cnt = m ? RD32(m + 0x5c) : 0;
	int best = -1, best_rank = 0; uint64_t best_act = 0; uint32_t best_o = 0; int best_lit = -1; float best_x = -1, best_y = -1; uint32_t best_cv = 0; int best_n = 0, best_pg = 0, best_pgs = 0;
	for (uint32_t vi = 0; vs >= 0x81000000u && cnt >= 0x81000000u && vi < 0x74; vi++) {
		const uint32_t v = RD32(vs + 4 * vi);
		if (v < 0x81000000u || (int32_t)RD32(cnt + 4 * vi) <= 0 || RD32(RD32(v) + 0x38) != 0x8119d9f1u) { vk3_ls_state[vi] = -1; vk3_ls_open[vi] = 0; continue; }
		if (!vk3_ls_open[vi]) vk3_ls_open[vi] = f;
		/* (the character making keeps all its steps open, views 91..96; its controller, fn_810f60b4, sets the byte of the one that
		 * takes the keys) */
		{ static const uint16_t actb[6] = { 0xc4, 0xc4, 0xc0, 0x10c, 0xc0, 0xc0 }; if (vi >= 91 && vi <= 96 && !RD8(v + actb[vi - 91])) { vk3_ls_state[vi] = -1; continue; } }
		/* (views live as long as the game: their cursors once found; a view with none yet looks again every 16 frames -- the
		 * class list of the job change, view 69, makes its cursor after it opens: 2026-12-21, work/stage3/job4) */
		if (!vk3_ls_scanned[vi] || (!vk3_ls_cursor[vi][0] && !(f & 15))) { vk3_ls_scanned[vi] = 1; int nc = 0;
			/* (only the view's own words, up to the next view in memory: the church's, 79, makes its cursor late, and the search ran on
			 * into a neighbour's -- its lit row then never moved: 2026-12-22 x3) */
			uint32_t end = 0x1000; for (uint32_t w = 0; w < 0x74; w++) { const uint32_t q = RD32(vs + 4 * w); if (q > v && q - v < end) end = q - v; }
			for (uint32_t k = 0x84; k < end && nc < 4; k += 4) { const uint32_t o = RD32(v + k); if (o >= 0x81000000u && o < 0xe0000000u && !(o & 3) && RD32(o) == 0x81607cb0u) vk3_ls_cursor[vi][nc++] = o; } }
		uint32_t co = 0; int lit = -1;   /* its cursor standing on screen, and which of its layers is lit */
		for (int ci = 0; ci < 4 && vk3_ls_cursor[vi][ci] && !co; ci++) {
			const uint32_t o = vk3_ls_cursor[vi][ci]; const int nl = (int32_t)RD32(o + 0x8c) > 1 ? (int)RD32(o + 0x8c) : 1;
			if (nl > 24) continue;
			if (nl > 1) { for (int i = 0; i < nl; i++) if (vk3_cur_lit(o, i)) { lit = i; break; } if (lit < 0) continue; }
			else lit = 0;
			const float x = rdf(o + 0xb0 + 8 * (uint32_t)lit), y = rdf(o + 0xb4 + 8 * (uint32_t)lit);
			if (x > 0 && x < 960 && y > 0 && y < 544) co = o; else lit = -1;
		}
		/* (the character making's first step, view 91, has two: the race list's at +0xc8, the gender list's at +0xcc; +0xc0 is 1 while
		 * the gender is chosen, fn_810f60b4 -- the race keeps its bar then, 2026-12-22 cm_a) */
		if (vi == 91 && RD32(v + 0xc0) == 1) { const uint32_t o = RD32(v + 0xcc); co = o >= 0x81000000u && o < 0xe0000000u && RD32(o) == 0x81607cb0u && rdf(o + 0xb0) > 1 && rdf(o + 0xb0) < 960 ? o : 0; lit = co ? 0 : -1; }
		const uint32_t ls = RD32(v + 0xac); const int32_t idx = ls >= 0x81000000u ? (int32_t)RD32(ls + 0x14) : 0;
		/* lists that keep a cursor per row, in a vector (the goods lists: shop 73 / 74, walk points 81, DLC 84, lots 89 ...: fn_8118c02c makes
		 * ten and puts each on its row's node, fn_8118c588): the rows are their places, the list's index on the page the lit one; its
		 * drawn arrow and bar give the row's width (2026-12-22; before, a table of nodes and a width read off a shot) */
		float cx = co ? rdf(co + 0xb0 + 8 * (uint32_t)lit) : -1, cy = co ? rdf(co + 0xb4 + 8 * (uint32_t)lit) : -1; int fb = 0, cn = 0, cpg = 0, cpgs = 0; uint32_t cvb = 0;
		if (!co && !vk3_ls_cursor[vi][0]) {
			static uint16_t voff[0x74]; int nr = 0;
			#define VK3_CVEC(k_) ({ const uint32_t b_ = RD32(v + (k_)), e_ = RD32(v + (k_) + 4); int r_ = 0; \
				if (b_ >= 0x81000000u && b_ < 0xe0000000u && !(b_ & 3) && e_ > b_ && e_ - b_ >= 8 && e_ - b_ <= 96) { r_ = (int)((e_ - b_) / 4); \
					for (int q_ = 0; q_ < r_; q_++) { const uint32_t o_ = RD32(b_ + 4 * (uint32_t)q_); if (o_ < 0x81000000u || o_ >= 0xe0000000u || (o_ & 3) || RD32(o_) != 0x81607cb0u) { r_ = 0; break; } } } r_; })
			if (voff[vi]) nr = VK3_CVEC(voff[vi]);
			if (!nr && !(f & 15)) { uint32_t end = 0x400; for (uint32_t w = 0; w < 0x74; w++) { const uint32_t q = RD32(vs + 4 * w); if (q > v && q - v < end) end = q - v; }
				for (uint32_t k = 0x84; k + 8 <= end && !nr; k += 4) if ((nr = VK3_CVEC(k))) voff[vi] = (uint16_t)k; }
			#undef VK3_CVEC
			if (nr) {
				/* (the list's pager, list base +0x50 (vtable 0x816139a0): +0x54 its pages, +0x58 this page; the index is the row on
				 * the page; the items, view+0xa8, fill the pages in turn: 14 = 10 + 4) */
				const uint32_t pg = ls >= 0x81000000u && RD32(ls + 0x50) == 0x816139a0u ? ls + 0x50 : 0;
				cpgs = pg ? (int)RD32(pg + 4) : 1; cpg = pg ? (int)RD32(pg + 8) : 0; if (cpgs < 1 || cpgs > 99 || cpg < 0 || cpg >= cpgs) { cpgs = 1; cpg = 0; }
				cn = (int)RD32(v + 0xa8) - cpg * nr; if (cn > nr) cn = nr;
				const int r = (idx & 0xffff); const uint32_t cb = RD32(v + voff[vi]), oc = r < cn ? RD32(cb + 4 * (uint32_t)r) : 0;
				if (oc) { cx = rdf(oc + 0xb0); cy = rdf(oc + 0xb4); fb = cx > 0 && cx < 960 && cy > 0 && cy < 544; lit = 0; cvb = cb; } } }
		const int32_t state = co || fb ? (idx & 0xffff) * 64 + lit : -2;
		/* (a cursor settling in its first frames counts as the view's opening, not as a move: the item list's views 4 and 10
		 * open together, 10 -- the hidden "use on whom" member list -- settles a frame later; ties go to the lower view) */
		if (state != vk3_ls_state[vi]) { if (co || fb) vk3_ls_act[vi] = f - vk3_ls_open[vi] < 12 ? vk3_ls_open[vi] : f; vk3_ls_state[vi] = state; }
		uint64_t kat = 0; const int on = vk3_view_state(v, &kat);   /* (a key handed to it: activity) */
		/* (a cursor of one layer hidden -- bit 0x10 of its arrow's node -- while its list waits its turn: the partners' "List of releasees", 66,
		 * stands beside the clan, 30, and takes the keys when its arrow appears: 2026-12-22 n8_51d) */
		int cshow = 1; if (co && (int32_t)RD32(co + 0x8c) <= 1) { static int8_t cwas[0x74], plate[0x74]; static int32_t iwas[0x74]; static uint64_t iat[0x74];
			/* (hidden as the index moves: the arrow went onto a plate of its own -- the job change's "decision", 68, the order's, 60 -- and the
			 * list keeps the keys: rg3_jb; hidden with the index unmoved: it waits) */
			cshow = vk3_cur_lit(co, 0); if (idx != iwas[vi]) { iwas[vi] = idx; iat[vi] = f; }
			if (cshow) plate[vi] = 0; else if (cwas[vi] == 2) plate[vi] = f - iat[vi] <= 4; else if (iat[vi] == f && cwas[vi] == 1) plate[vi] = 1;
			if (cwas[vi] == 1 && cshow && f > vk3_ls_act[vi]) vk3_ls_act[vi] = f; cwas[vi] = (int8_t)(cshow ? 2 : 1); if (plate[vi]) cshow = 1; }
		const uint64_t act = on == 1 && kat > vk3_ls_act[vi] ? kat : vk3_ls_act[vi];
		int rank = on == 0 || !cshow ? 0 : 1;
		if (co || fb) {   /* a list none of whose layout nodes is shown (alpha +0x2c > 0, +0x10 bit 0x10 clear) is hidden: the item list's
			     * "use on whom" member list (view 10) stays open, unseen, beside the items (view 4) -- it ranks below a shown one */
			int vis = 0;
			for (int L = 0; L < 6 && !vis; L++) { const uint32_t la = RD32(v + 0x80), ly = la >= 0x81000000u ? RD32(la + 4 * (uint32_t)L) : 0, t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
				if (t < 0x81000000u || t >= 0xe0000000u) break;
				for (int i = 0; i < 512 && !vis; i++) { const uint32_t nd = RD32(t + 4 * (uint32_t)i); if (!vk3_node_ok(nd)) break; vis = rdf(nd + 0x2c) > 0.01f && !(RD32(nd + 0x10) & 0x10) && rdf(nd + 0x18) > 0 && rdf(nd + 0x18) < 960; } }   /* (off the side: a page of the character making waiting its turn) */
			if (!vis) rank = -1;
			/* (a list coming into sight is activity: the job change's class list, view 69, opens hidden with the main / sub list
			 * and is shown over it on ○ -- its cursor unmoved, it stayed behind view 68: 2026-12-21 job6) */
			{ static int8_t seen[0x74]; if (vis && seen[vi] == 1 && f > vk3_ls_act[vi]) vk3_ls_act[vi] = f; seen[vi] = (int8_t)(vis ? 2 : 1); }
			if (vk3_trace()) { static int8_t vwas[0x74]; if (vwas[vi] != (int8_t)(vis + 1)) { vwas[vi] = (int8_t)(vis + 1); fprintf(stderr, "vk3 list: frame %llu: view %u shown %d\n", (unsigned long long)f, vi, vis); } }
		}
		if ((co || fb) && (best < 0 || rank > best_rank || (rank == best_rank && act > best_act))) { best = (int)vi; best_act = act; best_o = co; best_lit = lit; best_rank = rank; best_x = cx; best_y = cy; best_cv = cvb; best_n = cn; best_pg = cpg; best_pgs = cpgs; }
	}
	{ /* RECOMP_VK3_VIEW_WORDS=<frame>:<view>,<view>;<frame>:... (research): views' words +0..+0x100 and their layer 0's +0..+0x140 */
	  static long at = -2; static char sp[256], *nx; if (at == -2) { const char *e = getenv("RECOMP_VK3_VIEW_WORDS"); at = -1; if (e) { snprintf(sp, sizeof sp, "%s", e); nx = sp; } }
	  if (at == -1 && nx && *nx) at = strtol(nx, &nx, 0);
	  if (at >= 0 && f >= (uint64_t)at) { at = -1; char *q = nx; for (; q && *q == ':' || (q && *q == ','); ) { const int vi = (int)strtol(q + 1, &q, 0); const uint32_t v = RD32(vs + 4 * (uint32_t)vi), la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0;
		  fprintf(stderr, "vk3 vw: f%llu view %d 0x%x cnt %d view:", (unsigned long long)f, vi, v, (int)RD32(cnt + 4 * (uint32_t)vi)); for (int k = 0; k < 0x100; k += 4) fprintf(stderr, " %x", RD32(v + k));
		  fprintf(stderr, " | +0x300:"); for (int k = 0x300; k < 0x380; k += 4) fprintf(stderr, " %x", RD32(v + k));
		  fprintf(stderr, "\nvk3 vw: f%llu view %d layer0 0x%x:", (unsigned long long)f, vi, L0); for (int k = 0; L0 >= 0x81000000u && k < 0x140; k += 4) fprintf(stderr, " %x", RD32(L0 + k)); fprintf(stderr, "\n");
		  { const uint32_t lb = RD32(v + 0xac); fprintf(stderr, "vk3 vw: f%llu view %d list base 0x%x:", (unsigned long long)f, vi, lb); for (int k = 0; lb >= 0x81000000u && lb < 0xe0000000u && k < 0x80; k += 4) fprintf(stderr, " %x", RD32(lb + k)); fprintf(stderr, "\n"); }
		  for (int ci = 0; ci < 4 && vk3_ls_cursor[vi][ci]; ci++) { const uint32_t o = vk3_ls_cursor[vi][ci]; fprintf(stderr, "vk3 vw: f%llu view %d cursor%d 0x%x:", (unsigned long long)f, vi, ci, o); for (int k = 0; k < 0x150; k += 4) fprintf(stderr, " %x", RD32(o + k)); fprintf(stderr, "\n"); } }
		  nx = q && *q == ';' ? q + 1 : NULL; } }
	{ /* RECOMP_VK3_VIEW_PROBE=<view> (research, 2026-12-17): that view's words +0..+0x400 and its list base's +0..+0x80, each
	   * word that changes, frame by frame (a word dropped after 8 changes: noise) -- finds where a list keeps its top row */
	  static int pv = -2; static uint32_t pobj[2], psnap[2][0x100]; static uint8_t pn[2][0x100];
	  if (pv == -2) { const char *e = getenv("RECOMP_VK3_VIEW_PROBE"); pv = e ? atoi(e) : -1; }
	  if (pv >= 0 && vs >= 0x81000000u && cnt >= 0x81000000u && (int32_t)RD32(cnt + 4 * (uint32_t)pv) > 0) {
		  const uint32_t v = RD32(vs + 4 * (uint32_t)pv), lb = v >= 0x81000000u ? RD32(v + 0xac) : 0, ob[2] = { v, lb >= 0x81000000u && lb < 0xe0000000u ? lb : 0 };
		  for (int j = 0; j < 2; j++) { const int nw = j ? 0x20 : 0x100; if (!ob[j]) continue;
			  if (ob[j] != pobj[j]) { pobj[j] = ob[j]; for (int i = 0; i < nw; i++) { psnap[j][i] = RD32(ob[j] + 4 * (uint32_t)i); pn[j][i] = 0; } continue; }
			  for (int i = 0; i < nw; i++) { const uint32_t w = RD32(ob[j] + 4 * (uint32_t)i); if (w == psnap[j][i]) continue;
				  if (pn[j][i] < 255) pn[j][i]++; if (pn[j][i] <= 8) fprintf(stderr, "vk3 vprobe: frame %llu: %s +0x%x 0x%x -> 0x%x\n", (unsigned long long)f, j ? "list" : "view", 4 * i, psnap[j][i], w);
				  psnap[j][i] = w; } } } }
	{ /* RECOMP_VK3_SCAN=<frame>,<frame>... (research): every object of the shared cursor class in guest memory, with its place */
	  static char *sp; static int init; if (!init) { init = 1; const char *e = getenv("RECOMP_VK3_SCAN"); if (e) sp = strdup(e); }
	  if (sp && *sp && f >= (uint64_t)atol(sp)) { char *q = strchr(sp, ','); sp = q ? q + 1 : NULL;
		  extern int guest_mem_ranges(uint32_t lo[], uint32_t hi[], int max); uint32_t lo[16], hi[16]; const int nr = guest_mem_ranges(lo, hi, 16);
		  for (int k = 0; k < nr; k++) for (uint32_t a = lo[k] & ~3u; a + 0x150 < hi[k]; a += 4) if (RD32(a) == 0x81607cb0u) {
			  const float x = rdf(a + 0xb0), y = rdf(a + 0xb4); if (!(x > 1 && x < 959 && y > 1 && y < 543)) continue;
			  fprintf(stderr, "vk3 scan: frame %llu: cursor 0x%x layers %d at %.0f,%.0f; held by", (unsigned long long)f, a, (int)RD32(a + 0x8c), x, y);
			  for (int k2 = 0; k2 < nr; k2++) for (uint32_t b2 = lo[k2] & ~3u; b2 + 4 <= hi[k2]; b2 += 4) if (RD32(b2) == a) {
				  uint32_t o2 = b2; for (int back = 0; back < 0x400 && o2 > lo[k2]; back++, o2 -= 4) { const uint32_t w = RD32(o2); if (w >= 0x81600000u && w < 0x81620000u) break; }
				  fprintf(stderr, " 0x%x (obj 0x%x +0x%x vtable 0x%x", b2, o2, b2 - o2, RD32(o2));
				  { const uint32_t mg = guest_call(c, 0x8103c8e5, 0, 0);   /* (the menu manager's words that point at that object) */
				    for (uint32_t mo = 0; mg && mo < 0x400; mo += 4) if (RD32(mg + mo) == o2) fprintf(stderr, ", mgr+0x%x", mo); }
				  fprintf(stderr, ")"); }
			  fprintf(stderr, "\n"); } } }
	{ /* RECOMP_VK3_MSGCHOICE_PROBE=1 (research, 2026-12-17): the system message window's choice box ([[fn_8103c95c()+0x50]
	   * +0x44], built by fn_811b2d50, ctor fn_811b366c, vtable 0x81613cf0, 0xf8 bytes; its cursor at +0xd8): every word that
	   * changes, frame by frame (as RECOMP_VK3_MENU_PROBE) */
	  static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_MSGCHOICE_PROBE") != 0;
	  static uint32_t obj, snap[0x40];
	  const uint32_t mm = on ? guest_call(c, 0x8103c95d, 0, 0) : 0, win = mm ? RD32(mm + 0x50) : 0, o = win >= 0x81000000u ? RD32(win + 0x44) : 0;
	  if (o >= 0x81000000u && o < 0xe0000000u) {
		  if (o != obj) { obj = o; fprintf(stderr, "vk3 mchoice: frame %llu: window 0x%x box 0x%x vtable 0x%x\n", (unsigned long long)f, win, o, RD32(o)); for (int i = 0; i < 0x3e; i++) snap[i] = RD32(o + 4 * i); }
		  for (int i = 0; i < 0x3e; i++) { const uint32_t v = RD32(o + 4 * i); if (v != snap[i]) { fprintf(stderr, "vk3 mchoice: frame %llu: +0x%x 0x%x -> 0x%x\n", (unsigned long long)f, 4 * i, snap[i], v); snap[i] = v; } }
		  /* (and the message window's own words +0..+0x200, each word dropped after 6 changes: noise) */
		  static uint32_t wsnap[0x80], wwas; static uint8_t wn[0x80];
		  if (win != wwas) { wwas = win; for (int i = 0; i < 0x80; i++) { wsnap[i] = RD32(win + 4 * i); wn[i] = 0; } }
		  for (int i = 0; i < 0x80; i++) { const uint32_t v = RD32(win + 4 * i); if (v != wsnap[i]) { if (wn[i] < 255) wn[i]++; if (wn[i] <= 6) fprintf(stderr, "vk3 mchoice: frame %llu: window +0x%x 0x%x -> 0x%x\n", (unsigned long long)f, 4 * i, wsnap[i], v); wsnap[i] = v; } }
	  } }
	{ /* RECOMP_VK3_OBJ_WORDS=<frame>:<mgr offset>;... (research): the words +0..+0x100 and +0x6c0..+0x6e0 of the object at manager+offset */
	  static char *sp; static int init; if (!init) { init = 1; const char *e = getenv("RECOMP_VK3_OBJ_WORDS"); if (e) sp = strdup(e); }
	  if (sp && *sp && f >= (uint64_t)atol(sp)) { char *q = strchr(sp, ':'); const uint32_t off = q ? (uint32_t)strtoul(q + 1, &q, 0) : 0; sp = q && *q == ';' ? q + 1 : NULL;
		  const uint32_t ob = RD32(m + off); fprintf(stderr, "vk3 obj: f%llu +0x%x 0x%x:", (unsigned long long)f, off, ob);
		  for (uint32_t k = 0; ob >= 0x81000000u && k < 0x100; k += 4) fprintf(stderr, " %x", RD32(ob + k)); fprintf(stderr, " |");
		  for (uint32_t k = 0x6c0; ob >= 0x81000000u && k < 0x6e0; k += 4) fprintf(stderr, " %x", RD32(ob + k)); fprintf(stderr, "\n"); } }
	if (vk3_trace() && m) { /* (research: the choice window, manager +0x1d4 -- its kind, choice, cursor place and drawn parts) */
	  const uint32_t w = RD32(m + 0x1d4); static uint32_t was = 1;
	  if (w >= 0x81000000u) { float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; int np = 0; const uint32_t la = RD32(w + 0x80), le = RD32(w + 0x84);
		for (uint32_t pl = la; la >= 0x81000000u && pl < le && pl < la + 0x40; pl += 4) { const uint32_t ly = RD32(pl), t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
			for (int k = 0; t >= 0x81000000u && t < 0xe0000000u && k < 256; k++) { const uint32_t n = RD32(t + 4 * (uint32_t)k); if (!vk3_node_ok(n)) break; vk3_niv = 0; vk3_node_parts(n, -100, 644, 2000, &x0, &x1, &y0, &y1); np += vk3_niv; } }
		const uint32_t cu = RD32(w + 0xc4); const uint32_t h = RD32(w + 0xac) * 7919u + RD32(w + 0xc0) * 31u + (uint32_t)np * 131071u + (cu >= 0x81000000u ? (uint32_t)rdf(cu + 0xb4) : 0);
		if (h != was) { was = h; fprintf(stderr, "vk3 choice: frame %llu: kind %d choice %d cursor %.0f,%.0f parts %d box %.0f..%.0f x %.0f..%.0f\n", (unsigned long long)f, (int)RD32(w + 0xac), (int)RD32(w + 0xc0), cu >= 0x81000000u ? rdf(cu + 0xb0) : -1, cu >= 0x81000000u ? rdf(cu + 0xb4) : -1, np, x0, x1, y0, y1); } } }
	const int was_vi = vk3_lw.ok ? vk3_lw.vi : -1;
	vk3_lw.ok = 0; vk3_lw.tx = 0; vk3_lw.own = 0; vk3_lw.any = 0; vk3_lw.col = vk3_lw.spend = 0; vk3_lw.gr = 0; vk3_lw.arrows = 0; vk3_lw.page = vk3_lw.pages = 0; vk3_lw.ix = -1;
	if (best >= 0) {
		const uint32_t o = best_o, v = RD32(vs + 4 * (uint32_t)best); const int nl = o && (int32_t)RD32(o + 0x8c) > 1 ? (int)RD32(o + 0x8c) : 1;
		int n = 0, cur = -1;
		if (nl > 1) { for (int i = 0; i < nl; i++) { vk3_lw.x[n] = rdf(o + 0xb0 + 8 * (uint32_t)i); vk3_lw.y[n] = rdf(o + 0xb4 + 8 * (uint32_t)i); n++; } cur = best_lit; }
		else if (!o && best_cv) { const uint32_t lb = RD32(v + 0xac); cur = lb >= 0x81000000u ? (int)(RD32(lb + 0x14) & 0xffff) : -1;
			for (int i = 0; i < best_n && n < 24; i++) { const uint32_t oc = RD32(best_cv + 4 * (uint32_t)i); vk3_lw.x[n] = rdf(oc + 0xb0); vk3_lw.y[n] = rdf(oc + 0xb4); n++; } if (cur >= n) cur = -1; }
		else {   /* one layer: its place is the selected row's node; the rows are the nodes beside it in the same step */
			const float x = best_x, y = best_y; uint32_t t = 0; int a = -1;
			for (int L = 0; L < 6 && a < 0; L++) { const uint32_t la = RD32(v + 0x80), ly = la >= 0x81000000u ? RD32(la + 4 * (uint32_t)L) : 0; t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
				if (t < 0x81000000u || t >= 0xe0000000u) break;
				for (int i = 0; i < 512; i++) { const uint32_t nd = RD32(t + 4 * (uint32_t)i); if (!vk3_node_ok(nd)) break; if (fabsf(rdf(nd + 0x18) - x) < 0.5f && fabsf(rdf(nd + 0x1c) - y) < 0.5f) { a = i; break; } } }
			if (a >= 0) {
				#define VK3_ND(i) RD32(t + 4 * (uint32_t)(i))
				/* (the step to the next node or from the one before: the one with the longer run -- the stock's last row, view 70, has
				 * a node 32 below it that is no row: 2026-12-22 cl_c) */
				/* (of two runs as long, the one of the anchor's own template: the church's second row, view 79, node 4, and the panel after it) */
				int lo = a, hi = a, bs = 0;
				for (int way = 0; way < 2; way++) {
					const int nb = way ? a - 1 : a + 1; if (nb < 0 || !vk3_node_ok(VK3_ND(nb))) continue;
					const float sx = (way ? -1.f : 1.f) * (rdf(VK3_ND(nb) + 0x18) - x), sy = (way ? -1.f : 1.f) * (rdf(VK3_ND(nb) + 0x1c) - y);
					if (fabsf(sx) + fabsf(sy) < 8 || fabsf(sx) + fabsf(sy) > 200) continue;
					int l1 = a, h1 = a;
					while (l1 > 0 && a - l1 < 16 && vk3_node_ok(VK3_ND(l1 - 1)) && fabsf(rdf(VK3_ND(l1 - 1) + 0x18) - (rdf(VK3_ND(l1) + 0x18) - sx)) < 2.5f && fabsf(rdf(VK3_ND(l1 - 1) + 0x1c) - (rdf(VK3_ND(l1) + 0x1c) - sy)) < 2.5f) l1--;
					while (h1 - a < 16 && vk3_node_ok(VK3_ND(h1 + 1)) && fabsf(rdf(VK3_ND(h1 + 1) + 0x18) - (rdf(VK3_ND(h1) + 0x18) + sx)) < 2.5f && fabsf(rdf(VK3_ND(h1 + 1) + 0x1c) - (rdf(VK3_ND(h1) + 0x1c) + sy)) < 2.5f) h1++;
					const int sc = 2 * (h1 - l1) + (h1 > l1 && RD32(VK3_ND(nb) + 0x98) == RD32(VK3_ND(a) + 0x98)); if (sc > bs) { bs = sc; lo = l1; hi = h1; }
				}
				for (int i = lo; i <= hi && n < 24; i++) { vk3_lw.x[n] = rdf(VK3_ND(i) + 0x18); vk3_lw.y[n] = rdf(VK3_ND(i) + 0x1c); if (i == a) cur = n; n++; }
				/* a grid: the run is one column of place markers and the runs of nodes right before / after it are the other columns --
				 * the same template, undrawn too, the same heights, another x (only the titles, view 28, vtable 0x8160f60c: nodes 0..7, 8..15; the guild's quest list, 65, has a second such column that is no rows) */
				{ const int m1 = hi - lo + 1; int g0 = lo, g1 = hi;
				  #define VK3_GRID(st) ({ int ok_ = (st) >= 0; for (int e = 0; e < m1 && ok_; e++) { const uint32_t p_ = VK3_ND((st) + e), q_ = VK3_ND(lo + e); \
					ok_ = vk3_node_ok(p_) && RD32(p_ + 0x98) == RD32(q_ + 0x98) && (int32_t)RD32(p_ + 0x58) < 0 && (int32_t)RD32(q_ + 0x58) < 0 \
						&& fabsf(rdf(p_ + 0x1c) - rdf(q_ + 0x1c)) < 0.5f && fabsf(rdf(p_ + 0x18) - rdf(q_ + 0x18)) > 40; } ok_; })
				  if (o && RD32(v) == 0x8160f60cu && m1 >= 3 && m1 <= 12 && fabsf(rdf(VK3_ND(lo) + 0x18) - rdf(VK3_ND(hi) + 0x18)) < 1) {
					  while (g1 - g0 + 1 + m1 <= 24 && VK3_GRID(g0 - m1)) g0 -= m1;
					  while (g1 - g0 + 1 + m1 <= 24 && VK3_GRID(g1 + 1)) g1 += m1;
					  if (g1 - g0 + 1 > m1) { n = 0; for (int i = g0; i <= g1; i++) { vk3_lw.x[n] = rdf(VK3_ND(i) + 0x18); vk3_lw.y[n] = rdf(VK3_ND(i) + 0x1c); if (i == a) cur = n; n++; } vk3_lw.gr = m1; } }
				  #undef VK3_GRID
				}
				/* rows that are not neighbours in the layout (shortcuts: nodes 1, 24, 48, a slot's block between them): the
				 * nodes made from the same template as the anchor (+0x98) in its column (or its row), when there are exactly
				 * as many as the list has items (view+0xa8) and the anchor stands at the list's index among them */
				const int32_t want = o ? (int32_t)RD32(v + 0xa8) : 0; const uint32_t lsb = RD32(v + 0xac); const int32_t ix = lsb >= 0x81000000u ? (int32_t)(RD32(lsb + 0x14) & 0xffff) : -1;
				if (vk3_lw.gr) ;
				else if (want >= 2 && want <= 24 && n != want && ix >= 0 && ix < want) {   /* (first: the view's table of its rows' nodes -- equipment: nodes 110, 111, 113..118, 112 an empty place) */
					const uint32_t tpl = RD32(VK3_ND(a) + 0x98);
					/* views whose table of row nodes is a constant of the eboot (found in their update: equipment fn_8115046c) */
					static const struct { int vi; uint32_t tab; } rowtab[] = { { 16, 0x8156be0cu } };
					for (int q = 0; q < (int)(sizeof rowtab / sizeof rowtab[0]) && n != want; q++) if (rowtab[q].vi == best && (int)RD32(rowtab[q].tab + 4 * (uint32_t)ix) == a) {
						int ok = 1; for (int e = 0; e < want && ok; e++) { const uint32_t ni = RD32(rowtab[q].tab + 4 * (uint32_t)e); ok = ni < 512 && vk3_node_ok(VK3_ND(ni)) && RD32(VK3_ND(ni) + 0x98) == tpl; }
						if (ok) { n = 0; for (int e = 0; e < want; e++) { const uint32_t ni = RD32(rowtab[q].tab + 4 * (uint32_t)e); vk3_lw.x[n] = rdf(VK3_ND(ni) + 0x18); vk3_lw.y[n] = rdf(VK3_ND(ni) + 0x1c); n++; } cur = ix; } }
				}
				if (!vk3_lw.gr && want >= 2 && want <= 24 && n != want && ix >= 0 && ix < want && a - ix >= 0) {   /* (then: the nodes in a run, the anchor the index-th: the shortcut slot's cross, nodes 3..6) */
					const uint32_t tpl = RD32(VK3_ND(a) + 0x98); int k = 0;
					for (; k < want; k++) { const uint32_t nd = VK3_ND(a - ix + k); if (!vk3_node_ok(nd) || RD32(nd + 0x98) != tpl) break; }
					if (k == want) { n = 0; for (k = 0; k < want; k++) { vk3_lw.x[n] = rdf(VK3_ND(a - ix + k) + 0x18); vk3_lw.y[n] = rdf(VK3_ND(a - ix + k) + 0x1c); n++; } cur = ix; }
				}
				if (!vk3_lw.gr && want >= 2 && want <= 24 && n != want && ix >= 0 && ix < want) {
					const uint32_t tpl = RD32(VK3_ND(a) + 0x98); int col[24], nc = 0;
					for (int cv = 1; cv >= 0; cv--) { nc = 0;
						for (int i = 0; i < 512 && nc <= want; i++) { const uint32_t nd = VK3_ND(i); if (!vk3_node_ok(nd)) break;
							if (RD32(nd + 0x98) != tpl || fabsf(cv ? rdf(nd + 0x18) - x : rdf(nd + 0x1c) - y) >= 0.5f) continue;
							if (nc < 24) col[nc] = i; nc++; }
						if (nc == want) {
							for (int i = 1; i < nc; i++) for (int k = i; k > 0; k--) { const int o0 = cv ? 0x1c : 0x18; if (rdf(VK3_ND(col[k]) + o0) < rdf(VK3_ND(col[k - 1]) + o0)) { const int tt = col[k]; col[k] = col[k - 1]; col[k - 1] = tt; } }
							if (col[ix] == a) { n = 0; for (int i = 0; i < nc; i++) { vk3_lw.x[n] = rdf(VK3_ND(col[i]) + 0x18); vk3_lw.y[n] = rdf(VK3_ND(col[i]) + 0x1c); n++; } cur = ix; }
							break; } }
				}
				#undef VK3_ND
			}
		}
		vk3_lw.sex = best == 91 && RD32(v + 0xc0) == 1;
		if (best == 91 && RD32(v + 0xc0) == 1) {   /* (the sex, beside the race: its rows' text nodes in the eboot's table 0x81577304 (fn_8117beb2); the cursor stands on a
			 * marker of its own, so no row was found and a click took "Male" whatever it pointed at -- the user, 2026-12-22) */
			const uint32_t lb = RD32(v + 0xac), la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
			const int32_t ix = lb >= 0x81000000u ? (int32_t)RD32(lb + 0x14) : -1, items = (int32_t)RD32(v + 0xa8); n = 0; cur = -1;
			if (ix >= 0 && ix < items && items <= 2 && t >= 0x81000000u && t < 0xe0000000u) { const uint32_t n0 = RD32(t + 4 * RD32(0x81577304u + 4 * (uint32_t)ix));
				int drawn = 0;   /* (a race of one sex, "Unknown": the list still says two, but not both of its rows are drawn) */
				for (int k = 0; k < items; k++) { const uint32_t nd = RD32(t + 4 * RD32(0x81577304u + 4 * (uint32_t)k)); drawn += vk3_node_ok(nd) && rdf(nd + 0x2c) > 0.01f && !(RD32(nd + 0x10) & 0x10) && RD32(nd + 0xe4) > 1 && RD32(nd + 0xe4) < 64; }   /* (+0xe4: the text's length; the empty row holds one space) */
				if (vk3_trace()) { static int was = -1; if (drawn != was) { was = drawn; fprintf(stderr, "vk3 cm: frame %llu: sexes drawn %d of %d, nodes %d %d, lengths %d %d, layers 0x%x 0x%x\n", (unsigned long long)f, drawn, items, (int)RD32(0x81577304u), (int)RD32(0x81577308u), (int)RD32(RD32(t + 4 * RD32(0x81577304u)) + 0xe4), (int)RD32(RD32(t + 4 * RD32(0x81577308u)) + 0xe4), RD32(RD32(t + 4 * RD32(0x81577304u)) + 0x10), RD32(RD32(t + 4 * RD32(0x81577308u)) + 0x10)); } }
				if (drawn < items) { vk3_lw.x[0] = best_x; vk3_lw.y[0] = best_y; n = 1; }
				else for (int k = 0; k < items && vk3_node_ok(n0); k++) { const uint32_t nd = RD32(t + 4 * RD32(0x81577304u + 4 * (uint32_t)k));
					vk3_lw.x[n] = best_x; vk3_lw.y[n] = best_y + rdf(nd + 0x1c) - rdf(n0 + 0x1c); n++; }
				if (n) cur = n > 1 ? ix : 0; } }
		if (best == 92) {   /* (the looks, fn_81176af6: 13 places, view +0x1a0 the item in each (-1 none), the lit item view +0x134 [index]; the
			 * places' nodes in the eboot's table 0x8162b9f0, the last item's -- 0x14, "decide" -- in 0x8162b9bc) */
			const uint32_t lb = RD32(v + 0xac), la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
			const int32_t ix = lb >= 0x81000000u ? (int32_t)RD32(lb + 0x14) : -1, it = ix >= 0 && ix <= 0x14 ? (int32_t)RD32(v + 0x134 + 4 * (uint32_t)ix) : -1;
			n = 0; cur = -1; vk3_lw.tx = 1;
			for (uint32_t k = 0; k < 13 && t >= 0x81000000u && t < 0xe0000000u; k++) {
				const int32_t id = (int32_t)RD32(v + 0x1a0 + 4 * k); if (id < 0 || id > 0x14 || !RD8(v + 0x188 + (uint32_t)id)) continue;   /* (+0x188 [item]: 0 one the cursor skips, the nature) */
				const int32_t ni = (int32_t)RD32((id == 0x14 ? 0x8162b9bcu : 0x8162b9f0u) + 4 * k); const uint32_t nd = ni >= 0 && ni < 512 ? RD32(t + 4 * (uint32_t)ni) : 0;
				if (!vk3_node_ok(nd)) continue;
				vk3_lw.tix[n] = -1; for (uint32_t q = 0; q <= 0x14; q++) if ((int32_t)RD32(v + 0x134 + 4 * q) == id) { vk3_lw.tix[n] = (int)q; break; }
				if (id == it) cur = n; vk3_lw.x[n] = rdf(nd + 0x18); vk3_lw.y[n] = rdf(nd + 0x1c); n++; } }
		if (best == 60) {   /* (Erotica Heaven's order list: cast, equipment, class on the place markers 0..2 -- the cursor stands 480 right of them, the
			 * middle of the screen -- and the decision's button, node 11, its fourth (fn_811a1f20): no cursor there, the button lights) */
			const uint32_t lb = RD32(v + 0xac), la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
			const int32_t ix = lb >= 0x81000000u ? (int32_t)RD32(lb + 0x14) : -1; n = 0; cur = -1;
			for (int k = 0; k < 4 && t >= 0x81000000u && t < 0xe0000000u; k++) { const uint32_t nd = RD32(t + 4 * (k < 3 ? (uint32_t)k : 11u)); if (!vk3_node_ok(nd)) { n = 0; break; }
				vk3_lw.x[n] = best_x; vk3_lw.y[n] = rdf(nd + 0x1c); if (k == ix) cur = n;
				if (k == 3) { float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; vk3_niv = 0; vk3_node_parts(nd, -100, 644, 200, &x0, &x1, &y0, &y1); if (x1 > x0) { vk3_lw.own = 1u << n; vk3_lw.ol[n] = x0 - best_x; vk3_lw.or_[n] = x1 - best_x; } }
				n++; } }
		if (best == 13) {   /* (a hero's stats: "Basic Stats" / "Class Level" -- the plates' nodes in the eboot's table 0x8156dc7c [index], the arrow's place
			 * markers in 0x8156dc84 [index], the arrow some points right of its marker: 2026-12-22 p4_st) */
			const uint32_t lb = RD32(v + 0xac), la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
			const int32_t ix = lb >= 0x81000000u ? (int32_t)RD32(lb + 0x14) : -1; n = 0; cur = -1;
			for (uint32_t k = 0; k < 2 && ix >= 0 && ix < 2 && t >= 0x81000000u && t < 0xe0000000u; k++) {
				const uint32_t mk = RD32(t + 4 * RD32(0x8156dc84u + 4 * k)), m0 = RD32(t + 4 * RD32(0x8156dc84u + 4 * (uint32_t)ix)), pl = RD32(t + 4 * RD32(0x8156dc7cu + 4 * k));
				if (!vk3_node_ok(mk) || !vk3_node_ok(m0) || !vk3_node_ok(pl)) { n = 0; break; }
				vk3_lw.x[n] = rdf(mk + 0x18) + best_x - rdf(m0 + 0x18); vk3_lw.y[n] = rdf(mk + 0x1c); if ((int32_t)k == ix) cur = n;
				float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; vk3_niv = 0; vk3_node_parts(pl, -100, 644, 200, &x0, &x1, &y0, &y1);
				if (x1 > x0) { vk3_lw.own |= 1u << n; vk3_lw.ol[n] = x0 - vk3_lw.x[n]; vk3_lw.or_[n] = x1 - vk3_lw.x[n]; }
				n++; } }
		if (vk3_trace() && best >= 91 && best <= 96) { static uint32_t was; const uint32_t lb = RD32(v + 0xac), nv = lb >= 0x81000000u ? RD32(lb + 8) : 0; const uint32_t h = (uint32_t)best * 1000 + RD32(v + 0xc0) * 100 + (lb ? RD32(lb + 0x14) : 0) + (best == 92 ? RD32(v + 0x1a0 + 24) * 7919 + RD32(v + 0x1a0 + 48) * 104729 : 0);
			if (h != was && nv >= 0x81000000u && nv < 0xe0000000u) { was = h; fprintf(stderr, "vk3 cm: frame %llu: view %d items %d index %d moves", (unsigned long long)f, best, (int)RD32(v + 0xa8), (int)RD32(lb + 0x14)); for (int i = 0; i < 9; i++) fprintf(stderr, " %d/%d", (int)RD32(nv + 16 * i), (int)RD32(nv + 16 * i + 4));
				if (best == 92) { fprintf(stderr, " ids"); for (uint32_t k = 0; k < 13; k++) fprintf(stderr, " %d", (int)RD32(v + 0x1a0 + 4 * k)); fprintf(stderr, " on"); for (uint32_t k = 0; k < 21; k++) fprintf(stderr, " %d", RD8(v + 0x188 + k)); }
				fprintf(stderr, "\n"); } }
		if (n > 0 && cur >= 0 && vk3_lw.x[cur] > 0 && vk3_lw.y[cur] > 0) {
			float sx = n > 1 ? vk3_lw.x[1] - vk3_lw.x[0] : 0, sy = n > 1 ? vk3_lw.y[1] - vk3_lw.y[0] : 26;
			vk3_lw.vert = fabsf(sy) >= fabsf(sx);
			float hgap = 1e9f;   /* (the least height between rows at different heights) */
			for (int i = 0; i < n; i++) for (int k = i + 1; k < n; k++) { const float d = fabsf(vk3_lw.y[k] - vk3_lw.y[i]); if (d >= 8 && d < hgap) hgap = d; }
			const float gap = vk3_lw.vert ? fabsf(sy) : fabsf(sx);
			int real = 1; float l = -150, r = 150, tt = -gap / 2, b = gap / 2;   /* (rows at several heights: they touch, as wide as the lit row's drawn run; one row of icons: half the gap either side, 40 up and down) */
			if (hgap < 1e8f) { tt = -hgap / 2; b = hgap / 2; real = vk3_row_box(o ? o : best_cv ? RD32(best_cv + 4 * (uint32_t)cur) : 0, o && cur < nl ? cur : 0, v, vk3_lw.x[cur], vk3_lw.y[cur], hgap, &l, &r); }
			else { l = -gap / 2; r = gap / 2; tt = -40; b = 40; if (best == 13) { tt = -18; b = 18; } }
			{ const int32_t items = o ? (int32_t)RD32(v + 0xa8) : best_n; if (items >= 1 && items < n && cur < items) n = items; }   /* (fewer items than places: the rest are empty, as in a slot's one-skill list; the box is from all places) */
			{ /* (the box as wide as the widest seen while this list stays in front: the lit row's run may be narrower -- the job
			   * change's "decision" plate lit gave -253..0, its own plate out of the box: 2026-12-21 job5) */
			  static uint64_t kop[0x74]; static float kl[0x74], kr[0x74];   /* (kept per view while it stays open) */
			  if (!real) { if (kop[best] == vk3_ls_open[best]) { l = kl[best]; r = kr[best]; } }   /* (no parts drawn yet: a guess, not kept) */
			  else if (kop[best] != vk3_ls_open[best]) { kop[best] = vk3_ls_open[best]; kl[best] = l; kr[best] = r; } else { if (l < kl[best]) kl[best] = l; if (r > kr[best]) kr[best] = r; }
			  if (real) { l = kl[best]; r = kr[best]; } (void)was_vi; }
			if (vk3_lw.gr && n > vk3_lw.gr) {   /* (a grid's cell: from its text on, one column's step wide -- the drawn run may join two cells) */
				const float cw = fabsf(vk3_lw.x[vk3_lw.gr] - vk3_lw.x[0]); float tx = -1e9f; const uint32_t la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
				for (int i = 0; t >= 0x81000000u && t < 0xe0000000u && i < 512; i++) { const uint32_t nd = RD32(t + 4 * (uint32_t)i); if (!vk3_node_ok(nd)) break;
					if (RD32(nd) == 0x81607eb8u && fabsf(rdf(nd + 0x1c) - vk3_lw.y[cur]) < 4 && rdf(nd + 0x18) <= vk3_lw.x[cur] && rdf(nd + 0x18) > vk3_lw.x[cur] - cw && rdf(nd + 0x18) > tx) tx = rdf(nd + 0x18); }
				if (tx > 0) { l = tx - vk3_lw.x[cur] - 26; r = l + cw; } }
			vk3_lw.l = l; vk3_lw.r = r; vk3_lw.t = tt; vk3_lw.b = b; vk3_lw.n = n; vk3_lw.cur = cur; vk3_lw.vi = best; vk3_lw.ok = 1;
			if (best >= 91 && best <= 96) { vk3_lw.col = vk3_lw.vert = 1; vk3_lw.spend = best == 96; }
			/* (the race list: a race not yet open is "?????", its text nodes 11..19 (a string at +0xd4, its size +0xe4, room +0xe8); the
			 * arrows skip it, so the pointer finds nothing there) */
			if (best == 91 && RD32(v + 0xc0) == 0) { const uint32_t la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
				for (int i = 0; i < n && i < 9 && t >= 0x81000000u && t < 0xe0000000u; i++) { const uint32_t nd = RD32(t + 4 * (uint32_t)(11 + i)); if (!vk3_node_ok(nd) || RD32(nd) != 0x81607eb8u || i == cur) continue;
					const uint32_t sp = RD32(nd + 0xe8) > 15 ? RD32(nd + 0xd4) : nd + 0xd4; const uint8_t *q = sp >= 0x81000000u && sp < 0xe0000000u ? (const uint8_t *)G(sp) : (const uint8_t *)"";
					while (*q == ' ') q++; if (q[0] == 0xe3 && q[1] == 0x80 && q[2] == 0x80) q += 3;
					if (q[0] == '?' || (q[0] == 0xef && q[1] == 0xbc && q[2] == 0x9f)) vk3_lw.y[i] = -1e4f - 100.f * (float)i; } }
			if (!o && best_pgs > 1) { vk3_lw.page = best_pg; vk3_lw.pages = best_pgs; }
			{ /* (a list with the shared cursor and the same pager at list base +0x50, vtable 0x816139a0: +0x54 its pages, +0x58
			   * this page -- the job change's class list "1/3", view 69; ← / → turn them, 2026-12-21 job4) */
			  const uint32_t lb = RD32(v + 0xac);
			  if (o && lb >= 0x81000000u && lb < 0xe0000000u && RD32(lb + 0x50) == 0x816139a0u) { const int ps = (int)RD32(lb + 0x54), p = (int)RD32(lb + 0x58);
				  if (ps > 1 && ps < 100 && p >= 0 && p < ps) { vk3_lw.page = p; vk3_lw.pages = ps;
					  const int32_t items = (int32_t)RD32(v + 0xa8), left = items - p * n;   /* (the last page: only its items) */
					  if (left >= 1 && left < n && cur < left) vk3_lw.n = left; } } }
			{ const uint32_t lb = RD32(v + 0xac);
			  if (lb >= 0x81000000u && lb < 0xe0000000u) { vk3_lw.view = v; vk3_lw.ix = (int32_t)RD32(lb + 0x14); vk3_lw.lo = (int32_t)RD32(v + 0xb4); vk3_lw.hi = (int32_t)RD32(v + 0xb8); 
				/* (places outside the list's range -- the clan's name over the members -- take no pointer) */
				if (vk3_lw.hi > vk3_lw.lo && vk3_lw.lo > 0 && vk3_lw.n == vk3_lw.hi + 1 && vk3_lw.cur == vk3_lw.ix) for (int i = 0; i < vk3_lw.lo; i++) vk3_lw.y[i] = -1e4f - 100.f * (float)i; } }
		}
	}
	/* (the equipment by its slots, view 17: 8 slots on 9 even places, the third -- between the weapons and the armour -- empty, so from the
	 * third slot on a slot stands one place lower than its number: measured from the lit one) */
	if (vk3_lw.ok && best == 17 && vk3_lw.vi == 17 && vk3_lw.n == 8 && vk3_lw.cur >= 0 && vk3_lw.cur < 8 && vk3_lw.ix == vk3_lw.cur) {
		const float st = vk3_lw.y[1] - vk3_lw.y[0], y0 = rdf(best_o + 0xb4) - st * (float)(vk3_lw.cur + (vk3_lw.cur >= 2));
		for (int i = 0; i < 8; i++) vk3_lw.y[i] = y0 + st * (float)(i + (i >= 2)); }
	vk3_rarw.n = 0; if (vk3_lw.ok && best >= 0 && vk3_lw.vi == best) vk3_rar_find(RD32(vs + 4 * (uint32_t)best));
	vk3_lw.vals = 0;
	if (vk3_lw.ok && best >= 0 && vs >= 0x81000000u) {
		/* values in a row (kind V, stage 3 mouse 100%, 2026-12-17): lists whose rows hold values that ← / → change (the views
		 * below). A row's values are the layout's text nodes (class 0x81607eb8) at the row's height right of its place (the
		 * cursor's), in x order; the chosen one is the one the game draws in its selection red (node colour +0x20 r g b),
		 * when exactly one is -- options: "通常 / invert", "ON / OFF" (work/stage3/v-opt2..5) */
		static const uint32_t vviews[] = { 0x81610640u, 0x81610ee8u };   /* (options, view 29; the character making's bonus points, 96) */
		const uint32_t v = RD32(vs + 4 * (uint32_t)best); int want = 0;
		for (int q = 0; q < (int)(sizeof vviews / sizeof vviews[0]); q++) want |= RD32(v) == vviews[q];
		const uint32_t la = RD32(v + 0x80);
		for (int i = 0; want && i < vk3_lw.n; i++) {
			int nv = 0, isred[4] = {0}, nred = 0, red = -1; float xs[4];
			for (int L = 0; la >= 0x81000000u && la < 0xe0000000u && L < 6; L++) {
				const uint32_t ly = RD32(la + 4 * (uint32_t)L), t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
				if (t < 0x81000000u || t >= 0xe0000000u) break;
				for (int k = 0; k < 512 && nv < 4; k++) { const uint32_t nd = RD32(t + 4 * (uint32_t)k); if (!vk3_node_ok(nd)) break;
					if (RD32(nd) != 0x81607eb8u || (RD32(nd + 0x10) & 0x10) || rdf(nd + 0x2c) <= 0.01f) continue;
					const float nx = rdf(nd + 0x18), ny = rdf(nd + 0x1c);
					if (fabsf(ny - vk3_lw.y[i]) > 3 || nx <= vk3_lw.x[i] || nx > vk3_lw.x[i] + vk3_lw.r) continue;
					xs[nv] = nx; isred[nv] = rdf(nd + 0x20) > 0.5f && rdf(nd + 0x24) < 0.3f && rdf(nd + 0x28) < 0.3f; nv++; } }
			for (int a = 1; a < nv; a++) for (int b = a; b > 0 && xs[b] < xs[b - 1]; b--) { const float tx = xs[b]; xs[b] = xs[b - 1]; xs[b - 1] = tx; const int tr = isred[b]; isred[b] = isred[b - 1]; isred[b - 1] = tr; }
			for (int k = 0; k < nv; k++) if (isred[k]) { red = k; nred++; }
			vk3_lw.vn[i] = nv; vk3_lw.vc[i] = nred == 1 ? red : -1;
			for (int k = 0; k < nv; k++) vk3_lw.vx[i][k] = xs[k];
			if (nv) vk3_lw.vals = 1;
		}
		if (vk3_trace() && vk3_lw.vals) { static uint32_t was; uint32_t h = 7; for (int i = 0; i < vk3_lw.n; i++) h = h * 31 + (uint32_t)(vk3_lw.vn[i] * 8 + vk3_lw.vc[i] + 1);
			if (h != was) { was = h; fprintf(stderr, "vk3 vals: frame %llu: view %d:", (unsigned long long)f, best); for (int i = 0; i < vk3_lw.n; i++) fprintf(stderr, " %d/%d", vk3_lw.vc[i], vk3_lw.vn[i]); fprintf(stderr, " (chosen/values per row)\n"); } }
	}
	vk3_lw.nav = 0;
	if (best >= 0 && vs >= 0x81000000u && RD32(RD32(vs + 4 * (uint32_t)best)) == 0x81610530u) {
		/* the skill tree (view 26, vtable 0x81610530; fn_8116c1be places the cursor, fn_8116b916 the icons): 20 slots, the
		 * cursor's anchors are layer-0 nodes 14 + i, the icons' nodes 34 + i; a slot is used when its row of the move table
		 * [[view+0xac]+8] (16 bytes: up, down, left, right -- slot numbers, per hero class) is not all zero (slot 0 always).
		 * The cursor walks the branches, so the engine follows that table (the shortest way), not the screen direction. */
		const uint32_t v = RD32(vs + 4 * (uint32_t)best), lsb = RD32(v + 0xac), nav = lsb >= 0x81000000u ? RD32(lsb + 8) : 0;
		const int32_t ix = lsb >= 0x81000000u ? (int32_t)RD32(lsb + 0x14) : -1;
		const uint32_t la = RD32(v + 0x80), L0 = la >= 0x81000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
		if (nav >= 0x81000000u && nav < 0xe0000000u && t >= 0x81000000u && t < 0xe0000000u && ix >= 0 && ix < 20) {
			for (int i = 0; i < 20; i++) {
				const uint32_t nd = RD32(t + 4 * (uint32_t)(0x22 + i));
				const int used = i == 0 || (RD32(nav + 16 * (uint32_t)i) | RD32(nav + 16 * (uint32_t)i + 4) | RD32(nav + 16 * (uint32_t)i + 8) | RD32(nav + 16 * (uint32_t)i + 12));
				if (vk3_node_ok(nd) && used) { vk3_lw.x[i] = rdf(nd + 0x18); vk3_lw.y[i] = rdf(nd + 0x1c); } else { vk3_lw.x[i] = -1e4f - 100.f * (float)i; vk3_lw.y[i] = -1e4f; }
			}
			if (vk3_trace()) { static int32_t was = -9; if (ix != was) { was = ix; const uint32_t cn = RD32(t + 4 * (uint32_t)(0x0e + ix));
				fprintf(stderr, "vk3 tree: frame %llu: slot %d, cursor %.0f,%.0f, its node %.0f,%.0f, icon %.0f,%.0f; moves %d %d %d %d\n", (unsigned long long)f, ix, rdf(best_o + 0xb0), rdf(best_o + 0xb4),
					vk3_node_ok(cn) ? rdf(cn + 0x18) : -1.f, vk3_node_ok(cn) ? rdf(cn + 0x1c) : -1.f, vk3_lw.x[ix], vk3_lw.y[ix], (int)RD32(nav + 16 * (uint32_t)ix), (int)RD32(nav + 16 * (uint32_t)ix + 4), (int)RD32(nav + 16 * (uint32_t)ix + 8), (int)RD32(nav + 16 * (uint32_t)ix + 12)); } }
			vk3_lw.n = 20; vk3_lw.cur = ix; vk3_lw.vert = 0; vk3_lw.l = -30; vk3_lw.r = 30; vk3_lw.t = -24; vk3_lw.b = 24; vk3_lw.vi = best; vk3_lw.view = v; vk3_lw.ok = 1; vk3_lw.nav = nav;
		}
	}
	{ /* the choice window (yes/no, 3 or 4 choices; manager +0x1d4, not one of the views): while open, it is the list in front.
	   * Open: loaded (+0xd0), not closing (+0xd1: fn_811ac0e6 sets it, the update clears it when the fade-out ends) and the
	   * last node of its active layout (kind +0xac: 1 -> layout 1, 2 -> 2, 0/3/4 -> 0, else 3; nodes 0x8162c95c[layout])
	   * shown: alpha +0x2c > 0, +0x10 bit 0x10 clear (its fade state +0xac stays 2 while shown: no use). Rows: its cursor (+0xc4) stands on the lit
	   * choice (+0xc0), the others 26 apart (measured: Yes 529,280, No 529,306). Box: the window's width, the row's height. */
	  const uint32_t w = m ? RD32(m + 0x1d4) : 0;
	  if (w >= 0x81000000u && w < 0xe0000000u && RD8(w + 0xd0) && !RD8(w + 0xd1)) {
		const int32_t kind = (int32_t)RD32(w + 0xac); const uint32_t L = kind == 1 ? 1 : kind == 2 ? 2 : (kind == 0 || kind == 3 || kind == 4) ? 0 : 3;
		const uint32_t cnt = RD32(0x8162c95cu + 4 * L), lo = guest_call(c, 0x8100978f, w, L), t = lo >= 0x81000000u && lo < 0xe0000000u ? RD32(lo + 0x10c) : 0;
		const uint32_t nd = t >= 0x81000000u && t < 0xe0000000u && cnt >= 1 && cnt <= 32 ? RD32(t + 4 * (cnt - 1)) : 0;
		const uint32_t cu = RD32(w + 0xc4); const int32_t ch = (int32_t)RD32(w + 0xc0), nch = kind == 1 ? 3 : kind == 2 ? 4 : kind == 3 ? 1 : 2;   /* (3: "OK" alone -- "You cannot interrupt that quest!", t1_qu) */
		if (vk3_trace()) { static uint32_t hw; const uint32_t h = (vk3_node_ok(nd) ? (uint32_t)(rdf(nd + 0x2c) * 100) * 7 + RD32(nd + 0x10) * 13 + RD32(nd + 0xac) * 101 : 1) + cnt * 1009 + L * 3 + (uint32_t)kind * 977;
			if (h != hw) { hw = h; fprintf(stderr, "vk3 choice open?: frame %llu: layout %u nodes %u last 0x%x alpha %.2f flags 0x%x fade %d\n", (unsigned long long)f, L, cnt, nd,
				vk3_node_ok(nd) ? rdf(nd + 0x2c) : -1.f, vk3_node_ok(nd) ? RD32(nd + 0x10) : 0, vk3_node_ok(nd) ? (int)RD32(nd + 0xac) : -9); } }
		if (vk3_node_ok(nd) && rdf(nd + 0x2c) > 0 && !(RD32(nd + 0x10) & 0x10) && cu >= 0x81000000u && cu < 0xe0000000u && ch >= 0 && ch < nch) {
			const float cx = rdf(cu + 0xb0), cy = rdf(cu + 0xb4);
			if (cx > 0 && cx < 960 && cy > 0 && cy < 544) {
				vk3_ls_plain(); for (int i = 0; i < nch; i++) { vk3_lw.x[i] = cx; vk3_lw.y[i] = cy + 26.0f * (float)(i - ch); }
				vk3_lw.n = nch; vk3_lw.cur = ch; vk3_lw.vert = 1; vk3_lw.vi = 200; vk3_lw.view = w; vk3_lw.l = 224 - cx; vk3_lw.r = 736 - cx; vk3_lw.t = -13; vk3_lw.b = 13; vk3_lw.ok = 1;
				if (nch == 1) { vk3_lw.n = 0; vk3_lw.cur = -1; vk3_lw.any = 1; vk3_lw.arrows = 0; }   /* (nothing to choose: a click anywhere is ○) */
			} } } }
	{ /* the message window's choice box (2026-12-17; "Will you accept this quest?" in the guild, and the questions in talks):
	   * not the manager's choice window above but the system message window's own ([[fn_8103c95c()+0x50]+0x44], built by
	   * fn_811b2d50, vtable 0x81613cf0). +0xac 3 while shown (0 closed), +0xb4 the number of choices, +0xd0 the lit one,
	   * +0xc8/+0xcc the box's centre (286,91 in the guild), +0xd8 its cursor (the shared class: place = the lit choice).
	   * +0xac stays 3 after a "No" (only "Yes" clears it): shown is the window's state, see below.
	   * Up / down move the lit choice (wrapping), ○ takes it: the message window reads the pad. While shown it is the list
	   * in front ("view 202"): rows 26 apart from the lit one, the box's width. */
	  const uint32_t mm = guest_call(c, 0x8103c95d, 0, 0), win = mm >= 0x81000000u && mm < 0xe0000000u ? RD32(mm + 0x50) : 0;
	  const uint32_t o = win >= 0x81000000u && win < 0xe0000000u ? RD32(win + 0x44) : 0;
	  if (!(vk3_lw.ok && vk3_lw.vi == 200) && o >= 0x81000000u && o < 0xe0000000u && RD32(o) == 0x81613cf0u && RD32(o + 0xac) == 3
	      && RD32(win + 0x8) == 5 && RD32(win + 0x50) >= 2) {   /* (the window: +0x8 2 idle, 3 opening, 5 waiting, 7 done; +0x50 the choices while asking, 0 after; +0x54 the answer) */
		/* (the window's +0x4c is the lit choice itself, 0 the first (fn_811b2d50 steps it, wrapping at +0x50); the box's +0xd0 is
		 * the line it stands on: +0x4c + the question's lines - 1. The box's +0xb0 is its layout 0..3, the cursor +0xd4 [layout] --
		 * the church's one-line "Revival costs 1600G." starts on "No": 2026-12-22 v1) */
		const uint32_t bl = RD32(o + 0xb0); const int32_t nch = (int32_t)RD32(win + 0x50), ch = (int32_t)RD32(win + 0x4c); const uint32_t cu = bl < 4 ? RD32(o + 0xd4 + 4 * bl) : 0;
		const float bx = rdf(o + 0xc8);
		if (vk3_trace()) { static uint32_t was; const uint32_t h = bl * 7 + (uint32_t)nch * 31 + (uint32_t)ch * 101 + cu; if (h != was) { was = h; fprintf(stderr, "vk3 talk choice: frame %llu: layout %u choices %d (box %d) lit %d cursor 0x%x at %.0f, box at %.0f\n", (unsigned long long)f, bl, nch, (int)RD32(o + 0xb4), ch, cu, cu >= 0x81000000u && cu < 0xe0000000u ? rdf(cu + 0xb4) : -1.f, bx); } }
		if (nch >= 2 && nch <= 8 && ch >= 0 && ch < nch && cu >= 0x81000000u && cu < 0xe0000000u) {
			const float cy = rdf(cu + 0xb4);
			if (cy > 0 && cy < 544 && bx > 0 && bx < 960) {
				vk3_ls_plain(); for (int i = 0; i < nch; i++) { vk3_lw.x[i] = bx; vk3_lw.y[i] = cy + 26.0f * (float)(i - ch); }
				vk3_lw.n = nch; vk3_lw.cur = ch; vk3_lw.vert = 1; vk3_lw.vi = 202; vk3_lw.view = win; vk3_lw.l = -270; vk3_lw.r = 270; vk3_lw.t = -13; vk3_lw.b = 13; vk3_lw.ok = 1;
			} } } }
	{ /* the number window ("how many": discarding, shops; manager +0x1d0, ctor fn_811ad108, vtable 0x81613ba0; opened by
	   * fn_8112a7a0 / fn_8112a83c, closed by fn_8112a910): +0xe8 the number, +0xec / +0xf0 its least / most, +0xac its layout.
	   * Up / down change it by one (wrapping): the wheel does that already. While open (node 0 of its layout drawn: alpha
	   * +0x2c > 0, +0x10 bit 0x10 clear, not fading out: +0xac != 1) it is the list in front with no rows ("view 201"): the
	   * rows under it are left alone, a left click anywhere is ○ (the number taken), a right click × (as everywhere). */
	  const uint32_t w = m ? RD32(m + 0x1d0) : 0;
	  if (!(vk3_lw.ok && (vk3_lw.vi == 200 || vk3_lw.vi == 202)) && w >= 0x81000000u && w < 0xe0000000u && RD32(w) == 0x81613ba0u) {   /* (its class: vtable 0x81613ba0; 0x81613c24 is the base) */
		if (vk3_trace()) { static uint32_t ww; if (ww != w) { ww = w; fprintf(stderr, "vk3 number: frame %llu: window 0x%x vtable 0x%x\n", (unsigned long long)f, w, RD32(w)); } }
		const uint32_t L = RD32(w + 0xac), lo = L <= 1 ? guest_call(c, 0x8100978f, w, L) : 0, t = lo >= 0x81000000u && lo < 0xe0000000u ? RD32(lo + 0x10c) : 0;
		const uint32_t nd = t >= 0x81000000u && t < 0xe0000000u ? RD32(t) : 0;
		const int open = vk3_node_ok(nd) && rdf(nd + 0x2c) > 0 && !(RD32(nd + 0x10) & 0x10) && RD32(nd + 0xac) != 1;
		if (vk3_trace()) { static int was = -1; if (open != was) { was = open; fprintf(stderr, "vk3 number: frame %llu: open %d (number %d of %d..%d, layout %u)\n", (unsigned long long)f, open, (int)RD32(w + 0xe8), (int)RD32(w + 0xec), (int)RD32(w + 0xf0), L); } }
		if (open && getenv("RECOMP_VK3_NUM_NODES")) { static uint64_t dn; if (f >= dn) { dn = f + 30;   /* (research: its nodes, every 30 frames while open) */
			for (int i = 0; i < 64; i++) { const uint32_t q = RD32(t + 4 * (uint32_t)i); if (!vk3_node_ok(q)) break;
				fprintf(stderr, "vk3 numnode: frame %llu: node %d %.0f,%.0f frame %d alpha %.2f flags 0x%x tpl %u\n", (unsigned long long)f, i, rdf(q + 0x18), rdf(q + 0x1c), (int)RD32(q + 0x5c), rdf(q + 0x2c), RD32(q + 0x10), RD32(q + 0x98)); } } }
		if (open) { vk3_ls_plain(); vk3_lw.n = 0; vk3_lw.cur = -1; vk3_lw.vi = 201; vk3_lw.any = 1; vk3_lw.ok = 1;
			/* its ▲ / ▼: the nodes of templates 3 / 8 in both layouts (camp discard: nodes 3 / 4; shops, with a price: 5 / 6),
			 * 44 apart about the number (2026-12-17, work/stage3/num5..6) */
			int got = 0;
			for (int i = 0; i < 64; i++) { const uint32_t q = RD32(t + 4 * (uint32_t)i); if (!vk3_node_ok(q)) break;
				const uint32_t tp = RD32(q + 0x98); const int k = tp == 3 ? 0 : tp == 8 ? 1 : -1;
				if (k >= 0 && rdf(q + 0x2c) > 0 && !(RD32(q + 0x10) & 0x10)) { vk3_lw.x[k] = rdf(q + 0x18); vk3_lw.y[k] = rdf(q + 0x1c); got |= 1 << k; } }
			vk3_lw.arrows = got == 3 && fabsf(vk3_lw.x[0] - vk3_lw.x[1]) < 2 && vk3_lw.y[1] - vk3_lw.y[0] > 20 && vk3_lw.y[1] - vk3_lw.y[0] < 80; } } }
	if (!vk3_lw.ok && vk3_tmenu.n && f <= vk3_tmenu.at + 1 && vk3_tmenu.cur >= 0 && vk3_tmenu.cur < vk3_tmenu.n) {   /* the title's menu */
		float hw = 0, hh = 1e9f; for (int i = 0; i < vk3_tmenu.n; i++) { vk3_lw.x[i] = vk3_tmenu.x[i]; vk3_lw.y[i] = vk3_tmenu.y[i]; if (vk3_tmenu.hw[i] > hw) hw = vk3_tmenu.hw[i]; if (vk3_tmenu.hh[i] < hh) hh = vk3_tmenu.hh[i]; }
		vk3_ls_plain(); vk3_lw.n = vk3_tmenu.n; vk3_lw.cur = vk3_tmenu.cur; vk3_lw.vert = 1; vk3_lw.vi = 203; vk3_lw.view = vk3_tmenu.view; vk3_lw.l = -hw; vk3_lw.r = hw; vk3_lw.t = -hh; vk3_lw.b = hh; vk3_lw.ok = 1; }
	if (vk3_trace()) {
		static int32_t was_n = -1, was_cur = -1;
		static int was_pg = -1;
		if ((vk3_lw.ok ? vk3_lw.vi : -1) != was_vi || (vk3_lw.ok && (vk3_lw.n != was_n || vk3_lw.cur != was_cur || vk3_lw.page != was_pg))) {
			if (vk3_lw.ok && vk3_lw.pages && vk3_lw.page != was_pg) fprintf(stderr, "vk3 list: frame %llu: page %d of %d\n", (unsigned long long)f, vk3_lw.page + 1, vk3_lw.pages);
			if (vk3_lw.ok) fprintf(stderr, "vk3 list: frame %llu: view %d, %d rows from %.0f,%.0f (%s), row %d lit, box %.0f..%.0f x %.0f..%.0f, index %d of %d..%d\n", (unsigned long long)f, vk3_lw.vi, vk3_lw.n, vk3_lw.x[0], vk3_lw.y[0], vk3_lw.vert ? "down" : "right", vk3_lw.cur, vk3_lw.l, vk3_lw.r, vk3_lw.t, vk3_lw.b, vk3_lw.ix, vk3_lw.lo, vk3_lw.hi);
			else fprintf(stderr, "vk3 list: frame %llu: none\n", (unsigned long long)f);
			was_pg = vk3_lw.page;
			was_n = vk3_lw.ok ? vk3_lw.n : -1; was_cur = vk3_lw.ok ? vk3_lw.cur : -1;
		}
	}
}
/* Kind P, the drawn L / R (stage 3, 2026-12-21): the parts of the open views' layouts that show L / R -- the ‹ › beside the
 * camp's medallion (Members: the hero; the camp's top: the tab) and the L R marks of the shortcut list's slot switch. Found by
 * the layout's own data: a layout in memory is its file's @ANT block (L = node +0xc: +4 textures, +8 parts, +0xc frames, +0x10
 * tracks -- the signature, one file each), the part's texture index (part +0) names its picture in <layout>_texturelist.txt.
 * Of a pair at one height the left one is L, the right one R. A view counts while it is open and drawn (view +4 set: the
 * camp's view 3 stays open in the field, +4 0, 2026-12-21 p-vis2). A click is the key: at the camp's top ← / → (its tabs
 * move with the arrows; L / R do nothing there, p-camp1), elsewhere L / R while the help bar offers them (else nothing);
 * held 20 frames it repeats. */
static const struct { uint32_t sig[4]; uint32_t tex; int dir; } vk3_arw_lay[] = {
	{ {7, 155, 73, 164}, 1 },   /* Menu/camp_menu/camp_menu.ana: menu_common_arw */
	{ {6, 68, 6, 15}, 5 },      /* camp_menu_memb_slot_swich.ana: icon_lr */
	{ {4, 50, 6, 15}, 0 },      /* net_rank.ana: icon_lr */
	/* (dir: the pair is ← / →, never L / R -- one picture at a time, the receptions' cast and class, views 61 / 63) */
	{ {5, 32, 9, 18}, 2, 1 },   /* Menu/shop_menu_common/ehvn_cast_select.ana: lr_arw_00 */
	{ {6, 19, 10, 21}, 2, 1 },  /* ehvn_crass_select.ana: lr_arw_00 */
};
static struct { int n; float x[8], y[8], hw[8], hh[8]; int lft[8], dir[8]; } vk3_arw;   /* (lft: L, else R; dir: ← / →) */
static void vk3_arw_tick(uint32_t m) {
	const uint32_t vs = m ? RD32(m + 0x3c) : 0, cnt = m ? RD32(m + 0x5c) : 0;
	int n = 0, dir[8]; float x[8], y[8], hw[8], hh[8];
	for (uint32_t vi = 0; vs >= 0x81000000u && vs < 0xe0000000u && cnt >= 0x81000000u && cnt < 0xe0000000u && vi < 0x74; vi++) {
		const uint32_t v = RD32(vs + 4 * vi), ls = v >= 0x81000000u && v < 0xe0000000u && (int32_t)RD32(cnt + 4 * vi) > 0 && RD32(v + 4) ? RD32(v + 0x80) : 0;   /* (+4 set: in the drawn tree; the camp's view stays open, +4 0, in the field) */
		/* (the receptions' panes stay open unseen, their nodes lit: the class's own "shown" byte, fn_8119e07e / fn_811a16d0) */
		if (ls && ((vi == 61 && !RD8(v + 0x134)) || (vi == 63 && !RD8(v + 0xf8)))) continue;
		for (int li = 0; ls >= 0x81000000u && ls < 0xe0000000u && li < 6; li++) {
			const uint32_t lay = RD32(ls + 4 * (uint32_t)li), tab = lay >= 0x81000000u && lay < 0xe0000000u ? RD32(lay + 0x10c) : 0;
			if (tab < 0x81000000u || tab >= 0xe0000000u) break;
			for (int i = 0; i < 512 && n < 8; i++) {
				const uint32_t nd = RD32(tab + 4 * (uint32_t)i); if (!vk3_node_ok(nd)) break;
				if ((RD32(nd + 0x10) & 0x10) || !(rdf(nd + 0x2c) > 0.05f) || (int32_t)RD32(nd + 0x58) < 0) continue;
				const uint32_t L = RD32(nd + 0xc); if (L < 0x81000000u || L >= 0xe0000000u) continue;
				int q = -1;
				for (int k = 0; k < (int)(sizeof vk3_arw_lay / sizeof vk3_arw_lay[0]) && q < 0; k++)
					if (RD32(L + 4) == vk3_arw_lay[k].sig[0] && RD32(L + 8) == vk3_arw_lay[k].sig[1] && RD32(L + 0xc) == vk3_arw_lay[k].sig[2] && RD32(L + 0x10) == vk3_arw_lay[k].sig[3]) q = k;
				if (q < 0) continue;
				const int32_t fi = (int32_t)RD32(nd + 0x5c) + (int32_t)RD32(nd + 0x8c); if (fi < 0 || fi >= (int32_t)vk3_arw_lay[q].sig[2]) continue;
				const uint32_t parts = RD32(L + 0x14), fr = RD32(L + 0x18), lst = fr >= 0x81000000u && fr < 0xe0000000u ? RD32(fr + 4 * (uint32_t)fi) : 0;
				for (int j = 0; lst >= 0x81000000u && lst < 0xe0000000u && j < 8 && n < 8; j++) {
					const int32_t pi = (int32_t)RD32(lst + 4 * (uint32_t)j); if (pi < 0 || pi >= (int32_t)vk3_arw_lay[q].sig[1]) break;
					const uint32_t pt = parts + 0x60 * (uint32_t)pi; if (RD32(pt) != vk3_arw_lay[q].tex) continue;
					const float w = fabsf(rdf(pt + 0x18) - rdf(pt + 0x10)) * fabsf(rdf(pt + 0x40)), h = fabsf(rdf(pt + 0x1c) - rdf(pt + 0x14)) * fabsf(rdf(pt + 0x44));
					const float cx = rdf(nd + 0x18) + rdf(pt + 0x20), cy = rdf(nd + 0x1c) - rdf(pt + 0x24);
					if (!(w > 2 && w < 120 && h > 2 && h < 130 && cx > 0 && cx < 960 && cy > 0 && cy < 544)) continue;
					x[n] = cx; y[n] = cy; hw[n] = w / 2; hh[n] = h / 2; dir[n] = vk3_arw_lay[q].dir; n++;
				}
			}
		}
	}
	int k = 0;
	for (int i = 0; i < n; i++) {   /* (the pair at its height: left L, right R; one alone is no key) */
		int left = 0, right = 0;
		for (int j = 0; j < n; j++) if (j != i && fabsf(y[j] - y[i]) < 8) { if (x[j] > x[i] + 8) left = 1; else if (x[j] < x[i] - 8) right = 1; }
		if (left == right) continue;
		vk3_arw.x[k] = x[i]; vk3_arw.y[k] = y[i]; vk3_arw.hw[k] = hw[i]; vk3_arw.hh[k] = hh[i]; vk3_arw.lft[k] = left; vk3_arw.dir[k] = dir[i]; k++;
	}
	if (k != vk3_arw.n && vk3_trace()) { fprintf(stderr, "vk3 arw: frame %llu: %d drawn L / R:", (unsigned long long)display_frames(), k);
		for (int i = 0; i < k; i++) fprintf(stderr, " %s %.0f,%.0f (%.0fx%.0f)", vk3_arw.lft[i] ? "L" : "R", vk3_arw.x[i], vk3_arw.y[i], 2 * vk3_arw.hw[i], 2 * vk3_arw.hh[i]);
		fprintf(stderr, "\n"); }
	vk3_arw.n = k;
}
static struct { int on, page, pages, was; float b[2][4]; } vk3_tut;   /* a tutorial picture on screen */
static uint32_t vk3_event_mgr; static int vk3_skip_on; static float vk3_skipb[4];   /* the "Skip Event" prompt on screen, its box */
static struct { int on; float b[2][4]; } vk3_card;   /* the quest's card: its kind, the accept / decline plates */
/* the card's plate under the pointer (0 accept, 1 decline, as a click on it takes it) and its four corners as drawn, else -1: the
 * game lights neither, so wheels.c draws the menus' orange rim round it */
int vk3_card_plate(float x, float y, float q[8]) {
	if (vk3_card.on != 3) return -1;
	for (int k = 1; k >= 0; k--) { const float *b = vk3_card.b[k]; if (x < b[0] || x > b[1] || y < b[2] || y > b[3]) continue;
		static const float at[8] = { 6, 4.2f, 181.5f, 4.2f, 192, 47, 18, 47 };   /* (the plate's shape inside its picture) */
		for (int i = 0; i < 8; i++) q[i] = b[i & 1 ? 2 : 0] + at[i];
		return k; }
	return -1;
}
/* ---- The quest card's name (fn_811a754a(card, quest) puts the texts in: node 3 the name, 4, 14): an English name can be longer than
 * the room before the difficulty stars (nodes 0x8162c8c0 [5]): squeezed then (the node's x scale, +0x30), as the help bar's labels. */
static float vk3_text_adv(const char *s);
static void vk3_node_parts(uint32_t n, float ylo, float yhi, float maxh, float *x0, float *x1, float *y0, float *y1);
static struct { uint32_t card, node; float adv, base, sx; } vk3_qname;
static void vk3_qname_fit(void) {
	if (vk3_ja) return;
	const uint32_t o = vk3_qname.card, la = o ? RD32(o + 0x80) : 0, L0 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
	const uint32_t n = t >= 0x81000000u && t < 0xe0000000u ? RD32(t + 12) : 0; if (!n || n != vk3_qname.node) return;
	float x0 = 1e9f;
	for (int i = 0; i < 5; i++) { const uint32_t st = RD32(t + 4 * RD32(0x8162c8c0 + 4 * (uint32_t)i)); if (st >= 0x81000000u && st < 0xe0000000u && rdf(st + 0x18) < x0) x0 = rdf(st + 0x18); }
	const float room = x0 - 14 - rdf(n + 0x18), w = vk3_qname.adv * vk3_qname.base * 0.5f;   /* (a star is ~20 points wide about its x) */
	float sx = w > room && room > 40 ? vk3_qname.base * room / w : vk3_qname.base;
	if (sx < vk3_qname.base * 0.5f) sx = vk3_qname.base * 0.5f;
	if (rdf(n + 0x30) == sx) return;
	if (vk3_trace()) fprintf(stderr, "vk3 card name: frame %llu: x %.1f, stars from %.1f, text %.1f points: scale %.3f -> %.3f\n", (unsigned long long)display_frames(), rdf(n + 0x18), x0, w, rdf(n + 0x30), sx);
	memcpy(G(n + 0x30), &sx, 4); *(uint8_t *)G(n + 0x9c) = 1; vk3_qname.sx = sx;
}
void recomp_hook_vk3_card_text(Cpu *c) {
	const uint32_t o = c->r[0], la = RD32(o + 0x80), L0 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
	const uint32_t n = t >= 0x81000000u && t < 0xe0000000u ? RD32(t + 12) : 0; if (!n) return;
	const uint32_t s = guest_call(c, 0x8109b53f, c->r[1], 0);
	if (vk3_qname.node != n) { vk3_qname.node = n; vk3_qname.base = rdf(n + 0x30); vk3_qname.sx = vk3_qname.base; }
	else if (rdf(n + 0x30) != vk3_qname.sx) vk3_qname.base = rdf(n + 0x30);   /* (the game's own scale again) */
	vk3_qname.card = o; vk3_qname.adv = s ? vk3_text_adv((const char *)G(s)) : 0;
	vk3_qname_fit();
}

/* ---- Texts that would run into their neighbour (stage 4): the layouts were made for Japanese words, two or four characters
 * wide; the English ones ran into the next column, icon or arrow (2026-12-22: "RATKMATKDEF", "First NamHamilton", a quest's
 * name over "New"). So each frame, on every open menu view, the texts of one row are looked at together: a text that would
 * touch what stands to its right is squeezed (its node's x scale, +0x30, as the help bar's labels) just enough, to no less
 * than 0.55; where that would take less than 0.72 and its neighbour is a text with free room behind it, the neighbour moves
 * right instead ("Personality" on the job page of character making, 2026-12-22). A text node: vtable 0x81607eb8, +0xd4 its std::string (+0xe4 length, +0xe8 capacity), +0xcc how it hangs on its x
 * (0 left: it starts 9 left of it, 1 its middle, 2 its right end). RECOMP_VK3_FIT=0: off, =2: each squeeze logged. */
typedef struct { uint32_t node; float base, ours, xb, xo; uint64_t seen; } Vk3Fit;   /* xb, xo: its x as the game set it, as we did */
static Vk3Fit vk3_fit[1024];
static Vk3Fit *vk3_fit_of(uint32_t n) {
	const uint64_t f = display_frames(); uint32_t h = (n >> 4) * 2654435761u >> 22;
	for (int i = 0; i < 24; i++, h = (h + 1) & 1023) {
		Vk3Fit *e = &vk3_fit[h];
		if (e->node == n) { e->seen = f; return e; }
		if (!e->node || f - e->seen > 600) { e->node = n; e->base = e->ours = rdf(n + 0x30); e->xb = e->xo = rdf(n + 0x18); e->seen = f; return e; }   /* (a stale one's node is gone or long hidden) */
	}
	return NULL;
}
static float vk3_text_w(const char *s) {   /* a line's advances (vk3_text_adv walks the whole font for each character: ASCII kept in a table) */
	static float a[128]; static int have;
	if (!have) { char t[2] = {0, 0}; for (int i = 32; i < 127; i++) { t[0] = (char)i; a[i] = vk3_text_adv(t); } have = a['e'] > 0; }
	float w = 0; const unsigned char *p = (const unsigned char *)s;
	for (; *p && *p < 128; p++) w += a[*p];
	return *p ? w + vk3_text_adv((const char *)p) : w;
}
/* RECOMP_VK3_FIT=3 (test runs): every text a menu shows, once ("vk3 text"), and every pair still running into each other after the
 * squeeze or a text past the screen's edge ("vk3 clash") */
typedef struct { int view, layer, k, al; float l, r, y, sx; const char *s; } Vk3Aud;
static Vk3Aud vk3_aud[1024]; static int vk3_aud_n, vk3_aud_layer;
static int vk3_aud_new(uint32_t h) {
	static uint32_t seen[1 << 16]; if (!h) h = 1;
	for (uint32_t i = h & 65535, k = 0; k < 64; k++, i = (i + 1) & 65535) { if (seen[i] == h) return 0; if (!seen[i]) { seen[i] = h; return 1; } }
	return 0;
}
static uint32_t vk3_aud_h(uint32_t h, const char *s) { for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h; }
static int vk3_aud_on(void) { static int on = -1; if (on < 0) { const char *e = getenv("RECOMP_VK3_FIT"); on = e && *e == '3'; } return on; }
static void vk3_aud_report(void) {
	static int adv; if (!adv) { adv = 1; char t[2] = {0, 0}; for (int i = 32; i < 127; i++) { t[0] = (char)i; fprintf(stderr, "vk3 adv: %d %.3f\n", i, (double)vk3_text_adv(t)); } }
	const unsigned long long f = (unsigned long long)display_frames();
	for (int i = 0; i < vk3_aud_n; i++) {
		const Vk3Aud *a = &vk3_aud[i]; const uint32_t ha = vk3_aud_h(2166136261u ^ (uint32_t)(a->view * 7919 + a->layer * 331 + a->k), a->s);
		if (vk3_aud_new(ha)) fprintf(stderr, "vk3 text: %llu view %d %d/%d al %d x %.0f..%.0f y %.0f sx %.2f \"%s\"\n", f, a->view, a->layer, a->k, a->al, a->l, a->r, a->y, a->sx, a->s);
		if ((a->l < 0 || a->r > 960) && vk3_aud_new(ha * 31 + 5)) fprintf(stderr, "vk3 clash: %llu view %d %d/%d off the screen %.0f..%.0f y %.0f \"%s\"\n", f, a->view, a->layer, a->k, a->l, a->r, a->y, a->s);
		for (int j = i + 1; j < vk3_aud_n; j++) {
			const Vk3Aud *b = &vk3_aud[j]; if (b->view != a->view || fabsf(a->y - b->y) > 9 || (a->al == 3 && b->al == 3)) continue;
			const float o = (a->r < b->r ? a->r : b->r) - (a->l > b->l ? a->l : b->l);
			if (o > 1 && vk3_aud_new(vk3_aud_h(ha * 31, b->s))) fprintf(stderr, "vk3 clash: %llu view %d y %.0f by %.0f: %d/%d al %d %.0f..%.0f \"%s\" | %d/%d al %d %.0f..%.0f \"%s\"\n", f, a->view, a->y, o, a->layer, a->k, a->al, a->l, a->r, a->s, b->layer, b->k, b->al, b->l, b->r, b->s);
		}
	}
	vk3_aud_n = 0;
}
static void vk3_fit_layer(uint32_t t, int view) {
	typedef struct { uint32_t n; float x, y, l, r, w; int al, k; Vk3Fit *f; float sx, dx; const char *s; int see; } It;
	static It it[512]; int n = 0;
	for (int k = 0; k < 512 && n < 512; k++) {
		const uint32_t nd = RD32(t + 4 * (uint32_t)k); if (!vk3_node_ok(nd)) break;
		if ((RD32(nd + 0x10) & 0x10) || rdf(nd + 0x2c) < 0.05f) continue;
		It *e = &it[n]; e->n = nd; e->k = k; e->x = rdf(nd + 0x18); e->y = rdf(nd + 0x1c); e->f = NULL; e->dx = 0; e->s = "<picture>"; e->see = 0;
		if (e->y > 512 || e->y < 0) continue;   /* (the help bar has its own) */
		if (RD32(nd) == 0x81607eb8u) {
			const uint32_t len = RD32(nd + 0xe4), cap = RD32(nd + 0xe8), sp = cap > 15 ? RD32(nd + 0xd4) : nd + 0xd4;
			if (!len || len > 120 || sp < 0x81000000u) continue;
			const char *s = e->s = (const char *)G(sp); if (strpbrk(s, "\n<")) continue;   /* (one-line texts only) */
			e->f = vk3_fit_of(nd); if (!e->f) continue;
			const float sx = rdf(nd + 0x30); if (sx != e->f->ours) e->f->base = e->f->ours = sx;   /* (the game's own scale, new) */
			if (e->x != e->f->xo) e->f->xb = e->f->xo = e->x;   /* (and place) */
			e->x = e->f->xb;
			e->al = (int)RD32(nd + 0xcc); e->w = vk3_text_w(s) * e->f->base * 0.5f; e->sx = e->f->base;
			if (e->w < 1 || e->al < 0 || e->al > 2) continue;
			e->l = e->al == 0 ? e->x - 9 : e->al == 1 ? e->x - e->w / 2 : e->x - e->w; e->r = e->l + e->w;
		} else if (RD32(nd) == 0x81607ed0u && (int32_t)RD32(nd + 0x58) < 0) {   /* a number (a price, how many), a text of its own kind filled up with spaces: only for the test runs' report (see) */
			if (!vk3_aud_on()) continue; e->see = 1;
			const uint32_t len = RD32(nd + 0xe4), cap = RD32(nd + 0xe8), sp = cap > 15 ? RD32(nd + 0xd4) : nd + 0xd4;
			if (!len || len > 40 || sp < 0x81000000u) continue;
			const char *s = e->s = (const char *)G(sp); const float u = rdf(nd + 0x30) * 0.5f, w = vk3_text_w(s) * u; int q = 0; while (s[q] == ' ') q++;
			if (!s[q] || strpbrk(s, "\n<")) continue;
			e->al = (int)RD32(nd + 0xcc); if (e->al < 0 || e->al > 2) continue;
			e->l = e->al == 0 ? e->x - 9 : e->al == 1 ? e->x - w / 2 : e->x - w; e->r = e->l + w; e->l += vk3_text_w(" ") * u * (float)q; e->w = e->r - e->l;
		} else if (RD32(nd) == 0x81607e58u && (int32_t)RD32(nd + 0x58) < 0) {   /* a single picture (an item's icon, the "worn" mark): its sprite's size, about its x; for the report, and for the Slots page below */
			if (!vk3_aud_on() && view != 19) continue; e->see = 1;
			const uint32_t sp = RD32(nd + 0x7c); if (sp < 0x81000000u || sp >= 0xe0000000u) continue;
			const float w = rdf(sp + 0x48) * rdf(nd + 0x30), h = rdf(sp + 0x4c) * rdf(nd + 0x34); if (!(w >= 6 && w <= 44 && h >= 6 && h <= 44)) continue;
			e->l = e->x - w / 2 + 4; e->r = e->x + w / 2 - 4; e->w = e->r - e->l; e->al = 3;
		} else {   /* a small picture: an icon, an arrow, a star */
			float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; vk3_niv = 0; vk3_node_parts(nd, -100, 644, 44, &x0, &x1, &y0, &y1);
			if (x1 - x0 < 6 || x1 - x0 > 44 || y1 - y0 < 6) continue;
			e->l = x0 + 2; e->r = x1; e->y = (y0 + y1) / 2; e->al = 3;
		}
		n++;
	}
	for (int i = 0; i < n; i++) if (view == 19 && it[i].f && it[i].al == 1) {   /* the Slots page: a long skill name on its plate ran under the icon in front of it (2026-12-26): it stays between the two icon places */
		It *a = &it[i]; float L = -1e9f, R = 1e9f;
		for (int j = 0; j < n; j++) { const It *b = &it[j]; if (!b->see || b->al != 3 || fabsf(a->y - b->y) > 9) continue;
			if (b->x < a->x - 12 && b->r > L) L = b->r; if (b->x > a->x + 12 && b->l < R) R = b->l; }
		if (a->l >= L + 2 && a->r <= R - 2) continue;
		if (L < -1e8f) L = a->l - 3; if (R > 1e8f) R = a->r + 3;
		float g = (R - L - 6) / a->w; if (g > 1) g = 1; if (g < 0.55f) g = 0.55f;
		const float h = a->w * g / 2; float x = a->x; if (x - h < L + 3) x = L + 3 + h; if (x + h > R - 3) x = R - 3 - h;
		a->sx = a->f->base * g; a->dx = x - a->x;
	}
	for (int i = 0; i < n; i++) if (it[i].f) for (int j = 0; j < n; j++) {
		It *a = &it[i]; const It *b = &it[j];
		if (b->see) continue;
		if (j != i && b->f && (b->al == 1 || b->al == 2) && a->w >= 1 && fabsf(a->y - b->y) <= 9 && b->x > a->x + 12 && b->l < a->r + 4 && (a->al == 2 || b->l < a->l + 12)) {
			float g = (b->x - a->r - 5) / (b->al == 1 ? b->w / 2 : b->w); if (g < 0.55f) g = 0.55f;   /* a long one growing left over its neighbour ("Unidentified Item" over a skill's SP, 2026-12-26): it alone gives way */
			if (g < 1 && b->f->base * g < it[j].sx) it[j].sx = b->f->base * g;
			continue;
		}
		if (j == i || fabsf(a->y - b->y) > 9 || b->l < a->l + 12 || b->x <= a->x || a->r <= b->l - 4) continue;   /* (one on top of the other: shown in turn) */
		float f;
		if (a->al == 0) f = (b->l - 5 - a->l) / a->w;
		else if (a->al == 1) f = b->f && b->al == 1 ? (b->x - a->x - 5) / ((a->w + b->w) / 2) : (b->l - 5 - a->x) / (a->w / 2);
		else continue;
		if (f < 0.72f && a->al == 0 && b->f && b->al == 0) {   /* too narrow to read well: the neighbour goes right, if nothing stands there */
			const float d = a->l + a->w * 0.72f + 5 - b->l; int room = b->r + d < 940;
			for (int k = 0; k < n && room; k++) if (k != i && k != j && fabsf(it[k].y - b->y) <= 9 && it[k].r > b->l + 12 && it[k].l < b->r + d + 5) room = 0;
			if (room) { f = 0.72f; if (d > it[j].dx) it[j].dx = d; }
		}
		if (f < 0.55f) f = 0.55f; if (f >= 1) continue;
		if (a->f->base * f < a->sx) a->sx = a->f->base * f;
		if (a->al == 1 && b->f && b->al == 1 && b->f->base * f < b->sx) it[j].sx = b->f->base * f;   /* (two centred ones share it) */
	}
	static int log = -1; if (log < 0) { const char *e = getenv("RECOMP_VK3_FIT"); log = e && *e == '2'; }
	for (int i = 0; i < n; i++) if (it[i].f && it[i].f->xb + it[i].dx != it[i].f->xo) {
		const uint32_t nd = it[i].n; const float x = it[i].f->xb + it[i].dx;
		if (log) fprintf(stderr, "vk3 fit: frame %llu: view %d at %.0f,%.0f: moved to %.0f\n", (unsigned long long)display_frames(), view, it[i].x, it[i].y, x);
		memcpy(G(nd + 0x18), &x, 4); *(uint8_t *)G(nd + 0x9c) = 1; it[i].f->xo = x;
	}
	for (int i = 0; i < n; i++) if (it[i].f && it[i].sx != it[i].f->ours) {
		const uint32_t nd = it[i].n; const float sx = it[i].sx;
		if (log) fprintf(stderr, "vk3 fit: frame %llu: view %d at %.0f,%.0f: %.3f -> %.3f \"%s\"\n", (unsigned long long)display_frames(), view, it[i].x, it[i].y, it[i].f->ours, sx, (const char *)G(RD32(nd + 0xe8) > 15 ? RD32(nd + 0xd4) : nd + 0xd4));
		memcpy(G(nd + 0x30), &sx, 4); *(uint8_t *)G(nd + 0x9c) = 1; it[i].f->ours = sx;
	}
	if (vk3_aud_on()) for (int i = 0; i < n && vk3_aud_n < 1024; i++) if (!it[i].f) vk3_aud[vk3_aud_n++] = (Vk3Aud){view, vk3_aud_layer, it[i].k, it[i].al, it[i].l, it[i].r, it[i].y, 1, it[i].s}; else {
		const uint32_t nd = it[i].n; const float w = it[i].w * it[i].sx / it[i].f->base, x = it[i].f->xb + it[i].dx, l = it[i].al == 0 ? x - 9 : it[i].al == 1 ? x - w / 2 : x - w;
		vk3_aud[vk3_aud_n++] = (Vk3Aud){view, vk3_aud_layer, it[i].k, it[i].al, l, l + w, it[i].y, it[i].sx, (const char *)G(RD32(nd + 0xe8) > 15 ? RD32(nd + 0xd4) : nd + 0xd4)};
	}
}
static void vk3_fit_tick(uint32_t m) {   /* m: the menu manager; its views +0x3c, how often each is open +0x5c */
	static int on = -1; if (on < 0) { const char *e = getenv("RECOMP_VK3_FIT"); on = !(e && *e == '0') && !vk3_ja; }
	const uint32_t vs = m ? RD32(m + 0x3c) : 0, cnt = m ? RD32(m + 0x5c) : 0; if (!on || vs < 0x81000000u || cnt < 0x81000000u) return;
	for (int v = 0; v < 116; v++) {
		if ((int32_t)RD32(cnt + 4 * (uint32_t)v) <= 0) continue;
		const uint32_t o = RD32(vs + 4 * (uint32_t)v), la = o >= 0x81000000u && o < 0xe0000000u && RD32(o + 4) ? RD32(o + 0x80) : 0;
		for (int Li = 0; la >= 0x81000000u && la < 0xe0000000u && Li < 6; Li++) {
			const uint32_t ly = RD32(la + 4 * (uint32_t)Li), t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;
			if (t < 0x81000000u || t >= 0xe0000000u) break;
			vk3_aud_layer = Li; vk3_fit_layer(t, v);
		}
	}
	if (vk3_aud_n) vk3_aud_report();
}

static struct { int on; float x0, x1, y0, y1; } vk3_date;   /* the girl's menu: its "date" plate */
static struct { int on; float x, y; } vk3_board; static volatile int vk3_board_req, vk3_board_px, vk3_board_py;   /* the formation's board: a member being moved, its place on screen */
/* A member put under the pointer at once: the game's own steps (fn_810f2192(board, member, 0 +z, 1 -z, 2 +x, 3 -x): 0.2 of a square, past
 * another member if one is in the way, refused at the edge), as many as it takes, in one frame. The place on screen is the game's
 * (fn_810f1f5a, s0 s1), so how the board lies to the camera is measured, not assumed. */
typedef void (*Vk3Fn)(Cpu *); Vk3Fn guest_lookup(uint32_t a);
static void vk3_board_at(Cpu *c, uint32_t b, uint32_t i, float *x, float *y) {
	Cpu n = *c; n.r[0] = b; n.r[1] = i; n.r[13] = (c->r[13] - 512) & ~7u; n.r[14] = 0xfffffffe; const Vk3Fn fn = guest_lookup(0x810f1f5a); if (!fn) return;
	fn(&n); *x = n.vfp.f[0]; *y = n.vfp.f[1];
}
static void vk3_board_walk(Cpu *c, uint32_t b, uint32_t v23) {
	const uint32_t i = RD32(RD32(v23 + 0xac) + 0x14), px = b + 16 * i + 8, pz = b + 16 * i + 16; if (b < 0x81000000u || i > 7) return;
	const float tx = (float)vk3_board_px, ty = (float)vk3_board_py, x00 = rdf(px), z00 = rdf(pz); float sx = 0, sy = 0; int steps = 0;
	#define VK3_WF(a, v) do { const float v_ = (v); memcpy(G(a), &v_, 4); } while (0)
	for (int round = 0; round < 3; round++) {
		const float x0 = rdf(px), z0 = rdf(pz); float ax = 0, ay = 0, bx = 0, by = 0;
		vk3_board_at(c, b, i, &sx, &sy);
		VK3_WF(px, x0 + 0.2f); vk3_board_at(c, b, i, &ax, &ay); VK3_WF(px, x0);
		VK3_WF(pz, z0 + 0.2f); vk3_board_at(c, b, i, &bx, &by); VK3_WF(pz, z0);
		ax -= sx; ay -= sy; bx -= sx; by -= sy; const float det = ax * by - ay * bx; if (fabsf(det) < 1e-3f) break;
		const float wx = x0 + 0.2f * ((tx - sx) * by - (ty - sy) * bx) / det, wz = z0 + 0.2f * (ax * (ty - sy) - ay * (tx - sx)) / det;   /* (the wanted place on the board) */
		int moved = 0, stuck = 0;
		for (int k = 0; k < 90 && stuck != 3; k++) {
			const float x = rdf(px), z = rdf(pz), nx = wx - x, nz = wz - z; int ax1 = fabsf(nx) >= fabsf(nz);
			if (stuck & (ax1 ? 1 : 2)) ax1 = !ax1;
			const float need = ax1 ? nx : nz; if (fabsf(need) < 0.11f) { stuck |= ax1 ? 1 : 2; continue; }
			const int no = (int)guest_call4(c, 0x810f2193, b, i, ax1 ? (need > 0 ? 2 : 3) : (need > 0 ? 0 : 1), 0);
			const float mx = wx - rdf(px), mz = wz - rdf(pz);
			if (no || mx * mx + mz * mz >= nx * nx + nz * nz) { VK3_WF(px, x); VK3_WF(pz, z); stuck |= ax1 ? 1 : 2; } else { moved++; stuck = 0; }
		}
		steps += moved; if (!moved) break;
	}
	vk3_board_at(c, b, i, &sx, &sy); Cpu t = *c; t.vfp.f[0] = sx; t.vfp.f[1] = sy; guest_call(&t, 0x8116cb73, v23, 0);
	if (steps) guest_call(c, 0x8120b1e1, 0x11, 0);   /* (the step's sound, once) */
	if (vk3_trace()) fprintf(stderr, "vk3 board: frame %llu: to the pointer %d,%d: %.1f,%.1f -> %.1f,%.1f in %d steps, on screen %.0f,%.0f\n", (unsigned long long)display_frames(), vk3_board_px, vk3_board_py, x00, z00, rdf(px), rdf(pz), steps, sx, sy);
}
/* the camp's rows under the pointer: the game's own row down / row up (fn_811687d2 / fn_8116894a: the light, the index +0xac), as many
 * as it takes, all in this frame, then the step's sound once -- no arrow is pressed (2026-12-22, the user: the light walked) */
static volatile int vk3_camp_to = -1, vk3_camp_tab; static volatile int vk3_menu_open;   /* (open: any menu on the manager's stack) */
static void vk3_camp_go(Cpu *c, uint32_t o) {
	const int to = vk3_camp_to; if (to < 0) return;
	vk3_camp_to = -1; if (!o) return;
	const int tab = (int)RD32(o + 0xa8), row = (int)RD32(o + 0xac), n = tab >= 0 && tab < 7 ? (int)RD32(0x8156fde8 + 4 * (uint32_t)tab) : 0;
	if (tab != vk3_camp_tab || to >= n || row >= n || row < 0 || to == row) return;
	for (int k = 0; k < 4 && (int)RD32(o + 0xac) != to; k++) guest_call(c, to > row ? 0x811687d3 : 0x8116894b, o, 0);
	guest_call(c, 0x8120b1e1, 0x11, 0);
	if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: camp row %d -> %d at once\n", (unsigned long long)display_frames(), row, (int)RD32(o + 0xac));
}
static uint32_t vk3_mp_node(uint32_t menu, uint32_t i); static int vk3_talk_open(void);
#include "vk3_sweep.h"   /* (test runs: every place the arrows reach against the mouse) */
static void vk3_menu_ptr_tick(Cpu *c) {
	const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0), o = m ? RD32(m + 0x74) : 0, v = o >= 0x81000000u ? RD32(o) : 0;
	/* the menu in front: the manager's stack of open MENU_TYPE_* numbers (+0xb0 first, +0xb4 past the last; found 2026-12-16:
	 * the camp's top alone [6], its Slots member list over it [6, 8]); the pointer acts only while a described one is on top */
	const uint32_t sb = m ? RD32(m + 0xb0) : 0, se = m ? RD32(m + 0xb4) : 0;
	const uint32_t top = sb >= 0x81000000u && se > sb && se - sb < 0x100 ? RD32(se - 4) : 0xffffffffu;
	const uint32_t cls = v == 0x81610318u && top == 0x06 ? v : 0;
	vk3_menu_open = top != 0 && top != 0xffffffffu;
	vk3_camp_go(c, cls ? o : 0);
	if (cls != vk3_menu_cls) fprintf(stderr, "vk3 menu: frame %llu: %s (0x%x; menu type 0x%x on top)\n", (unsigned long long)display_frames(), cls ? "the camp's top: the menu pointer" : "no described menu", o, top);
	vk3_menu_obj = cls ? o : 0; vk3_menu_cls = cls;
	if (!__atomic_exchange_n(&vk3_walk_lock, 1, __ATOMIC_ACQUIRE)) {
		if (vk3_walk_at && display_frames() - vk3_walk_at < 2 && vk3_lw.ok && vk3_lw.view == vk3_walk_view && vk3_walk_cur < vk3_lw.n) { vk3_lw.cur = vk3_walk_cur; vk3_lw.ix = vk3_walk_ix; }
		else vk3_list_tick(c, m);
		vk3_ls_give(); __atomic_store_n(&vk3_walk_lock, 0, __ATOMIC_RELEASE); }
	 if (vk3_now_st == 2) vk3_now_st = 0;
	if (vk3_set_view && vk3_now_st != 1) { const uint32_t lb = RD32(vk3_set_view + 0xac); if (vk3_lw.ok && vk3_lw.view == vk3_set_view && lb >= 0x81000000u && lb < 0xe0000000u) WR32(lb + 0x14, (uint32_t)vk3_set_to); vk3_set_view = 0; }
	 vk3_fit_tick(m);
	vk3_arw_tick(m);
	{ /* a tutorial picture (fn_8103c920()'s object, class 0x816155b4, opened by fn_8121f56a from the field, a battle, a script or
	   * "Information"): +0xa8 1 while shown (2: a text in the message window), +0xac its page, +0xb0 the pages; ← / → turn them, only ×
	   * closes it (fn_8121f6d8). Layer 1 (tuto_tub.ana): node 0 the pages' plate (two pages or more), node 1 "Close" */
	  const uint32_t o = guest_call(c, 0x8103c921, 0, 0); const int on = o >= 0x81000000u && o < 0xe0000000u && RD32(o) == 0x816155b4u && RD32(o + 0xa8) == 1;
	  if (on) { vk3_tut.page = (int)RD32(o + 0xac); vk3_tut.pages = (int)RD32(o + 0xb0);
		  const uint32_t la = RD32(o + 0x80), L1 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la + 4) : 0, t = L1 >= 0x81000000u && L1 < 0xe0000000u ? RD32(L1 + 0x10c) : 0;
		  for (int k = 0; k < 2; k++) { const uint32_t nd = t >= 0x81000000u && t < 0xe0000000u ? RD32(t + 4 * (uint32_t)k) : 0; vk3_tut.b[k][0] = 1; vk3_tut.b[k][1] = 0;
			  if (vk3_node_ok(nd) && !(RD32(nd + 0x10) & 0x10)) { float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; vk3_niv = 0; vk3_node_parts(nd, -100, 644, 300, &x0, &x1, &y0, &y1); vk3_tut.b[k][0] = x0; vk3_tut.b[k][1] = x1; vk3_tut.b[k][2] = y0; vk3_tut.b[k][3] = y1; } } }
	  if (vk3_trace() && (on != vk3_tut.on || (on && vk3_tut.page != vk3_tut.was))) fprintf(stderr, "vk3 tutorial: frame %llu: %s, page %d of %d; pages %.0f..%.0f x %.0f..%.0f, close %.0f..%.0f x %.0f..%.0f\n", (unsigned long long)display_frames(), on ? "shown" : "gone", vk3_tut.page + 1, vk3_tut.pages,
		  vk3_tut.b[0][0], vk3_tut.b[0][1], vk3_tut.b[0][2], vk3_tut.b[0][3], vk3_tut.b[1][0], vk3_tut.b[1][1], vk3_tut.b[1][2], vk3_tut.b[1][3]);
	  vk3_tut.was = vk3_tut.page; vk3_tut.on = on; }
	{ /* the quest's card (the quest manager fn_8103c9d8(): +0x54 on, +0x50 the card, vtable's layout quest_clear.ana; the card's +0xb4: 1 a quest given,
	   * 2 cleared, 3 "Accept" / "Decline"): fn_8121c1b6 takes ○, and × with 3 only. Its plates: nodes 22 / 23 (one button), 24 accept, 25 decline */
	  const uint32_t q = guest_call(c, 0x8103c9d9, 0, 0), o = q >= 0x81000000u && RD8(q + 0x54) ? RD32(q + 0x50) : 0; const int on = o >= 0x81000000u && o < 0xe0000000u ? (int)RD32(o + 0xb4) : 0;
	  if (on == 3) { const uint32_t la = RD32(o + 0x80), L0 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
		  for (int k = 0; k < 2; k++) { const uint32_t nd = t >= 0x81000000u && t < 0xe0000000u ? RD32(t + 4 * (uint32_t)(24 + k)) : 0; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; vk3_niv = 0;
			  if (vk3_node_ok(nd)) vk3_node_parts(nd, -100, 644, 300, &x0, &x1, &y0, &y1); vk3_card.b[k][0] = x0; vk3_card.b[k][1] = x1; vk3_card.b[k][2] = y0; vk3_card.b[k][3] = y1; } }
	  if (on != vk3_card.on && vk3_trace()) fprintf(stderr, "vk3 card: frame %llu: kind %d; accept %.0f..%.0f x %.0f..%.0f, decline %.0f..%.0f\n", (unsigned long long)display_frames(), on, vk3_card.b[0][0], vk3_card.b[0][1], vk3_card.b[0][2], vk3_card.b[0][3], vk3_card.b[1][0], vk3_card.b[1][1]);
	  if (on) vk3_qname_fit();
	  vk3_card.on = on; }
	{ /* "Skip Event": the event manager's +0x38 (class 0x81611080), +0xa8 set for 90 frames after a first START; a second START skips -- so does a click on it */
	  const uint32_t o = vk3_event_mgr ? RD32(vk3_event_mgr + 0x38) : 0; int on = 0;
	  if (o >= 0x81000000u && o < 0xe0000000u && RD32(o) == 0x81611080u && RD8(o + 0xa8)) {
		  const uint32_t la = RD32(o + 0x80), L0 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
		  for (int i = 0; t >= 0x81000000u && t < 0xe0000000u && i < 16; i++) { const uint32_t nd = RD32(t + 4 * (uint32_t)i); if (!vk3_node_ok(nd)) break; vk3_niv = 0; vk3_node_parts(nd, -100, 644, 300, &x0, &x1, &y0, &y1); }
		  if (x1 > x0) { vk3_skipb[0] = x0; vk3_skipb[1] = x1; vk3_skipb[2] = y0; vk3_skipb[3] = y1; on = 1; } }
	  if (on != vk3_skip_on && vk3_trace()) fprintf(stderr, "vk3 skip: frame %llu: prompt %s %.0f..%.0f x %.0f..%.0f\n", (unsigned long long)display_frames(), on ? "shown" : "gone", vk3_skipb[0], vk3_skipb[1], vk3_skipb[2], vk3_skipb[3]);
	  vk3_skip_on = on; }
	{ /* the girl's menu (guild / shop / hospital cast, view 31): of its three touch plates (nodes 0x81574758 [k]: touch, date, battle) the game
	   * shows only "date", 1, and □ presses it as a finger does (fn_81170198): shown = node bit 0x10 clear, +0xb8 + k not barred */
	  const uint32_t vs = m ? RD32(m + 0x3c) : 0, cnt = m ? RD32(m + 0x5c) : 0, v = vs >= 0x81000000u && cnt >= 0x81000000u && (int32_t)RD32(cnt + 4 * 31) > 0 ? RD32(vs + 4 * 31) : 0;
	  const uint32_t la = v >= 0x81000000u && RD32(v + 4) ? RD32(v + 0x80) : 0, L0 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la) : 0, t = L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0;
	  { static long at = -2; if (at == -2) { const char *e = getenv("RECOMP_VK3_DATE_SHOW"); at = e ? atol(e) : -1; }   /* (test runs: from that frame the plate is shown, without the girl's love) */
	    if (at >= 0 && t && display_frames() >= (uint64_t)at) { at = -1; guest_call4(c, 0x8116ff87, v, 1, 1, 0); } }
	  const uint32_t nd = t >= 0x81000000u && t < 0xe0000000u ? RD32(t + 4 * RD32(0x8157475cu)) : 0; int on = 0;
	  if (vk3_node_ok(nd) && !(RD32(nd + 0x10) & 0x10) && !RD8(v + 0xb9) && RD32(v + 0xb4) == 0xffffffffu) {
		  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; vk3_niv = 0; vk3_node_parts(nd, -100, 644, 300, &x0, &x1, &y0, &y1);
		  if (x1 > x0) { on = 1; vk3_date.x0 = x0; vk3_date.x1 = x1; vk3_date.y0 = y0; vk3_date.y1 = y1; } }
	  if (on != vk3_date.on && vk3_trace()) fprintf(stderr, "vk3 date: frame %llu: plate %s %.0f..%.0f x %.0f..%.0f\n", (unsigned long long)display_frames(), on ? "shown" : "gone", vk3_date.x0, vk3_date.x1, vk3_date.y0, vk3_date.y1);
	  vk3_date.on = on; }
	{ /* (the walk to the pointer: vk3_board_walk, above) the formation's board (menu 0x25, controller vtable 0x8160cf84, fn_810f0f70; +0x10 its step: 1 a member is being moved): the arrows
	   * move the member by 0.2 of a square at a time, held or not; view 23 +0xc8 / +0xcc is the member's place on screen (30 up: the
	   * yellow arrow's, fn_8116cb72), set after every move */
	  const uint32_t ctl = top == 0x25 ? guest_call(c, 0x81224143, RD32(m + 0xa4), 0) : 0, v23 = ctl >= 0x81000000u && ctl < 0xe0000000u && RD32(ctl) == 0x8160cf84u && RD32(ctl + 0x10) == 1 ? RD32(RD32(m + 0x3c) + 4 * 23) : 0;
	  const int on = v23 >= 0x81000000u && v23 < 0xe0000000u;
	  if (on) { vk3_board.x = rdf(v23 + 0xc8); vk3_board.y = rdf(v23 + 0xcc) + 30; }
	  if (on && vk3_board_req) { vk3_board_walk(c, RD32(ctl + 0x18), v23); vk3_board.x = rdf(v23 + 0xc8); vk3_board.y = rdf(v23 + 0xcc) + 30; vk3_board_req = 0; }
	  if (on != vk3_board.on && vk3_trace()) fprintf(stderr, "vk3 board: frame %llu: %s at %.0f,%.0f\n", (unsigned long long)display_frames(), on ? "a member moves" : "done", vk3_board.x, vk3_board.y);
	  vk3_board.on = on; }
	{ /* the help bar: live while the same menus are open and its label nodes are still where it left them */
	  const uint32_t sig = vk3_menu_stack_sig(c);
	  int live = sig && sig == vk3_hb.sig;
	  for (int i = 0; i < 7 && live; i++) if (vk3_hb.lab[i] && rdf(vk3_hb.lab[i] + 0x1c) != vk3_hb.y) live = 0;
	  if (live != vk3_hb.live && vk3_trace()) fprintf(stderr, "vk3 bar: frame %llu: %s\n", (unsigned long long)display_frames(), live ? "the help bar takes clicks" : "no help bar");
	  vk3_hb.live = live; }
	{ /* RECOMP_VK3_NODE_DUMP=<frame>[,<frame>...] (research): every layer's nodes of the described menu -- xy, anim +0x58, frame +0x5c, +0x8c, and
	   * the parts of their frame (L = node+0xc: parts L+0x14 (0x60 each), frames L+0x18 [] -> int lists ending -1) */
	  static char *spec; static int init; if (!init) { init = 1; const char *e = getenv("RECOMP_VK3_NODE_DUMP"); if (e) spec = strdup(e); }
	  static uint64_t done;
	  /* (<frame>:<n> dumps the manager's view n instead, mgr+0x3c [n]; RECOMP_VK3_NODE_DUMP_VIEW=<n> for every frame) */
	  static int dview = -2; if (dview == -2) { const char *e = getenv("RECOMP_VK3_NODE_DUMP_VIEW"); dview = e ? atoi(e) : -1; }
	  uint32_t dobj = vk3_menu_obj;
	  if (spec) {
		  const uint64_t fr = display_frames(); int hit = 0, vw = dview;
		  for (const char *p = spec; *p; ) { const uint64_t a = strtoull(p, (char **)&p, 10); int v = dview; if (*p == ':') { p++; v = (int)strtol(p, (char **)&p, 10); } if (a == fr && done != fr) { hit = 1; vw = v; } if (*p == ',') p++; else break; }
		  if (hit && vw >= 0) { const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0), vs = m ? RD32(m + 0x3c) : 0; dobj = vs >= 0x81000000u ? RD32(vs + 4 * (uint32_t)vw) : 0; }
		  if (hit && dobj) {
			  done = fr;
			  const uint32_t ls = RD32(dobj + 0x80);
			  fprintf(stderr, "vk3 dump: frame %llu tab %u\n", (unsigned long long)fr, RD32(dobj + 0xa8));
			  for (int li = 0; li < 6; li++) { const uint32_t lay = RD32(ls + 4 * li); if (lay < 0x81000000u || lay >= 0xe0000000u) break; const uint32_t tab = RD32(lay + 0x10c); if (tab < 0x81000000u || tab >= 0xe0000000u) break;
			  for (int i = 0; i < 512; i++) {
				  const uint32_t n = RD32(tab + 4 * i); if (n < 0x81000000u || n >= 0xe0000000u || (RD32(n) >> 24) != 0x81) break; const uint32_t L = RD32(n + 0xc); fprintf(stderr, "vk3 dump: L%d ", li);
				  const int32_t fi = (int32_t)RD32(n + 0x5c) + (int32_t)RD32(n + 0x8c);
				  fprintf(stderr, "node %d cls %x L %x xy %.1f %.1f anim %d frame %d (+%d) base %u flags %x |", i, RD32(n), L, rdf(n + 0x18), rdf(n + 0x1c), (int32_t)RD32(n + 0x58), (int32_t)RD32(n + 0x5c), (int32_t)RD32(n + 0x8c), RD32(n + 0x98), RD32(n + 0x10));
				  fprintf(stderr, " w"); for (int k = 0x20; k < 0x58; k += 4) fprintf(stderr, " %g", rdf(n + k)); fprintf(stderr, " |");
				  const uint32_t parts = RD32(L + 0x14), frames = RD32(L + 0x18), lst = fi >= 0 && fi < 4096 ? RD32(frames + 4 * (uint32_t)fi) : 0;
				  for (int k = 0; lst >= 0x81000000u && k < 6; k++) {
					  const int32_t pi = (int32_t)RD32(lst + 4 * (uint32_t)k); if (pi < 0) break;
					  const uint32_t pt = parts + 0x60 * (uint32_t)pi;
					  fprintf(stderr, " part %d uv %.0f %.0f %.0f %.0f tex %u off %.1f %.1f size %.1f %.1f scale %.2f %.2f;", pi, rdf(pt + 0x10), rdf(pt + 0x14), rdf(pt + 0x18), rdf(pt + 0x1c), RD32(pt), rdf(pt + 0x20), rdf(pt + 0x24), rdf(pt + 0x48), rdf(pt + 0x4c), rdf(pt + 0x40), rdf(pt + 0x44));
				  }
				  fprintf(stderr, "\n");
			  }
			  }
		  }
	  } }
	{ /* RECOMP_VK3_NODE_PROBE=1 (research): the described menu's layer-0 nodes (fn_8100978e(menu,0)+0x10c), once per menu and
	   * cursor: index, node, class, x, y (+0x18/+0x1c), the words +0x20..+0x3c */
	  static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_NODE_PROBE") != 0;
	  static uint32_t last_key;
	  if (on && vk3_menu_obj) {
		  const uint32_t key = vk3_menu_obj ^ (RD32(vk3_menu_obj + 0xa8) << 8) ^ (RD32(vk3_menu_obj + 0xac) << 16);
		  if (key != last_key) {
			  last_key = key;
			  const uint32_t ls = RD32(vk3_menu_obj + 0x80);   /* (fn_8100978e: the layers, menu+0x80 [i]) */
			  fprintf(stderr, "vk3 nodes: frame %llu: menu 0x%x tab %u row %u layers 0x%x\n", (unsigned long long)display_frames(), vk3_menu_obj, RD32(vk3_menu_obj + 0xa8), RD32(vk3_menu_obj + 0xac), ls);
			  for (int L = 0; ls >= 0x81000000u && L < 4; L++) {
				  const uint32_t l = RD32(ls + 4 * L), tab = l >= 0x81000000u && l < 0xe0000000u ? RD32(l + 0x10c) : 0;
				  if (!tab || tab < 0x81000000u || tab >= 0xe0000000u) break;
				  for (int i = 0; i < 64; i++) {
					  const uint32_t n = RD32(tab + 4 * i);
					  if (n < 0x81000000u || n >= 0xe0000000u || (RD32(n) >> 24) != 0x81) break;
					  fprintf(stderr, "vk3 nodes: L%d %3d 0x%x cls 0x%x xy %.1f %.1f |", L, i, n, RD32(n), rdf(n + 0x18), rdf(n + 0x1c));
					  for (int k = 0x20; k < 0x40; k += 4) fprintf(stderr, " %08x", RD32(n + k));
					  const uint32_t sub = RD32(n + 0x7c);   /* (a picture node: its sprite, +0x3c the place) */
					  if (RD32(n) == 0x81607e58u && sub >= 0x81000000u && sub < 0xe0000000u) { fprintf(stderr, " | sub"); for (int k = 0x30; k < 0x5c; k += 4) fprintf(stderr, " %.1f", rdf(sub + k)); }
					  fprintf(stderr, "\n");
				  }
			  }
		  }
	  } }
}

/*
 * What counts frames in a game that otherwise runs on the clock (found by looking at the whole memory at 30 and at 60 fps,
 * vk3_framescan.h, 2026-12-23). Both are the shared code every menu / every effect goes through, not a screen's own:
 *  - vk3_lay_step: fn_81001cce(s0: seconds, layout) moves a 2D layout's animation on by s0 * 60; its one caller always gives
 *    speed / 30. Here the seconds are the frame's own.
 *  - vk3_fx_step (after 0x81288da2): the effects' library is given its step in frames of 1/30 s at s1.
 * The factor is the engine's own time of this frame over 1/30 s; at the 30 fps setting nothing is touched.
 */
static int vk3_hold30;                      /* a shop's minigame is on: 30 fps whatever the setting (vk3_touch_tick) */
uint32_t display_edge_us(void);             /* (runtime gfx/display.c) */
static float vk3_k = 1.0f;                  /* this frame's time over 1/30 s (1 at the 30 fps setting) */
static int vk3_tk = 1, vk3_tk_was = 1;      /* a 1/30 s step ends in this frame; ended in the last one */
/* The game's heaps are locked only while the task manager runs its parallel phase (flag 4 of the heap's +0x40: the lock and the
 * unlock each ask fn_81253358's [[0x8162fa0c]+0x98]+0x28). The render thread works outside that phase too: when the phase ended
 * between its lock and its unlock, the heap stayed locked for good and the game stood still at the main thread's next allocation
 * (2026-12-26, a menu opened in play); when it began in between, two threads were in the heap at once. So a heap with flag 4
 * takes flag 2 (always locked) before its first use. vk3_heap: right before the lock's test, at all three places that take it.
 * Tests: RECOMP_VK3_HEAP_RACE=old | wide | old,wide -- old: as the game has it; wide: once in 30
 * frames the render thread takes and lets go the effects' heap with the game's own two functions, in only once the phase runs
 * and out only after its end, so the old way hangs at once; log: who uses the heaps. */
static int vk3_heap_test(void) {
	static int m = -1;
	if (m < 0) { const char *e = getenv("RECOMP_VK3_HEAP_RACE"); m = e ? (strstr(e, "old") ? 1 : 0) | (strstr(e, "wide") ? 2 : 0) | (strstr(e, "log") ? 4 : 0) : 0; }
	return m;
}
static __thread int vk3_heap_forced;   /* inside vk3_heap_tick */
/* wide: the forced lock and unlock wait, at most 50 ms, for the phase to run (on = 1) or to end; the ms it took, -1: not forced */
static int vk3_heap_wide(Cpu *c, int on) {
	if (!vk3_heap_forced) return -1;
	const uint32_t s = RD32(0x8162fa0cu), t = s ? RD32(s + 0x98) : 0; int ms = 0;
	if (!t) return -1;
	while (!RD32(t + 0x28) == on && ms < 500) { struct timespec d = { 0, 100000 }; nanosleep(&d, 0); ms++; }
	return ms / 10;
}
void recomp_hook_vk3_heap(Cpu *c) {
	const uint32_t a = c->r[0] + 0x40, f = RD32(a);
	if (vk3_heap_test() & 4) {   /* log: who takes the heaps besides the main thread: the thread's stack, the heap, the return addresses */
		static uint32_t seen[256]; static int n; uint32_t k = c->r[13] & 0xffffe000u, r[7] = { 0 }; int m = 0;
		for (uint32_t q = c->r[13]; q < c->r[13] + 0x180 && m < 7 && (q & 0xfff || q == c->r[13]); q += 4) { const uint32_t w = RD32(q); if ((w & 1) && w > 0x81000000u && w < 0x81450000u) r[m++] = w - 1; }
		k ^= r[1] * 31 ^ r[2] * 7; int i = 0; while (i < n && seen[i] != k) i++;
		if (i == n && n < 256 && ((c->r[13] >> 28) == 0xb || (f & 4))) { seen[n++] = k; fprintf(stderr, "vk3 heap user: sp %#x heap %#x flags %#x from %#x %#x %#x %#x %#x %#x\n", c->r[13], c->r[0], f, r[0], r[1], r[2], r[3], r[4], r[5]); }
	}
	vk3_heap_wide(c, 1);
	if ((f & 6) == 4 && !(vk3_heap_test() & 1)) WR32(a, f | 2);
}
/* The end of a movie. Every frame the main thread queues "draw the movie's node" (fn_812a4306) and the render thread does it later
 * (fn_812a4432: the player is asked for its frame). At the end the main thread closes the player (fn_812a4e14) and at its next step deletes
 * the node, the movie and the player's owner (fn_811ad6da) without a look at what is still queued: a render thread one frame behind
 * drew from freed memory, where the title's picture was being loaded -- the video library walked a list without an end: a stack
 * overflow at the end of the first logo (seen once, 2026-12-28). Now a draw and a close or delete take turns, and a queued draw
 * of a deleted node draws nothing.
 * RECOMP_VK3_MOVIE_RACE (tests): old: as the game had it; wide: after a close the render thread is late (0.3 s a draw); log. */
static pthread_mutex_t vk3_movie_mx = PTHREAD_MUTEX_INITIALIZER; static __thread int vk3_movie_in; static volatile int vk3_movie_closed;
static uint32_t vk3_movie_dead[16]; static int vk3_movie_ndead;   /* deleted nodes (under the lock) */
static int vk3_movie_test(void) {
	static int m = -1;
	if (m < 0) { const char *e = getenv("RECOMP_VK3_MOVIE_RACE"); m = e ? (strstr(e, "old") ? 1 : 0) | (strstr(e, "wide") ? 2 : 0) | (strstr(e, "log") ? 4 : 0) : 0; }
	return m;
}
static void vk3_movie_lock(void) { if (!(vk3_movie_test() & 1) && !vk3_movie_in) { pthread_mutex_lock(&vk3_movie_mx); vk3_movie_in = 1; } }
static void vk3_movie_unlock(void) { if (vk3_movie_in) { vk3_movie_in = 0; pthread_mutex_unlock(&vk3_movie_mx); } }
static int vk3_movie_find(uint32_t node) { for (int i = 0; i < 16; i++) if (node && vk3_movie_dead[i] == node) return i; return -1; }
/* fn_812a4432(node), in: the render thread draws */
void recomp_hook_vk3_movie_draw(Cpu *c) {
	if (vk3_movie_test() & 2 && vk3_movie_closed) { struct timespec d = { 0, 300000000 }; nanosleep(&d, 0); }
	vk3_movie_lock();
	if (vk3_movie_find(c->r[0]) < 0) return;
	fprintf(stderr, "vk3 movie: a draw of a deleted node %#x%s\n", c->r[0], vk3_movie_test() & 1 ? "" : ", skipped");
	if (vk3_movie_test() & 1) return;
	static uint32_t none; if (!none) { none = guest_alloc(0x40, 16); memset(G(none), 0, 0x40); }
	c->r[0] = none;   /* (a node without a movie: the function does nothing) */
}
void recomp_ihook_vk3_movie_drawn(Cpu *c, int rd) { (void)c; (void)rd; vk3_movie_unlock(); }   /* its only way out (0x812a444a) */
void recomp_ihook_vk3_movie_close(Cpu *c, int rd) { (void)c; (void)rd; vk3_movie_lock(); }     /* right before the close (0x812a4e60) */
void recomp_ihook_vk3_movie_gone(Cpu *c, int rd) {                                             /* the handle is 0 (0x812a4e6a) */
	(void)c; (void)rd; vk3_movie_closed = 1; vk3_movie_unlock(); if (vk3_movie_test() & 4) fprintf(stderr, "vk3 movie: closed\n");
}
/* fn_812a41a0(node), the constructor: the address is a live node again */
void recomp_hook_vk3_movie_node(Cpu *c) { pthread_mutex_lock(&vk3_movie_mx); const int i = vk3_movie_find(c->r[0]); if (i >= 0) vk3_movie_dead[i] = 0; vk3_movie_closed = 0; pthread_mutex_unlock(&vk3_movie_mx); }
/* the destructors (fn_812a4208, fn_812a4236; fn_812a4272, fn_812a42b6 get node + 4); the node goes first, the player's owner after it */
static void vk3_movie_delete(uint32_t node) {
	pthread_mutex_lock(&vk3_movie_mx);
	if (vk3_movie_find(node) < 0) vk3_movie_dead[vk3_movie_ndead++ & 15] = node;
	pthread_mutex_unlock(&vk3_movie_mx);
	if (vk3_movie_test() & 4) fprintf(stderr, "vk3 movie: node %#x deleted, the render thread's last word on it: %u\n", node, RD32(node + 0x2c));
}
void recomp_hook_vk3_movie_del(Cpu *c) { vk3_movie_delete(c->r[0]); }
void recomp_hook_vk3_movie_del4(Cpu *c) { vk3_movie_delete(c->r[0] - 4); }
/* (tests only) right before the unlock's test (fn_8123f5c4) */
void recomp_hook_vk3_heap_end(Cpu *c) {
	static int n; const int ms = vk3_heap_wide(c, 0);
	if (ms >= 0 && (++n <= 5 || n % 20 == 0)) fprintf(stderr, "vk3 heap: render thread held heap %#x to the phase's end, %d ms (%d)\n", c->r[0], ms, n);
}
static void vk3_heap_tick(Cpu *c) {   /* from vk3_pace: the render thread, once a frame */
	static int k; if (!(vk3_heap_test() & 2) || ++k < 1500 || k % 30) return;
	const uint32_t h = RD32(0x816b068cu); if (!h || !(RD32(h + 0x40) & 4)) return;
	vk3_heap_forced = 1; guest_call(c, 0x8123f5ff, h, 0); guest_call(c, 0x8123f5c5, h, 0); vk3_heap_forced = 0;
}

/* fn_8125be7c, the system update, before it takes the frame's time. The time measured of a frame shakes by a part of a
 * millisecond; the picture is shown on the grid, so the time is put on whole periods of it (the rest is carried on: no time
 * is lost), and the motion is even. Then this frame's share of the console's 1/30 s for the counts below. */
void recomp_hook_vk3_frame(Cpu *c) {
	(void)c;
	static double rest, acc;
	const uint32_t ren = RD32(0x8162fa00); const float fps = ren ? rdf(ren + 0xa0) : 0.0f;
	vk3_tk_was = vk3_tk; vk3_k = 1.0f; vk3_tk = 1;
	if (display_frame_rate() < 60 || vk3_hold30 || !isfinite(fps) || fps < 1.0f) { rest = acc = 0; vk3_per30 = 1.0f; return; }
	double dt = 1.0 / fps;
	const double p = display_edge_us() / 1e6;
	if (p >= 0.004 && dt < 0.1) {   /* (fast-forward too: the grid's period is in the game's time, patch 0029) */
		double n = floor((dt + rest) / p + 0.5); if (n < 1) n = 1;
		rest += dt - n * p; if (rest < -0.1) rest = -0.1;   /* (frames shorter than a period, one after another: owed, not dropped, or the game runs ahead: 5 % at 120 on a 144 Hz screen) */
		dt = n * p; const float f = (float)(1.0 / dt); uint32_t w; memcpy(&w, &f, 4); WR32(ren + 0xa0, w);
	}
	const double k = dt * 30.0; vk3_k = k < 2.0 ? (float)k : 2.0f;
	if (k > 0.001) { const float n = k < 1.0 ? (float)(1.0 / k) : 1.0f; vk3_per30 += (n - vk3_per30) * (fabsf(n - vk3_per30) > 2.0f ? 0.5f : 0.05f); }
	acc += k; vk3_tk = acc >= 0.9999; if (vk3_tk) { acc -= 1.0; if (acc > 1.0) acc = 1.0; }
}
static float vk3_dt30(void) { return vk3_k; }
/* The counts (pack.toml IHOOKS; found by work: every "load, +- a constant, store" of the program, 2026-12-23), each hook right
 * after the count's own instruction. A whole number moves on only in the frames a 1/30 s step ends in (vk3_tk); a fraction moves by the
 * frame's share; a step a counter's end depends on (vk3_ts*) is all or nothing, as its counter. */
void recomp_ihook_vk3_tinc(Cpu *c, int reg) { if (!vk3_tk) c->r[reg] -= 1; }
void recomp_ihook_vk3_tdec(Cpu *c, int reg) { if (!vk3_tk) c->r[reg] += 1; }
void recomp_ihook_vk3_tinc8(Cpu *c, int reg) { if (!vk3_tk && ((c->r[reg] - 1) & 7)) c->r[reg] -= 1; }   /* (acts at each multiple of 8: leaves it at once) */
void recomp_ihook_vk3_tonce(Cpu *c, int reg) { (void)reg; if (!vk3_tk_was) c->r[0] = 0xffffffffu; }   /* (the trap's sound at "the count is n": once) */
void recomp_ihook_vk3_tnever(Cpu *c, int reg) { if (!vk3_tk) c->r[reg] = 0x7fffffffu; }   /* (the limit of the pad's key repeat: reached only at a step) */
void recomp_ihook_vk3_ks0(Cpu *c, int reg) { (void)reg; c->vfp.f[0] *= vk3_k; }
void recomp_ihook_vk3_ks1(Cpu *c, int reg) { (void)reg; c->vfp.f[1] *= vk3_k; }
void recomp_ihook_vk3_ts0(Cpu *c, int reg) { (void)reg; if (!vk3_tk) c->vfp.f[0] = 0; }
void recomp_ihook_vk3_ts1(Cpu *c, int reg) { (void)reg; if (!vk3_tk) c->vfp.f[1] = 0; }
void recomp_ihook_vk3_ts4(Cpu *c, int reg) { (void)reg; if (!vk3_tk) c->vfp.f[4] = 0; }
void recomp_ihook_vk3_ts5(Cpu *c, int reg) { (void)reg; if (!vk3_tk) c->vfp.f[5] = 0; }
/* fn_812244e8(vm, name, text, size): a game script's text, right before it is compiled. The opening's narration and five more scenes give each
 * voice line a time to be read out (WaitLittleAndPushButton) and count it in frames, a turn of the loop each: at 120 fps the line
 * was cut off after a quarter of it (a player's report, 2026-12-26). The count goes by the time passed instead, as the scripts' own Wait does;
 * written over the count and the debug print after it, the same length, in both languages. */
void recomp_hook_vk3_script(Cpu *c) {
	static const char old[] = "cnt++\r\n\t}\r\n\tPrint(\"count->[ \"+cnt+\" ]\")", ours[] = "cnt+=GetElapsedTime()*30\r\n\t}";
	enum { N = sizeof old - 1, M = sizeof ours - 1 };
	_Static_assert(M <= N, "the script's text cannot grow");
	const uint32_t t = c->r[2], n = c->r[3];
	if (t < 0x81000000u || n < N || n > 0x400000u) return;
	for (uint32_t i = 0; i + N <= n; i++) {
		if (RD8(t + i) != 'c') continue;
		uint32_t k = 1; while (k < N && RD8(t + i + k) == (uint8_t)old[k]) k++;
		if (k < N) continue;
		for (k = 0; k < N; k++) WR8(t + i + k, k < M ? (uint8_t)ours[k] : ' ');
		fprintf(stderr, "vk3 script: a voice line's wait goes by time\n");
	}
}
/* fn_81007118, an element's fade: its speed (alpha / duration, endless for an instant fade) times the whole 1/30 s steps of
 * this frame (the +0x2c of [0x8162d814]) -- at 60 and more often 0 of them, and endless x 0 is not a number: the alpha never came to its end,
 * and the menu waited for it for good (stat points opened and closed: no key worked; a player's report, 2026-12-26).
 * An instant fade ends in any frame. Right after both products. */
void recomp_ihook_vk3_fade1(Cpu *c, int reg) { (void)reg; if (isnan(c->vfp.f[1])) c->vfp.f[1] = INFINITY; }
void recomp_ihook_vk3_fade2(Cpu *c, int reg) { (void)reg; if (isnan(c->vfp.f[2])) c->vfp.f[2] = INFINITY; }
void recomp_hook_vk3_lay_step(Cpu *c) { c->vfp.f[0] *= vk3_dt30(); }
void recomp_ihook_vk3_fx_step(Cpu *c, int reg) { (void)reg;
	static int tr = -1; if (tr < 0) tr = getenv("RECOMP_VK3_FX_TRACE") != 0;
	if (tr) { static uint64_t f; static int n; if (display_frames() / 30 != f) { f = display_frames() / 30; n = 0; } if (n++ < 2) fprintf(stderr, "vk3 fx: frame %llu: step %g, dt30 %g\n", (unsigned long long)display_frames(), c->vfp.f[1], vk3_dt30()); }
	else c->vfp.f[1] *= vk3_dt30();
}

static int vk3_snd_n;   /* sounds asked for so far */
static int vk3_rates_cur(void) { return vk3_snd_n; }   /* (vk3_framescan.h) */
void recomp_hook_vk3_pace(Cpu *c) {
	vk3_heap_tick(c);
	vk3_framescan_tick(c);
	vk3_short_tick(c);
	vk3_bar_tick();
	vk3_touch_tick(c);
	vk3_menu_ptr_tick(c);
	{ /* RECOMP_VK3_MENU_PROBE=1 (research): watches up to 4 objects -- the menu last seen in the menu manager's +0xa8, and
	   * what the manager's +0x74 / +0x78 point at -- and prints each word of them (0x400 bytes) that changes, frame by frame
	   * (a word that changed 6 times is noise and dropped) */
	  static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_MENU_PROBE") != 0;
	  static uint32_t obj[4], snap[4][0x100]; static uint8_t noisy[4][0x100];
	  const uint32_t m = on ? guest_call(c, 0x8103c8e5, 0, 0) : 0;
	  if (m) { /* the manager's change of menus (+0xa0: 0 the new one loads, 1 the old one closes, 2 the new one opens, 3 none on), and
		   * what holds it when it lasts over 2 s: the elements whose fade (+0xac) has not come to its end, 2 (fn_81009a9c) */
		  static uint32_t st = 99; static uint64_t since; static int said; const uint32_t s = RD32(m + 0xa0);
		  if (s != st) { fprintf(stderr, "vk3 probe: frame %llu: menu change %u -> %u\n", (unsigned long long)display_frames(), st, s); st = s; since = display_frames(); said = 0; }
		  if (s != 3 && !said && display_frames() - since > 2u * (unsigned)(display_frame_rate() > 30 ? display_frame_rate() : 30)) { said = 1;
			  const uint32_t vs = RD32(m + 0x3c), cn = RD32(m + 0x4c);
			  for (int v = 0; vs && v < 0x61; v++) { const uint32_t w = RD32(vs + 4 * v); if (!w || !RD32(cn + 4 * v)) continue;
				  const int groups = (int)RD32(w + 0x38), copies = (int)RD32(w + 0x8c); int bad = 0;
				  for (int k = 0; k < (copies > 0 ? copies : 1); k++) for (int g = 0; g < groups && g < 16; g++) {
					  const uint32_t t = copies > 0 ? RD32(RD32(w + 0x90) + 4 * g) + 0x140 * k : RD32(RD32(w + 0x80) + 4 * g); if (t < 0x81000000u) continue;
					  for (int e = 0; e < (int)RD32(t + 0x110); e++) { const uint32_t q = RD32(RD32(t + 0x10c) + 4 * e); if (q < 0x81000000u || (RD32(q + 0x10) & 0x10) || RD32(q + 0xac) == 2) continue;
						  if (bad++ < 6) fprintf(stderr, "vk3 probe: held: view %d element %d: state %d, alpha %g, a ms %g, shown %u, wait %u\n", v, e, (int)RD32(q + 0xac), rdf(q + 0x2c), rdf(q + 0xb4), RD8(q + 0x9c), RD8(q + 0xc9)); } }
				  fprintf(stderr, "vk3 probe: held: view %d: %d elements not at their end\n", v, bad); } }
	  }
	  if (m) {
		  const unsigned long long f = (unsigned long long)display_frames();
		  uint32_t want[4] = { RD32(m + 0xa8), RD32(m + 0x74), RD32(m + 0x78), RD32(m + 0x7c) };
		  for (int k = 0; k < 4; k++) {
			  const uint32_t o = want[k];
			  if (o >= 0x81000000u && o != obj[k]) {
				  fprintf(stderr, "vk3 probe: frame %llu: slot %d object 0x%x class 0x%x\n", f, k, o, RD32(o));
				  obj[k] = o; memset(noisy[k], 0, sizeof noisy[k]);
				  for (int i = 0; i < 0x100; i++) snap[k][i] = RD32(o + 4 * i);
				  continue;
			  }
			  if (!obj[k]) continue;
			  int n = 0;
			  for (int i = 0; i < 0x100; i++) { const uint32_t v = RD32(obj[k] + 4 * i); if (v != snap[k][i]) {
				  if (noisy[k][i] < 255) noisy[k][i]++;
				  if (noisy[k][i] < 6 && n++ < 24) fprintf(stderr, "vk3 probe: frame %llu: %d+0x%x 0x%x -> 0x%x\n", f, k, 4 * i, snap[k][i], v);
				  snap[k][i] = v; } }
		  }
	  } }
	vk3_sweep_tick(guest_call(c, 0x8103c8e5, 0, 0));
	{ /* RECOMP_VK3_MENU_SURVEY=<start>:<period>:<type>[-<type>],... (test runs, 2026-12-17): every MENU_TYPE_* in turn, one per
	   * <period> frames from <start>, opened as RECOMP_VK3_CALL_MENU does; RECOMP_VK3_SURVEY_WAIT (default 300) frames later
	   * the log says what the mouse finds there (the open menus, the list in front, its rows, the lit one); then the survey's
	   * pointer stands on the next row for 60 frames and the log says whether the game's lit row followed (PASS / FAIL); then
	   * a right click (×) every 30 frames while any menu is open. Log: "vk3 survey: ..." (needs RECOMP_KBM_FORCE=1). */
	  static int init, nt, ti = -1, tgt = -1, vi0, done, key_cur; static uint32_t key_bit; static long start, per, wait, types[200];
	  if (!init) { init = 1; const char *e = getenv("RECOMP_VK3_MENU_SURVEY");
		  if (e) { char *q; start = strtol(e, &q, 0); per = *q == ':' ? strtol(q + 1, &q, 0) : 600; if (*q == ':') q++;
			  while (*q && nt < 200) { const long a = strtol(q, &q, 0); long b = a; if (*q == '-') b = strtol(q + 1, &q, 0);
				  for (long t = a; t <= b && nt < 200; t++) types[nt++] = t;
				  if (*q == ',') q++; else break; }
			  const char *w = getenv("RECOMP_VK3_SURVEY_WAIT"); wait = w ? strtol(w, NULL, 0) : 300;
			  vk3_sv_on = nt > 0 && per > wait + 70; } }
	  const uint64_t f = display_frames();
	  if (vk3_sv_on && nt > 0 && f >= (uint64_t)start && !done) {
		  const int i = (int)((f - (uint64_t)start) / (uint64_t)per); const long off = (long)((f - (uint64_t)start) % (uint64_t)per);
		  const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0);
		  char stk[128] = ""; int ns = 0;
		  { const uint32_t sb = m ? RD32(m + 0xb0) : 0, se = m ? RD32(m + 0xb4) : 0;
		    for (uint32_t p = sb; sb >= 0x81000000u && p < se && se - sb < 0x100 && ns < 12; p += 4, ns++) snprintf(stk + strlen(stk), sizeof stk - strlen(stk), " 0x%x", RD32(p)); }
		  if (i >= nt) { done = 1; vk3_sv_on = 0; fprintf(stderr, "vk3 survey: frame %llu: done (%d types; menus%s)\n", (unsigned long long)f, nt, ns ? stk : " none"); }
		  else {
			  if (i != ti) {
				  if (ti >= 0 && ns) {   /* (it would spoil the next ones: end the run, work\runs\survey.ps1 goes on in a new one) */
					  fprintf(stderr, "vk3 survey: type 0x%lx: STILL OPEN (menus%s): the run ends\n", types[ti], stk);
					  fflush(NULL); _Exit(0); }
				  ti = i; tgt = -1; vk3_sv_px = vk3_sv_py = -1;
				  fprintf(stderr, "vk3 survey: frame %llu: type 0x%lx: open\n", (unsigned long long)f, types[i]);
				  vk3_cm_req = (long)f; vk3_cm_req_type = types[i];
			  }
			  if (off == wait) {
				  fprintf(stderr, "vk3 survey: frame %llu: type 0x%lx: menus%s; ", (unsigned long long)f, types[i], ns ? stk : " none");
				  if (!vk3_lw.ok) fprintf(stderr, "no list in front\n");
				  else {
					  fprintf(stderr, "list view %d, %d rows, row %d lit%s:", vk3_lw.vi, vk3_lw.n, vk3_lw.cur, vk3_lw.any ? " (a click anywhere)" : vk3_lw.nav ? " (move table)" : "");
					  for (int k = 0; k < vk3_lw.n && k < 24; k++) fprintf(stderr, " %.0f,%.0f", vk3_lw.x[k], vk3_lw.y[k]);
					  fprintf(stderr, "\n");
					  for (int d = 0; vk3_lw.nav && vk3_lw.cur >= 0 && d < 4 && tgt < 0; d++) {   /* (a move table: a neighbour of the lit slot) */
						  const int k = (int)RD32(vk3_lw.nav + 16 * (uint32_t)vk3_lw.cur + 4 * (uint32_t)d);
						  if (k >= 0 && k < vk3_lw.n && k != vk3_lw.cur && vk3_lw.x[k] > 0) tgt = k; }
					  for (int d = 1; d < 2 * vk3_lw.n && tgt < 0 && vk3_lw.cur >= 0; d++) { const int k = vk3_lw.cur + (d & 1 ? (d + 1) / 2 : -d / 2);   /* (next, previous, ...: row 0 of the member list is its title) */
						  if (k < 0 || k >= vk3_lw.n) continue;
						  if (vk3_lw.x[k] > 0 && vk3_lw.x[k] < 960 && vk3_lw.y[k] > 0 && vk3_lw.y[k] < 544) tgt = k; }
					  if (getenv("RECOMP_VK3_SURVEY_FAR") && vk3_lw.cur >= 0) for (int k = 0; k < vk3_lw.n; k++)   /* (the farthest row instead) */
						  if (k != vk3_lw.cur && vk3_lw.x[k] > 0 && vk3_lw.x[k] < 960 && vk3_lw.y[k] > 0 && vk3_lw.y[k] < 544 && (tgt < 0 || abs(k - vk3_lw.cur) > abs(tgt - vk3_lw.cur))) tgt = k;
					  if (tgt >= 0) { vi0 = vk3_lw.vi; vk3_sv_px = (int)lrintf(vk3_lw.x[tgt]); vk3_sv_py = (int)lrintf(vk3_lw.y[tgt]); }
				  }
			  }
			  { static int said = -1; if (off > wait && off < wait + 60 && tgt >= 0 && said != i && vk3_lw.ok && vk3_lw.vi == vi0 && vk3_lw.cur == tgt) { said = i;
				  fprintf(stderr, "vk3 survey: frame %llu: type 0x%lx: row %d lit after %ld frames\n", (unsigned long long)f, types[i], tgt, off - wait); } }
			  if (off == wait + 60 && tgt >= 0) {
				  const int ok = vk3_lw.ok && vk3_lw.vi == vi0 && vk3_lw.cur == tgt;
				  fprintf(stderr, "vk3 survey: frame %llu: type 0x%lx: hover row %d at %d,%d -> %s (list view %d, row %d lit)\n", (unsigned long long)f, types[i], tgt, vk3_sv_px, vk3_sv_py, ok ? "PASS" : "FAIL", vk3_lw.ok ? vk3_lw.vi : -1, vk3_lw.cur);
				  vk3_sv_px = vk3_sv_py = -1;
				  if (!ok && vk3_lw.ok && vk3_lw.cur >= 0) {   /* does the menu take the arrows at all? one toward the row */
					  const float dx = vk3_lw.x[tgt] - vk3_lw.x[vk3_lw.cur], dy = vk3_lw.y[tgt] - vk3_lw.y[vk3_lw.cur];
					  key_bit = fabsf(dy) >= fabsf(dx) ? (dy > 0 ? 0x40u : 0x10u) : (dx > 0 ? 0x20u : 0x80u); key_cur = vk3_lw.cur;
					  vk3_mp_from = f + 2; vk3_mp_until = f + 5; vk3_mp_bits = key_bit; vk3_mp_next = f + 8;
				  } else key_bit = 0;
			  }
			  if (off == wait + 75 && key_bit) {
				  fprintf(stderr, "vk3 survey: frame %llu: type 0x%lx: an arrow 0x%x -> row %d lit (was %d): %s\n", (unsigned long long)f, types[i], key_bit, vk3_lw.ok ? vk3_lw.cur : -1, key_cur,
					  vk3_lw.ok && vk3_lw.cur != key_cur ? "the menu takes keys (the mouse misses)" : "the menu takes no keys here");
				  key_bit = 0;
			  }
			  if (off >= wait + 80 && (off - wait - 80) % 30 == 0 && ns) vk3_sv_press = 2;
		  }
	  } }
	{ /* a weapon found gets its name once ("Fool's " + "Short Bow"), and the save keeps it (name[0x40]): up to 0.2.4 our text had the first
	   * part without its space, so saves hold "Fool'sShort Bow". The space is put back in the game data block, every ~4 s (a load may come any time) */
	  static const char *const pre[5] = {"Fool's", "Victor's", "Hero's", "King's", "God's"};
	  const uint32_t g = RD32(0x81626520);
	  if (g && !vk3_ja && display_frames() % 128 == 0) {
		  char *const b = (char *)G(g), *const e = b + 0xc5db8 - 0x40;
		  for (char *q = b + 8; q < e && (q = (char *)memchr(q, '\'', (size_t)(e - q))) != NULL; q++) {
			  if (q[1] != 's' || q[2] < 'A' || q[2] > 'Z') continue;
			  for (int i = 0; i < 5; i++) {
				  const size_t n = strlen(pre[i]); char *const w = q + 2 - n;
				  if (memcmp(w, pre[i], n) || (w[-1] >= 0x20 && w[-1] < 0x7f)) continue;
				  const size_t l = strnlen(w, 0x40); if (l + 1 >= 0x40) break;
				  memmove(w + n + 1, w + n, l - n + 1); w[n] = ' ';
				  fprintf(stderr, "vk3 names: frame %llu: \"%s\" (+0x%x)\n", (unsigned long long)display_frames(), w, (unsigned)(w - b)); break;
			  } } } }
	{ /* RECOMP_VK3_POKE=<frame>:<offset>:<value>[b],... (test runs): writes a word (b: a byte; h: again every frame) of the game data block (DAT_81626520, the
	   * savedata's layout) at that frame -- what a load resets, e.g. an illness: 0x3f800000 at a hero's +0x1b8 */
	  static const char *pk; static int init; if (!init) { init = 1; pk = getenv("RECOMP_VK3_POKE"); }
	  while (pk && *pk) { char *q; const uint64_t at = strtoull(pk, &q, 10); if (display_frames() < at) break;
		  const uint32_t g = RD32(0x81626520), off = *q == ':' ? (uint32_t)strtoul(q + 1, &q, 0) : 0, val = *q == ':' ? (uint32_t)strtoul(q + 1, &q, 0) : 0; const int by = *q == 'b'; if (by) q++; const int hold = *q == 'h'; if (hold) q++;
		  static struct { uint32_t off, val; } hv[16]; static int nh; if (hold && nh < 16) { hv[nh].off = off; hv[nh++].val = val; }
		  if (g && off < 0xc5db8) { fprintf(stderr, "vk3 poke: frame %llu: +0x%x 0x%x -> 0x%x\n", (unsigned long long)display_frames(), off, by ? RD8(g + off) : RD32(g + off), val); if (by) *(uint8_t *)G(g + off) = (uint8_t)val; else WR32(g + off, val); }
		  vk3_pk_n = nh; vk3_pk = &hv[0].off; pk = *q == ',' ? q + 1 : NULL; }
	  for (int i = 0; i < vk3_pk_n; i++) { const uint32_t g = RD32(0x81626520); if (g && vk3_pk[2 * i] < 0xc5db8) WR32(g + vk3_pk[2 * i], vk3_pk[2 * i + 1]); } }
	{ /* RECOMP_VK3_VOLUME=<frame>:<voice>:<bgm>:<se>,... (test runs): the options' three volumes in %, stored and handed to the sound as the options page does
	   * (the store keeps 100 - %; the setters fn_8120bcf6 / bd60 voice, bbd8 BGM, bc40 SE) */
	  static const char *vk; static int init; if (!init) { init = 1; vk = getenv("RECOMP_VK3_VOLUME"); } unsigned at, v[3];
	  if (vk && sscanf(vk, "%u:%u:%u:%u", &at, &v[0], &v[1], &v[2]) == 4 && display_frames() >= at) { static const char *key[3] = {"OPTION_VOLUME_VOICE", "OPTION_VOLUME_BGM", "OPTION_VOLUME_SE"}; static const uint32_t set[4] = {0x8120bcf7, 0x8120bd61, 0x8120bbd9, 0x8120bc41};
		  vk = strchr(vk, ','); if (vk) vk++; const uint32_t st = guest_call(c, 0x8107f001, 0, 0);
		  for (int i = 0; i < 3; i++) { uint32_t k = 0; for (uint32_t q = 0x81573000u; q < 0x81575000u && !k; q++) if (!strcmp((const char *)G(q), key[i])) k = q;
			  if (k) guest_call4(c, 0x81221129, st, k, 100 - (v[i] > 100 ? 100 : v[i]), 0);
			  fprintf(stderr, "vk3 volume: frame %llu: %s (0x%x) %u%%, stored %u\n", (unsigned long long)display_frames(), key[i], k, v[i], k ? guest_call(c, 0x81221061, st, k) : 0); }
		  for (int i = 0; i < 4; i++) guest_call(c, set[i], 0, 0); } }
	{ /* RECOMP_VK3_MENU_AS=<type>:<other> (test runs): the scripts' CallMenu of MENU_TYPE <type> opens <other> (its name's number in the table
	   * 0x815900ec: number, name) -- a menu that needs its scene, e.g. 1:3 with the event OP_CharaMake: the machine's making */
	  static int done; if (!done) { done = 1; const char *e = getenv("RECOMP_VK3_MENU_AS"); char *q; if (e && *e) { const uint32_t a = (uint32_t)strtoul(e, &q, 0), b = *q == ':' ? (uint32_t)strtoul(q + 1, NULL, 0) : a;
		  for (uint32_t i = 0; i < 0x80; i++) { const uint32_t t = 0x815900ecu + 8 * i; if (RD32(t + 4) > 0x81000000u && RD32(t) == a) { WR32(t, b); fprintf(stderr, "vk3 menu as: %s 0x%x -> 0x%x\n", (const char *)G(RD32(t + 4)), a, b); break; } } } } }
	{ /* RECOMP_VK3_TUTORIAL=<frame>:<id>,... (test runs): the game's tutorial <id> (its number among the program's TUTORIAL_ID_ names: 1 field signs, 3 the camp, 6 battle, 9 facilities, 12 groping, 13 chests, 14 disabled, 18 weather, 19 rifts, 20 critical moves, 47 / 48 the race book) */
	  static const char *tk; static int init; if (!init) { init = 1; tk = getenv("RECOMP_VK3_TUTORIAL"); }
	  if (tk && *tk) { char *q; const uint64_t at = strtoull(tk, &q, 10); if (display_frames() >= at) { const uint32_t id = *q == ':' ? (uint32_t)strtoul(q + 1, &q, 0) : 0, o = guest_call(c, 0x8103c921, 0, 0);
		  fprintf(stderr, "vk3 tutorial: frame %llu: asked %u\n", (unsigned long long)display_frames(), id); if (o) guest_call(c, 0x8121f56b, o, id); tk = *q == ',' ? q + 1 : NULL; } } }
	{ /* RECOMP_VK3_CALL_MENU=<frame>:<type> (test runs): at that frame open the game's menu of that MENU_TYPE_* number, the way
	   * its script call TaskMenuManager.CallMenu does (fn_81204e3c: fn_8121912a(fn_8103c8e4(), type, 1, 0x73); the names
	   * are the table at 0x815900ec, e.g. 0x33 FACILITY_GUILD_QUEST, 0x23 CAMP_QUEST_RECEIVE) */
	  /* (several: "<frame>:<type>,<frame>:<type>,..." in order) */
	  static long at = -2, type; static const char *next;
	  static int facility; static long ftype; static unsigned long long asked; static uint32_t asked_state;
	  if (at == -2) { next = getenv("RECOMP_VK3_CALL_MENU"); at = -1; }
	  if (at == -1 && next && *next) { char *q; at = strtol(next, &q, 0); type = *q == ':' ? strtol(q + 1, &q, 0) : 0; next = *q == ',' ? q + 1 : NULL; }
	  if (at == -1 && vk3_cm_req >= 0) { at = vk3_cm_req; type = vk3_cm_req_type; vk3_cm_req = -1; }   /* (the survey's) */
	  if (at >= 0 && display_frames() >= (uint64_t)at) {
		  at = -1; const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0);
		  fprintf(stderr, "vk3 call menu: frame %llu: type 0x%lx (manager 0x%x)\n", (unsigned long long)display_frames(), type, m);
		  facility = type >= 0x2b && type <= 0x5c; ftype = type;
		  if (m && facility) {   /* the script's menu.SetFacility(name) first (binding fn_812050ea: mgr+0x218 = the name's index
			   * in the 23 names at 0x81628934: 0 GUILD, 1 ITEM_SHOP, 2 HOSPITAL, 4 CHURCH, 9..11 the slum's guild / shop /
			   * hospital ...); without it the guild has no quests to give. RECOMP_VK3_FACILITY=<index> overrides. */
			  const char *e = getenv("RECOMP_VK3_FACILITY");
			  const long fi = e ? strtol(e, NULL, 0) : type == 0x2d ? 21 : type == 0x2f ? 22 : type <= 0x3c ? 0 : type <= 0x47 ? 1 : type <= 0x4c ? 2 : type <= 0x4f ? 4 : type == 0x50 ? 6 : type <= 0x53 ? 15 : type <= 0x55 ? 16 : type <= 0x59 ? 19 : type == 0x5a ? 20 : -1;
			  if (fi >= 0) { WR32(m + 0x218, (uint32_t)fi); fprintf(stderr, "vk3 call menu: facility %ld\n", fi); }
		  }
		  if (m) guest_call4(c, 0x8121912b, m, (uint32_t)type, 1, 0x73);
	  }
	  /* A facility menu (guild, shops, hospital, church: MENU_TYPE 0x2b..0x5c) talks to its script while open: the
	   * script's loop (Data/Script/Facility/GuildShop.nut MasterMenu, ItemShop.nut, Hospital.nut) answers a request
	   * 10..98 (the clerk's line) with 100 + (state - 10), and 2 (back) with 3. With no script the menu would wait
	   * forever, so here we answer the same way, 20 frames after the request (the clerk's line). The state is the
	   * running controller's (fn_81224142([mgr+0xa4])) virtual +0x48 get / +0x4c set (bindings fn_8121aa0c / fn_8121aa34). */
	  if (facility) {
		  const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0);
		  const uint32_t ctl = m ? guest_call(c, 0x81224143, RD32(m + 0xa4), 0) : 0;
		  const uint32_t vt = ctl >= 0x81000000u ? RD32(ctl) : 0;
		  const int32_t st = vt >= 0x81000000u ? (int32_t)guest_call(c, RD32(vt + 0x48), ctl, 0) : -1;
		  const unsigned long long f = (unsigned long long)display_frames();
		  static int32_t st_was = -9; if (st != st_was) { fprintf(stderr, "vk3 call menu: frame %llu: facility state %d\n", f, st); st_was = st; }
		  /* (what each facility's script answers, Data/Script/Facility: the church's never touches the state; the lots' and the
		   * parcels' take only 4 -> 5 (the lots also 11 -> 1); the walk points' 5 6 7 10 -> 2, 8 -> 11, 9 12 -> 1; the two
		   * receptions' states are names, tables 0x81565290 / 0x815654b4: each -> "null", Hell's High's order -> "State_End") */
		  if (ftype == 0x2d || ftype == 0x2f) {
			  /* (their states are names: the field [ctl +0x10] +0x24 / +0x14 indexes the names' table, 0x81565bd4 / 0x81565df8, set by
			   * name with virtual +0x44 (fn_81126274 / fn_81127614). The script's steps, 2026-12-22: another cast = ChangePane, null;
			   * no money = DispOff, ChangePane, DispOn, null; Hell's High's order / cancel = DispOff, End) */
			  static const int8_t ans2d[11][3] = { {-1}, {11, 0, -1}, {11, 0, -1}, {11, 0, -1}, {11, 0, -1}, {11, 0, -1}, {13, 12, 0}, {13, 12, 0}, {13, 12, 0}, {0, -1}, {0, -1} };
			  static const int8_t ans2f[6][4] = { {-1}, {6, 0, -1}, {6, 0, -1}, {8, 6, 7, 0}, {8, 9, -1}, {8, 9, -1} };
			  const uint32_t d = vt >= 0x81000000u ? RD32(ctl + 0x10) : 0, tab = ftype == 0x2d ? 0x81565bd4u : 0x81565df8u;
			  const int32_t s = d >= 0x81000000u && d < 0xe0000000u ? (int32_t)RD32(d + (ftype == 0x2d ? 0x24 : 0x14)) : -1;
			  /* (one answer every 5 frames: the pane changes in the controller's own turn, while the state is ChangePane) */
			  static int32_t seq, sk; static unsigned long long sat;
			  if (seq && f >= sat) { const int nk = ftype == 0x2d ? 3 : 4, a = sk >= nk ? -1 : ftype == 0x2d ? ans2d[seq][sk] : ans2f[seq][sk]; sk++; sat = f + 5;
				  if (a < 0) seq = 0;
				  else { fprintf(stderr, "vk3 call menu: frame %llu: %s -> %s (as its script)\n", f, (const char *)G(RD32(tab + 4 * (uint32_t)seq)), (const char *)G(RD32(tab + 4 * (uint32_t)a)));
					  guest_call(c, RD32(vt + 0x44), ctl, RD32(tab + 4 * (uint32_t)a)); } }
			  else if (!seq && s >= 1 && s <= (ftype == 0x2d ? 10 : 5)) { seq = s; sk = 0; sat = f + 20; }
		  } else {
		  int32_t own = -1;
		  if (ftype >= 0x4d && ftype <= 0x4f) own = -2;
		  else if (ftype == 0x54 || ftype == 0x55) own = st == 4 ? 5 : -2;
		  else if (ftype >= 0x56 && ftype <= 0x59) own = st == 4 ? 5 : st == 11 ? 1 : -2;
		  else if (ftype == 0x50) own = st == 5 || st == 6 || st == 7 || st == 10 ? 2 : st == 8 ? 11 : st == 9 || st == 12 ? 1 : -2;
		  if (own == -2) asked_state = 0;
		  else if (own >= 0 || (st >= 10 && st < 99) || st == 2) {
			  if (asked_state != (uint32_t)st) { asked_state = (uint32_t)st; asked = f; }
			  else if (f >= asked + 20) {
				  const uint32_t ans = own >= 0 ? (uint32_t)own : st == 2 ? 3u : (uint32_t)(100 + st - 10);
				  fprintf(stderr, "vk3 call menu: frame %llu: facility state %d -> %u (as its script)\n", f, st, ans);
				  guest_call(c, RD32(vt + 0x4c), ctl, ans); asked_state = 0;
			  }
		  } else asked_state = 0;
		  }
	  } }
	{ /* RECOMP_VK3_NODE_DIFF=1 (research, 2026-12-16): the menu manager's 116 views (fn_8100bbf6: mgr+0x3c [i]; open while
	   * their count mgr+0x5c [i] > 0, fn_8100bbfe / fn_8100bc1a) -- each open view's layers (view+0x80 [L]) and their nodes
	   * (layer+0x10c [n]): a node whose frame (+0x5c, -1 hidden) changes or that moves is printed, a node changing more
	   * than 8 times is noise and dropped; also the stack of open MENU_TYPE_* numbers when it changes. Finds each menu's
	   * cursor: the node(s) that follow a press of an arrow. */
	  static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_NODE_DIFF") != 0;
	  typedef struct { float x, y; int32_t fr; uint32_t sub; uint8_t noisy; } NodeSt;
	  static NodeSt (*st)[6][256]; static uint8_t was_open[0x74]; static uint32_t sig_was;
	  const uint32_t m = on ? guest_call(c, 0x8103c8e5, 0, 0) : 0;
	  if (m) {
		  if (!st) st = calloc(0x74, sizeof *st);
		  const unsigned long long f = (unsigned long long)display_frames();
		  const uint32_t sb = RD32(m + 0xb0), se = RD32(m + 0xb4), vs = RD32(m + 0x3c), cnt = RD32(m + 0x5c);
		  { uint32_t h = 1; for (uint32_t p = sb; sb >= 0x81000000u && p < se && se - sb < 0x100; p += 4) h = h * 131 + RD32(p);
		    if (h != sig_was) { sig_was = h; fprintf(stderr, "vk3 diff: frame %llu: menus", f); for (uint32_t p = sb; sb >= 0x81000000u && p < se && se - sb < 0x100; p += 4) fprintf(stderr, " 0x%x", RD32(p)); fprintf(stderr, "\n"); } }
		  for (uint32_t vi = 0; vs >= 0x81000000u && cnt >= 0x81000000u && vi < 0x74; vi++) {
			  const uint32_t v = RD32(vs + 4 * vi); const int open = (int32_t)RD32(cnt + 4 * vi) > 0 && v >= 0x81000000u;
			  if (open != was_open[vi]) fprintf(stderr, "vk3 diff: frame %llu: view %u (0x%x, vtable 0x%x) %s\n", f, vi, v, v >= 0x81000000u ? RD32(v) : 0, open ? "open" : "closed");
			  static uint8_t seen[0x74]; const int fresh = v >= 0x81000000u && !seen[vi]; if (fresh) seen[vi] = 1; was_open[vi] = (uint8_t)open;
			  if (v < 0x81000000u) continue;   /* (every view, open or not: a menu's cursor may sit in one not counted open) */
			  const uint32_t ls = RD32(v + 0x80);
			  for (int li = 0; ls >= 0x81000000u && ls < 0xe0000000u && li < 6; li++) {
				  const uint32_t lay = RD32(ls + 4 * li); if (lay < 0x81000000u || lay >= 0xe0000000u) break;
				  const uint32_t tab = RD32(lay + 0x10c); if (tab < 0x81000000u || tab >= 0xe0000000u) break;
				  for (int i = 0; i < 256; i++) {
					  const uint32_t n = RD32(tab + 4 * i); if (n < 0x81000000u || n >= 0xe0000000u || (RD32(n) >> 24) != 0x81) break;
					  NodeSt *s = &st[vi][li][i];
					  const int32_t fr = (int32_t)RD32(n + 0x5c); const float x = rdf(n + 0x18), y = rdf(n + 0x1c);
					  const uint32_t sp = RD32(n) == 0x81607e58u ? RD32(n + 0x7c) : 0;   /* (a picture node: its sprite's words +0x30..+0x58) */
					  uint32_t sub = 0; if (sp >= 0x81000000u && sp < 0xe0000000u) for (int k = 0x30; k < 0x5c; k += 4) sub = sub * 31 + RD32(sp + k);
					  if (fresh) { s->x = x; s->y = y; s->fr = fr; s->sub = sub; s->noisy = 0; continue; }
					  if (fr == s->fr && sub == s->sub && fabsf(x - s->x) < 0.5f && fabsf(y - s->y) < 0.5f) continue;
					  if (s->noisy < 255) s->noisy++;
					  if (s->noisy <= 8) { fprintf(stderr, "vk3 diff: frame %llu: view %u L%d node %d: frame %d %.0f,%.0f -> frame %d %.0f,%.0f", f, vi, li, i, s->fr, s->x, s->y, fr, x, y);
						  if (sub != s->sub) { fprintf(stderr, " sprite"); for (int k = 0x30; k < 0x5c; k += 4) fprintf(stderr, " %.1f", rdf(sp + k)); }
						  fprintf(stderr, "\n"); }
					  s->x = x; s->y = y; s->fr = fr; s->sub = sub;
				  }
			  }
		  }
	  } }
	{ /* RECOMP_VK3_CURSOR_PROBE=1 (research, 2026-12-16): each open view's list cursor -- the game's shared cursor class
	   * (vtable 0x81607cb0, fn_8100285c; 66 of the 116 views own one, at a view's own offset): its place (+0xb0/+0xb4, the
	   * selected row node's xy, set by the view's update), its hidden flag (its layout group 1, layer 0, node 0 +0x90, bit
	   * 0x8000000: fn_81003394), the list base's index (views whose +0x38 is the list key handler 0x8119d9f1: [[view+0xac]+0x14],
	   * count view+0xa8) and the view's layer-0 node at the cursor's place. Printed when any of it changes. */
	  static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_CURSOR_PROBE") != 0;
	  static uint32_t cur_of[0x74][4], last[0x74][4][8], sig_was; static uint8_t open_was[0x74], scanned[0x74];
	  const uint32_t m = on ? guest_call(c, 0x8103c8e5, 0, 0) : 0;
	  const uint32_t vs = m ? RD32(m + 0x3c) : 0, cnt = m ? RD32(m + 0x5c) : 0;
	  if (m) { const uint32_t sb = RD32(m + 0xb0), se = RD32(m + 0xb4); uint32_t h = 1; const int ok = sb >= 0x81000000u && se >= sb && se - sb < 0x100;
	    for (uint32_t p = sb; ok && p < se; p += 4) h = h * 131 + RD32(p);
	    if (h != sig_was) { sig_was = h; fprintf(stderr, "vk3 cursor: frame %llu: menus", (unsigned long long)display_frames()); for (uint32_t p = sb; ok && p < se; p += 4) fprintf(stderr, " 0x%x", RD32(p)); fprintf(stderr, "\n"); }
	    for (uint32_t vi = 0; vs >= 0x81000000u && cnt >= 0x81000000u && vi < 0x74; vi++) { const uint8_t op = (int32_t)RD32(cnt + 4 * vi) > 0; if (op != open_was[vi]) { open_was[vi] = op; fprintf(stderr, "vk3 cursor: frame %llu: view %u %s\n", (unsigned long long)display_frames(), vi, op ? "open" : "closed"); } } }
	  for (uint32_t vi = 0; vs >= 0x81000000u && cnt >= 0x81000000u && vi < 0x74; vi++) {
		  const uint32_t v = RD32(vs + 4 * vi); if (v < 0x81000000u || (int32_t)RD32(cnt + 4 * vi) <= 0) continue;
		  if (!scanned[vi]) { scanned[vi] = 1; int nc = 0; for (uint32_t k = 0x84; k < 0x1000 && nc < 4; k += 4) { const uint32_t o = RD32(v + k); if (o >= 0x81000000u && o < 0xe0000000u && !(o & 3) && RD32(o) == 0x81607cb0u) { cur_of[vi][nc++] = o; fprintf(stderr, "vk3 cursor: view %u (vtable 0x%x) owns cursor 0x%x at +0x%x\n", vi, RD32(v), o, k); } } }
		  const int list = RD32(RD32(v) + 0x38) == 0x8119d9f1u; const uint32_t ls = list ? RD32(v + 0xac) : 0;
		  const int32_t idx = ls >= 0x81000000u ? (int32_t)RD32(ls + 0x14) : -9, count = list ? (int32_t)RD32(v + 0xa8) : -9;
		  const int32_t lo = list ? (int32_t)RD32(v + 0xb4) : -9, hi = list ? (int32_t)RD32(v + 0xb8) : -9;
		  for (int ci = 0; ci < 4 && cur_of[vi][ci]; ci++) {
			  const uint32_t o = cur_of[vi][ci];
			  const float x = rdf(o + 0xb0), y = rdf(o + 0xb4);
			  if (!(fabsf(x) < 4096.f && fabsf(y) < 4096.f)) continue;
			  int anchor = -1; for (int L = 0; L < 6 && anchor < 0; L++) { const uint32_t la = RD32(v + 0x80), ly = la >= 0x81000000u ? RD32(la + 4 * L) : 0, t = ly >= 0x81000000u && ly < 0xe0000000u ? RD32(ly + 0x10c) : 0;   /* (layer L, node i: L*1000 + i) */
			    if (t < 0x81000000u || t >= 0xe0000000u) break;
			    for (int i = 0; i < 512; i++) { const uint32_t n = RD32(t + 4 * i); if (n < 0x81000000u || n >= 0xe0000000u || (RD32(n) >> 24) != 0x81) break; if (fabsf(rdf(n + 0x18) - x) < 0.5f && fabsf(rdf(n + 0x1c) - y) < 0.5f) { anchor = L * 1000 + i; break; } } }
			  const float x1 = rdf(o + 0xb8), y1 = rdf(o + 0xbc);   /* (the place of its layer 1: fn_81002a5e(o, 1)) */
			  const uint32_t now[8] = { (uint32_t)(int)x, (uint32_t)(int)y, (uint32_t)lo, (uint32_t)idx, (uint32_t)count, (uint32_t)anchor, (uint32_t)(int)x1, (uint32_t)(int)y1 };
			  if (memcmp(now, last[vi][ci], sizeof now)) { memcpy(last[vi][ci], now, sizeof now);
				  { static long dump_at = -2; if (dump_at == -2) { const char *e = getenv("RECOMP_VK3_CURSOR_DUMP"); dump_at = e ? atol(e) : -1; }   /* (research: its layers' words, groups 0 and 1) */
				    if (dump_at >= 0 && display_frames() >= (uint64_t)dump_at && RD32(o + 0x8c) > 1) { dump_at = -1;
					  for (int gi = 0; gi < 2; gi++) for (int li = 0; li < (int)RD32(o + 0x8c) && li < 12; li++) { const uint32_t L = RD32(RD32(o + 0x90) + 4 * gi) + 0x140 * (uint32_t)li, nt = RD32(L + 0x10c);
						  fprintf(stderr, "vk3 cdump: g%d l%d:", gi, li); for (int k = 0; k < 0x140; k += 4) fprintf(stderr, " %08x", RD32(L + k));
						  for (int ni = 0; ni < 4 && nt >= 0x81000000u; ni++) { const uint32_t n = RD32(nt + 4 * ni); if (n < 0x81000000u || n >= 0xe0000000u) break; fprintf(stderr, " | n%d", ni); for (int k = 0; k < 0xa0; k += 4) fprintf(stderr, " %08x", RD32(n + k)); }
						  fprintf(stderr, "\n"); } } }
				  fprintf(stderr, "vk3 cursor: frame %llu: view %u cursor %d at %.1f,%.1f (layer 1 %.1f,%.1f, %d layers) index %d of %d (+0xb4 %d +0xb8 %d) node %d\n", (unsigned long long)display_frames(), vi, ci, x, y, x1, y1, (int)RD32(o + 0x8c), idx, count, lo, hi, anchor); }
		  }
	  } }
	{ /* RECOMP_VK3_QUEST_INFO=<frame>:<kind>:<quest> (test runs): at that frame show the game's quest card for quest_<quest>,
	   * as its script calls do (the quest manager fn_8103c9d8(); the index is the quest's number - 1, fn_8120578c):
	   * kind 0 StartAcceptInfo (fn_8121c190(m, i, 0)), 1 StartAcceptInfoConfirm (fn_8121c190(m, i, 1)), 2 StartClearInfo
	   * (fn_8121c1a4(m, i)) */
	  static long at = -2, kind, q; if (at == -2) { const char *e = getenv("RECOMP_VK3_QUEST_INFO"); at = -1; if (e && *e) { char *p; at = strtol(e, &p, 0); kind = *p == ':' ? strtol(p + 1, &p, 0) : 0; q = *p == ':' ? strtol(p + 1, NULL, 0) : 2; } }
	  static int qwait; if (qwait) { const uint32_t m = guest_call(c, 0x8103c9d9, 0, 0);   /* (the script's wait, fn_8121c1b6, then its answer) */
		  if (m && guest_call(c, 0x8121c1b7, m, 0)) { qwait = 0; fprintf(stderr, "vk3 quest info: frame %llu: closed, answer %d\n", (unsigned long long)display_frames(), RD8(RD32(m + 0x50) + 0xbc)); } }
	  if (at >= 0 && display_frames() >= (uint64_t)at) {
		  qwait = 1; at = -1; const uint32_t m = guest_call(c, 0x8103c9d9, 0, 0);
		  fprintf(stderr, "vk3 quest info: frame %llu: kind %ld, quest_%04ld (manager 0x%x)\n", (unsigned long long)display_frames(), kind, q, m);
		  if (m) { if (kind == 2) guest_call(c, 0x8121c1a5, m, (uint32_t)(q - 1)); else guest_call4(c, 0x8121c191, m, (uint32_t)(q - 1), (uint32_t)kind, 0); }
	  } }
	{ /* RECOMP_VK3_BOOST_FILL=<frame>: from that frame the party's Boost gauge is full (test runs: the lit Boost medallion).
	   * The game's own (its script call BoostGaugeIsMax, fn_811ebbbc): the party's gauge fn_81080ecc() + 0x3b43c (+4 the
	   * gauge, +8 0 the party / 1 the enemy), full at the value in 0x816223ec (fn_8106073e) */
	  static long from = -2; if (from == -2) { const char *e = getenv("RECOMP_VK3_BOOST_FILL"); from = e && *e ? atol(e) : -1; }
	  if (from >= 0 && display_frames() >= (uint64_t)from) {
		  const uint32_t g = guest_call(c, 0x81080ecd, 0, 0), b = g ? g + 0x3b43cu : 0, mx = RD32(0x816223ecu);
		  if (b && RD32(b + 8) == 0 && (int)RD32(b + 4) < (int)mx) { WR32(b + 4, mx); fprintf(stderr, "vk3 boost: frame %llu: gauge filled (%u)\n", (unsigned long long)display_frames(), mx); }
	  } }
	{ /* RECOMP_VK3_GIVE=<frame>:<id>x<n>+<id>x<n>... (test runs, 2026-12-17): at that frame items are added the way the scripts'
	   * AddItem does (fn_811f2fdc: fn_81084a4c(fn_81080ecc() + 0x3d53c, id, n, 1)). Item ids: ItemDataTable (1350 Vial of Aid,
	   * 1356 Charge vial, 1361 Return vial...). For menus that need items (the item list, discarding: number and yes/no windows).
	   * (The money: int64 at game data +0xa5590, set in the save file by tools/vk3/save_edit.py --money.) */
	  static long at = -2; static char spec[2048];
	  if (at == -2) { const char *e = getenv("RECOMP_VK3_GIVE"); at = -1; if (e && strlen(e) < sizeof spec) { strcpy(spec, e); at = atol(spec); } }
	  if (at >= 0 && display_frames() >= (uint64_t)at) {
		  at = -1; char *q = strchr(spec, ':'); const uint32_t g = guest_call(c, 0x81080ecd, 0, 0);
		  while (q && (*q == ':' || *q == '+')) { char *e2; const long id = strtol(q + 1, &e2, 0); if (*e2 != 'x') break; const long n = strtol(e2 + 1, &q, 0);
			  const uint32_t r = g ? guest_call4(c, 0x81084a4d, g + 0x3d53cu, (uint32_t)id, (uint32_t)n, 1) : 0;
			  fprintf(stderr, "vk3 give: frame %llu: item %ld x%ld -> 0x%x\n", (unsigned long long)display_frames(), id, n, r); }
	  } }
	{ /* RECOMP_VK3_SAVE_DUMP=<frame>:<file>,<frame>:<file>... (test saves, 2026-12-21): at each frame the game data block
	   * (DAT_81626520, 0xc5db8 bytes: the layout of savedata00.dat, which the load fn_811c9b48 copies in whole) is written
	   * to the file -- a save made from memory, with what RECOMP_VK3_GIVE added; two dumps diffed find a field. */
	  static char spec[1024]; static int init; static long at[8]; static char *path[8]; static int n;
	  if (!init) { init = 1; const char *e = getenv("RECOMP_VK3_SAVE_DUMP");
		  if (e && strlen(e) < sizeof spec) { strcpy(spec, e); char *s = spec;
			  while (s && *s && n < 8) { char *col = strchr(s, ':'); if (!col) break; at[n] = atol(s); path[n] = col + 1;
				  char *cm = strchr(col + 1, ','); if (cm) *cm++ = 0; n++; s = cm; } } }
	  for (int k = 0; k < n; k++) if (at[k] >= 0 && display_frames() >= (uint64_t)at[k]) {
		  at[k] = -1; const uint32_t g = RD32(0x81626520); FILE *f = g ? fopen(path[k], "wb") : NULL;
		  if (f) { fwrite(G(g), 1, 0xc5db8, f); fclose(f); }
		  fprintf(stderr, "vk3 save dump: frame %llu: game data 0x%x -> %s%s\n", (unsigned long long)display_frames(), g, path[k], f ? "" : " (FAILED)"); }
	}
	static int strings_done;
	if (!strings_done) { strings_done = 1; vk3_apply_strings(); }
	vk3_keyicons();
	{ /* RECOMP_VK3_BAR_CYCLE=<frame>:<every>: from that frame, every <every> frames the open menu's bar is filled with the
	   * game's next help bar (0..87) -- all of them seen on one screen (test runs; the bar's own menu never asked for them) */
	  static long start = -2, every; if (start == -2) { const char *e = getenv("RECOMP_VK3_BAR_CYCLE"); start = -1; if (e && sscanf(e, "%ld:%ld", &start, &every) != 2) start = -1; if (every < 1) every = 1; }
	  const uint64_t f = display_frames();
	  if (start >= 0 && vk3_bar_menu && f >= (uint64_t)start) {
		  static long last = -1; const long k = (long)(f - (uint64_t)start) / every;
		  if (k != last && k < 88) { last = k; fprintf(stderr, "vk3 bar cycle: frame %llu: bar %ld\n", (unsigned long long)f, k); guest_call(c, 0x8118eebf, vk3_bar_menu, (uint32_t)k); }
	  } }
	{ /* RECOMP_VK3_MSG_SHOW=<frame>:<every>[:<rounds>]: from that frame, every <every> frames the game's system message window
	   * shows the next test text below (all of them <rounds> times, default 1: a device or a binding switched between rounds) (the way fn_8103bcf4 does: the window fn_8121b430(fn_8103c95c()) = +0x50, its place 480,272 in d0,
	   * then fn_811b2f90(window, text)) -- every in-text button icon seen at once, no window reached in play */
	  static long start = -2, every, rounds = 1; if (start == -2) { const char *e = getenv("RECOMP_VK3_MSG_SHOW"); start = -1; if (e && sscanf(e, "%ld:%ld:%ld", &start, &every, &rounds) < 2) start = -1; if (every < 1) every = 1; if (rounds < 1) rounds = 1; }
	  static const char *const texts[] = {   /* (one long text with every icon made the game fault two frames on: short ones) */
		"<FUKI_SYSTEM_WINDOW>\r\n<SPEED_IMME>\r\n      An error has occurred.\r\n      (<BUTTON_CIRCLE>:Close)",
		"<FUKI_SYSTEM_WINDOW>\r\n<SPEED_IMME>\r\n<BLACK>When you have allies you can\r\ntoggle the lead character by\r\npushing<BUTTON_SELECT>.</BLACK>",
		"<FUKI_SYSTEM_WINDOW>\r\n<SPEED_IMME>\r\n<BLACK>Move the character with <STICK_L>\r\nMove the camera with <STICK_R></BLACK>",
		"<FUKI_SYSTEM_WINDOW>\r\n<SPEED_IMME>\r\n<BLACK>Parry: <BUTTON_TRIANGLE>\r\nAuto-run: hold <BUTTON_SQUARE></BLACK>",
		"<FUKI_SYSTEM_WINDOW>\r\n<SPEED_IMME>\r\n<BLACK>Camera behind: <BUTTON_R>  Map: <BUTTON_L>\r\nRetire: hold <BUTTON_START></BLACK>",
		"<FUKI_SYSTEM_WINDOW>\r\n<SPEED_IMME>\r\n<BLACK>Choose: <BUTTON_DIRECTION>\r\n(<BUTTON_CROSS>:Cancel)</BLACK>",
	  };

	  const uint64_t f = display_frames();
	  if (start >= 0 && f >= (uint64_t)start) {
		  static long last = -1; const long k = (long)(f - (uint64_t)start) / every;
		  const long nt = (long)(sizeof texts / sizeof *texts);
		  if (k != last && k < nt * rounds) {
			  last = k;
			  extern uint32_t guest_alloc(uint32_t size, uint32_t align);
			  static uint32_t buf; if (!buf) buf = guest_alloc(1024, 16);
			  const uint32_t mgr = guest_call(c, 0x8103c95d, 0, 0), win = mgr ? RD32(mgr + 0x50) : 0;
			  fprintf(stderr, "vk3 msg show: frame %llu: text %ld, window %#x\n", (unsigned long long)f, k, win);
			  if (win) { Cpu t = *c; t.vfp.f[0] = 480.0f; t.vfp.f[1] = 272.0f; snprintf((char *)G(buf), 1024, "%s", texts[k % nt]); guest_call(&t, 0x811b2f91, win, buf); }
		  }
	  } }
	{ /* RECOMP_VK3_SIGN_AS=<node> (test runs): every sign of the field (Open, Talk, ...: fn_8104ca88, its kind -> node table at 0x814cc8b8,
	   * 17 words) is drawn with that node (1..7) of cons_field_sign.ana: all the plates seen at one door */
	  static int done; if (!done) { done = 1; const char *e = getenv("RECOMP_VK3_SIGN_AS"); if (e) for (uint32_t i = 0; i < 17; i++) WR32(0x814cc8b8u + 4 * i, (uint32_t)atoi(e)); } }
	{ /* RECOMP_VK3_VIEW_SHOW=<frame>:<view>:<function>:<k>[:<x>:<y>],... (test runs; view and function in hex): at that frame the menu
	   * manager is asked for the view (fn_8100bbfe) and, once it is loaded, its own show function (view, k, &(x, y)) is called -- the
	   * minigames' signs without playing them: 33:8119e83c:0 "Sexy Time!", 25:8116fb84:<0-4>:480:272 the kiss banner and "Mash!" */
	  static struct { long at; uint32_t view, fn; int k, st; float x, y; } vw[8]; static int nv = -1;
	  if (nv < 0) { nv = 0; const char *e = getenv("RECOMP_VK3_VIEW_SHOW");
		  while (e && nv < 8) { vw[nv].x = 480; vw[nv].y = 272; if (sscanf(e, "%ld:%x:%x:%d:%f:%f", &vw[nv].at, &vw[nv].view, &vw[nv].fn, &vw[nv].k, &vw[nv].x, &vw[nv].y) >= 4) nv++; e = strchr(e, ','); if (e) e++; } }
	  for (int i = 0; i < nv; i++) if (vw[i].st < 2 && display_frames() >= (uint64_t)vw[i].at) {
		  const uint32_t m = guest_call(c, 0x8103c8e5, 0, 0); if (!m) continue;
		  if (!vw[i].st) { vw[i].st = 1; guest_call(c, 0x8100bbff, m, vw[i].view); }
		  const uint32_t vs = RD32(m + 0x3c), v = vs >= 0x81000000u ? RD32(vs + 4 * vw[i].view) : 0;
		  if (v < 0x81000000u) continue;
		  const uint32_t la = RD32(v + 0x80), L0 = la >= 0x81000000u && la < 0xe0000000u ? RD32(la) : 0;
		  if (vw[i].st == 1 && display_frames() == (uint64_t)vw[i].at + 60) fprintf(stderr, "vk3 view show: still waiting: view %#x +4 %#x layers %#x %#x nodes %#x\n", v, RD32(v + 4), la, L0, L0 >= 0x81000000u && L0 < 0xe0000000u ? RD32(L0 + 0x10c) : 0);
		  if ((int32_t)RD32(v + 0x8c) > 0 ? RD32(v + 0x90) < 0x81000000u : L0 < 0x81000000u || L0 >= 0xe0000000u || RD32(L0 + 0x10c) < 0x81000000u) continue;   /* (+0x8c copies of the layers at +0x90, or one at +0x80) */
		  extern uint32_t guest_alloc(uint32_t size, uint32_t align);
		  const uint32_t pos = guest_alloc(16, 16); memcpy(G(pos), &vw[i].x, 4); memcpy(G(pos + 4), &vw[i].y, 4);
		  vw[i].st = 2; guest_call4(c, vw[i].fn | 1, v, (uint32_t)vw[i].k, pos, 0);
		  fprintf(stderr, "vk3 view show: frame %llu: view %#x %#x, %#x(%d)\n", (unsigned long long)display_frames(), vw[i].view, v, vw[i].fn, vw[i].k);
	  } }
	{ /* RECOMP_VK3_EVENT=<frame>:<event> (test runs): at that frame start the game's event "EventMain" <event> (e.g.
	   * EV_HellsHigh_Main, the Hell's High minigame), as the scripts' EventManager.LaunchNextEvent does (fn_811f1384: the
	   * table fn_8109eff8("EventMain"), the entry fn_8109f044, fn_8109f422, x = fn_8109f30c, fn_8108eb80, the manager
	   * fn_8103c868() (+0xed = 0), fn_81216f8a(manager, x, an empty std::string: 0x1c bytes, +0x14 size 0, +0x18 capacity 15)) */
	  static long at = -2; static char ev[64]; if (at == -2) { const char *e = getenv("RECOMP_VK3_EVENT"); at = -1; if (e && sscanf(e, "%ld:%63s", &at, ev) != 2) at = -1; }
	  if (at >= 0 && display_frames() >= (uint64_t)at) {
		  at = -1;
		  extern uint32_t guest_alloc(uint32_t size, uint32_t align);
		  const uint32_t str = guest_alloc(160, 16); memset(G(str), 0, 160);
		  snprintf((char *)G(str), 64, "EventMain"); snprintf((char *)G(str + 64), 64, "%s", ev);
		  const uint32_t tab = guest_call(c, 0x8109eff9, str, 0), ent = guest_call(c, 0x8109f045, tab, str + 64);
		  guest_call(c, 0x8109f423, tab, ent); const uint32_t x = guest_call(c, 0x8109f30d, tab, ent);
		  guest_call(c, 0x8108eb81, 0, 0); const uint32_t m = guest_call(c, 0x8103c869, 0, 0);
		  fprintf(stderr, "vk3 event: frame %llu: EventMain %#x, %s %#x -> %#x, manager %#x\n", (unsigned long long)display_frames(), tab, ev, ent, x, m);
		  if (m) { *(uint8_t *)G(m + 0xed) = 0; const uint32_t ss = str + 128; WR32(ss + 0x18, 15); guest_call4(c, 0x81216f8b, m, x, ss, 0); }
	  } }
	{ /* RECOMP_VK3_WIN=<frames>[:<more>] (test runs): a fight goes on for so many frames with the party's HP held at 30000, then every enemy is left with
	   * 1 HP for the party to finish, and <more> frames on (default 600) with none. The enemy party *0x816a7398 (its number first): 7
	   * records of 0x760 from +0x20; the player's fn_810979a6(fn_81080ecc() + 0x58, 0..6), there if fn_81097a92; HP = +0x60 of a record
	   * (as the scripts' BattleState.EnemyIsDead / PlayerIsDead read them) */
	  static long win = -2, more = 600; if (win == -2) { const char *e = getenv("RECOMP_VK3_WIN"); win = -1; if (e) sscanf(e, "%ld:%ld", &win, &more); }
	  if (win >= 0) {
		  static uint32_t was; static uint64_t from; static int step; static int32_t top[7];
		  const uint32_t e = RD32(0x816a7398); int alive = 0; const uint64_t f = display_frames();
		  if (e >= 0x81000000u) for (int i = 0; i < 7; i++) if (guest_call(c, 0x81061efd, e + 0x20 + 0x760 * i + 0x60, 0) && (int32_t)RD32(e + 0x80 + 0x760 * i) > 0) alive++;
		  if (alive && !was) { was = e; from = f; step = 0; memset(top, 0, sizeof top);
			  fprintf(stderr, "vk3 win: frame %llu: a fight, party %d, %d enemies, HP", (unsigned long long)f, (int)RD32(e), alive);
			  for (int i = 0; i < 7; i++) if (guest_call(c, 0x81061efd, e + 0x20 + 0x760 * i + 0x60, 0)) fprintf(stderr, " %d", (int)RD32(e + 0x80 + 0x760 * i));
			  fprintf(stderr, "\n"); }
		  if (!alive && was) { fprintf(stderr, "vk3 win: frame %llu: no enemy left, step %d, after %llu frames\n", (unsigned long long)f, step, (unsigned long long)(f - from)); was = 0; }
		  static uint64_t won; if (!alive && step) won = won ? won : f; else if (alive) won = 0;
		  if (won && (f - won) % 300 == 120) {   /* the bodies still to be searched (HoldupEvent.IsNoneAll, fn_811f278c: the list +200 of fn_8103c9ba(), objects of kind 5) */
			  const uint32_t l = RD32(guest_call(c, 0x8103c9bb, 0, 0) + 200), lv = RD32(l), n = guest_call(c, RD32(lv + 0x20), l, 0);
			  for (uint32_t i = 0; i < n && i < 64; i++) {
				  const uint32_t o = guest_call(c, RD32(lv + 0x18), l, i); if (guest_call(c, RD32(RD32(o) + 0xc), o, 0) != 5) continue;
				  const uint32_t ch = guest_call(c, 0x8120f259, guest_call(c, 0x8103c89d, 0, 0), RD32(o + 0x28)); float x[8] = {0};
				  if (ch) memcpy(x, G(ch + 0x20), 32);
				  fprintf(stderr, "vk3 win: frame %llu: a body left %#x, its character %d %#x, state %#x, at %.2f %.2f %.2f %.2f %.2f %.2f, what is on it %d %d", (unsigned long long)f, o, (int)RD32(o + 0x28), ch, ch ? RD32(ch + 0x7c) : 0, x[0], x[1], x[2], x[3], x[4], x[5], (int)RD32(o + 0x48), (int)RD32(o + RD32(o + 0x48) * 8 + 0x30));
				  fprintf(stderr, "\n"); } }
		  if (alive) {
			  const uint32_t pp = guest_call(c, 0x81080ecd, 0, 0) + 0x58;
			  for (int i = 0; i < 7; i++) if (guest_call(c, 0x81097a93, pp, i)) {
				  const uint32_t r = guest_call(c, 0x810979a7, pp, i); const int32_t hp = (int32_t)RD32(r + 0x60);
				  if (hp > 0) { if (!top[i]) top[i] = hp > 30000 ? hp : 30000; WR32(r + 0x60, top[i]); }
			  }
			  { static int tough = -1; if (tough < 0) tough = getenv("RECOMP_VK3_TOUGH") != 0;   /* (test runs: the enemies' HP held too, until <frames> are over: a fight long enough to try the controls in) */
			    if (tough && !step) for (int i = 0; i < 7; i++) if ((int32_t)RD32(e + 0x80 + 0x760 * i) > 0) WR32(e + 0x80 + 0x760 * i, 20000); }
			  const int go = f >= from + win + more ? 2 : f >= from + win ? 1 : 0;
			  if (go > step) { step = go; fprintf(stderr, "vk3 win: frame %llu: %d enemies left with %d HP\n", (unsigned long long)f, alive, go == 1);
				  for (int i = 0; i < 7; i++) if ((int32_t)RD32(e + 0x80 + 0x760 * i) > 0) WR32(e + 0x80 + 0x760 * i, go == 1); }
		  }
	  } }
	{ /* RECOMP_VK3_SKIP_TEST=<frame>:<event>: at that frame the running scene is made skippable to <event>, the way the
	   * scripts' EventManager.SetSkipNextEvent does (fn_811f1592: the manager fn_8121e880(fn_8103c93e()), the table
	   * fn_8109eff8("EventMain"), the entry fn_8109f044(table, event), then fn_81209c9a) -- a skip tested in a scene seen once */
	  static long at = -2; static char ev[64]; if (at == -2) { const char *e = getenv("RECOMP_VK3_SKIP_TEST"); at = -1; if (e && sscanf(e, "%ld:%63s", &at, ev) != 2) at = -1; }
	  if (at >= 0 && display_frames() >= (uint64_t)at) {
		  at = -1;
		  extern uint32_t guest_alloc(uint32_t size, uint32_t align);
		  const uint32_t str = guest_alloc(128, 16); snprintf((char *)G(str), 64, "EventMain"); snprintf((char *)G(str + 64), 64, "%s", ev);
		  const uint32_t x = guest_call(c, 0x8103c93f, 0, 0), mgr = x ? RD32(x + 0x3c) : 0;
		  const uint32_t tab = guest_call(c, 0x8109eff9, str, 0), ent = guest_call(c, 0x8109f045, tab, str + 64);
		  fprintf(stderr, "vk3 skip test: frame %llu: manager %#x, EventMain %#x, %s %#x\n", (unsigned long long)display_frames(), mgr, tab, ev, ent);
		  if (mgr) guest_call4(c, 0x81209c9b, mgr, tab, ent, 0);
	  } }
	const uint32_t r = c->r[0];
	if (!r) return;
	uint32_t mode = RD32(r + 0x84);
	if (!vk3_forced || mode != 0) vk3_game_mode = mode;   /* (a mode the game set since) */
	static int keep = -1;   /* at 60 and above the game's own mode stays, only the pacing goes (its rate is also the one the animations are written in: 30); RECOMP_VK3_KEEP_MODE=0: the engine's 60 mode */
	if (keep < 0) { const char *e = getenv("RECOMP_VK3_KEEP_MODE"); keep = !(e && *e == '0'); }
	if (display_frame_rate() >= 60 && !vk3_hold30) {
		if (mode != 0 && !keep) { WR32(r + 0x84, 0); vk3_forced = 1; }
		vk3_next_us = 0;
		WR32(r + 0x4a60, RD32(r + 0x4a60) & 0xffff0000u);   /* its own wait (until the second vblank after this count, the last frame's): over at once */
	} else {
		if (vk3_forced) { WR32(r + 0x84, vk3_game_mode); vk3_forced = 0; }
		const uint32_t hz = vk3_mode_hz(vk3_game_mode);
		/* a test run on the fixed clock with RECOMP_UNPACED (Nativ's throughput mode): the game's time follows the vblanks
		 * it waits, not the wall, so this wait on the wall would only slow the run down */
		static int unpaced = -1;
		if (unpaced < 0) { const char *u = getenv("RECOMP_UNPACED"), *k = getenv("RECOMP_CLOCK"); unpaced = u && *u && *u != '0' && k && !strcmp(k, "fixed"); }
		if (hz < 60 && unpaced) guest_clock_add_vblanks(60u / hz - 1u);   /* the rest of the frame's period, which the sleep below would have been (the game waits one vblank itself) */
		if (hz < 60 && !unpaced) {
			const uint64_t period = 1000000u / hz / (uint64_t)display_speed(), now = plat_now_us();   /* (fast-forward: the frame k times shorter) */
			if (vk3_next_us > now && vk3_next_us - now <= period) plat_sleep_ns((vk3_next_us - now) * 1000u);
			const uint64_t after = plat_now_us();
			/* the next frame one period after this one's slot; a frame later than a period starts the grid again */
			vk3_next_us = vk3_next_us && after < vk3_next_us + period ? vk3_next_us + period : after + period;
		}
	}
	static int trace = -1;   /* RECOMP_VK3_PACE_TRACE=n: a line every n frames (1: every frame), with the seconds since the first */
	if (trace < 0) { const char *e = getenv("RECOMP_VK3_PACE_TRACE"); trace = e && *e ? atoi(e) : 0; }
	if (trace > 0) {
		static unsigned n; static uint64_t start, t0; static unsigned f0;
		if (n++ % (unsigned)trace == 0) {
			const uint64_t t = plat_now_us();
			if (!start) start = t;
			fprintf(stderr, "vk3 pace: t %.3f s, frame %u, game mode %u, renderer mode %u, setting %d fps, %.1f frames/s\n", (t - start) / 1e6, n - 1,
			        vk3_game_mode, RD32(r + 0x84), display_frame_rate(), t0 > 0 && t > t0 ? (n - 1 - f0) * 1e6 / (double)(t - t0) : 0.0);
			t0 = t; f0 = n - 1;
		}
	}
}

/*
 * English letter spacing in the message windows (2026-12-11). The windows (fuki: speech bubbles, system windows) type
 * their text one character at a time (fn_811b5c0c): each character is its own text object, drawn by fn_811ade78, and
 * the next one starts where fn_8105a01e says this one ends. fn_8105a01e measures a text by the font (its glyphs' boxes,
 * fn_81293e0a) -- except a text of one character, which it gives the font's whole cell (the object's +0x34: a
 * full-width kana's width), and fn_811ade78 then centres a one-byte character in that cell. Right for Japanese, where
 * every character is full width; for English it left each letter in a kana-wide cell ("D o w n l o a d e d").
 *  - vk3_text_width, after fn_8105a01e's count of the text's characters (0x8105a044, bl 0x811ad92e; r0 = the count,
 *    r5 = the text object, its string at +8, or at *(+8) when +0x1c >= 16): one character that is a one-byte (ASCII)
 *    one counts as 2, so it is measured by the font like a longer text. Japanese characters keep the cell.
 *  - vk3_text_center, after fn_811ade78's strlen of the character (0x811aded2, blx strlen; r0 = its length): a length
 *    of 1 becomes 0, so the letter is not centred in the cell it no longer has.
 * RECOMP_VK3_SPACING=0: both off (the game's own spacing).
 */
static int vk3_spacing_on(void) {
	static int on = -1;
	if (on < 0) { const char *e = getenv("RECOMP_VK3_SPACING"); on = !(e && *e == '0') && !vk3_ja; }   /* (Japanese: the game's own) */
	return on;
}
void recomp_ihook_vk3_text_width(Cpu *c, int reg) {
	(void)reg;
	if (c->r[0] != 1 || !vk3_spacing_on()) return;
	const uint32_t obj = c->r[5];
	const uint32_t s = RD32(obj + 0x1c) >= 16 ? RD32(obj + 8) : obj + 8;
	const uint8_t ch = *(const uint8_t *)G(s);
	if (ch && ch < 0x80) c->r[0] = 2;
}
/* RECOMP_VK3_VOICE_LOG=1 (test runs): every voice line asked for and whether the game got its sound. fn_8120b7ce(kind, scene,
 * line from 0) starts a story voice (a text's <STORY_..._Vnnnn>, its number less one), 0x8120b89a is reached only with the sound in
 * hand; fn_8120b58a(voice, who) a character's own (<VOICE_...>, by its place in fn_810c16e8's names). */
static int vk3_voice_log(void) { static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_VOICE_LOG") != 0; return on; }
void recomp_hook_vk3_voice(Cpu *c) {
	if (vk3_voice_log()) fprintf(stderr, "vk3 voice: frame %llu: story asked %d %d %d\n", (unsigned long long)display_frames(), (int)c->r[0], (int)c->r[1], (int)c->r[2]);
}
void recomp_hook_vk3_voice_own(Cpu *c) {
	if (vk3_voice_log()) fprintf(stderr, "vk3 voice: frame %llu: own asked %d of %d\n", (unsigned long long)display_frames(), (int)c->r[0], (int)c->r[1]);
}
void recomp_ihook_vk3_voice_on(Cpu *c, int reg) {
	(void)reg;
	if (vk3_voice_log()) fprintf(stderr, "vk3 voice: frame %llu: story on, sound %#x\n", (unsigned long long)display_frames(), c->r[7]);
}
void recomp_ihook_vk3_text_center(Cpu *c, int reg) {
	(void)reg;
	if (c->r[0] == 1 && vk3_spacing_on()) c->r[0] = 0;
}

/*
 * PC controls (stage 3, 2026-12-15): VK3's own keyboard+mouse layer. The runtime (our patch 0007) hands it the keys,
 * the captured mouse buttons and the wheel each time the game reads its controls (game_kbm_input, on the game thread),
 * and it presses the Vita buttons the game expects -- by where the player is, the way a PC game's keys work:
 *  - in play (the player controller fn_81030f94 ran this frame or the last two: the field, a town, a battle): the mouse
 *    fights (left ○ attack, right △ strong / parry / guard / aim, middle the lock-on R, the wheel the next target), Space
 *    × dash, R □ Boost, E ○ talk/examine, F △, C □, Esc START (camp), Tab SELECT (tap: the next hero), 1-4 the command
 *    slot 1 (D-pad), F1-F4 slot 2 (L + D-pad), G auto-run (□ held), M the map (L + □), Shift walk (the stick halved);
 *  - anywhere else (menus, dialogues, the title): left click / Enter ○ confirm (Space and E too while a line of talk
 *    waits: vk3_talk_open) (START on the title's
 *    "PRESS START BUTTON"; Esc too, and Esc is START while a scene may be skipped), Esc / right click × back
 *    (Esc: both "back" here and "menu" in play, the user's choice 2026-12-16: nobody reaches for Backspace), F △ details, C □, Q / E the tabs (L / R), Tab SELECT, the arrows and W A S D the D-pad.
 * Every binding is a setting "vk3_bind_<name>": a key name ("Space", "Left Shift", "1"), "Mouse Left" / "Mouse Right" /
 * "Mouse Middle", "Wheel Up" / "Wheel Down", or "none". "vk3_lock_hold" 1: the lock-on only while its button is held.
 * "vk3_chant_hold" 1: a spell is cast when its slot key is let go (default 0: pressed again; ○ casts it either way).
 * "vk3_bind_slot_page" (none by default): a key that flips 1-4 between slot 1 and slot 2 (the PS Nova way).
 * Tab held: the party wheel, Q held: the 8 commands on a wheel (patch 0007 draws them). Still to come: the F10 page for
 * these keys, key prompts that follow them.
 * RECOMP_VK3_KBM_TRACE=1 logs the context changes and each press. Test runs: RECOMP_KBM_FORCE=1 (runtime) and
 * RECOMP_VK3_KEYS="frame-frame:name+name,..." (frames as display_frames counts them; _ for a space) press keys without a keyboard.
 */
static uint32_t vk3_event_mgr;   /* the event manager (fn_8121e880's): its +0x38 the scene-skip prompt while a skip is allowed */
/* fn_81209c9a / fn_81209cc4 (SetSkipNextEvent / SetSkipNextMap: the manager in r0 / r3) and fn_81209c78 (the skip state set
 * or cleared: the manager in r0) */
void recomp_hook_vk3_skip_event(Cpu *c) { vk3_event_mgr = c->r[0]; fprintf(stderr, "vk3 skip: frame %llu: the scene may be skipped (to the next event)\n", (unsigned long long)display_frames()); }
void recomp_hook_vk3_skip_map(Cpu *c) { vk3_event_mgr = c->r[3]; fprintf(stderr, "vk3 skip: frame %llu: the scene may be skipped (to the next map)\n", (unsigned long long)display_frames()); }
/* fn_811e2d26 (the title's input, each frame: the title at r0, its step at +0xc): step 5 is "PRESS START BUTTON", which
 * takes START (button 9) or a touch only -- not ○ (found 2026-12-15: a keyboard could not get past it) */
static uint64_t vk3_title_wait;   /* the last frame the title waited for START (+1; 0: never) */
/* the title's menu (NEW GAME / LOAD GAME / BATTLE SPEED; title +0xc == 6): its view, title +0x3c, is a list with the shared base (index
 * [[view+0xac]+0x14], +0xa8 the items, +0xc0 a save exists), and the game knows each item's touch area: fn_811a68c0 / 691a / 6964
 * (view, corner, corner; two floats each) -- the pointer uses those (vk3_list_tick, "view 203") */
void recomp_hook_vk3_title(Cpu *c) {
	{ static int on = -1; static uint32_t was = ~0u; if (on < 0) on = getenv("RECOMP_VK3_RATES") != 0; const uint32_t st = RD32(c->r[0] + 0xc), pic = RD32(c->r[0] + 0x60) << 8;   /* (test runs: when the title's steps and its pictures change) */
	  if (on && (st | pic) != was) { was = st | pic; fprintf(stderr, "vk3 rates: title: %.2f s, frame %llu: step %u, picture %u\n", plat_now_us() / 1e6, (unsigned long long)display_frames(), st, pic >> 8); } }
	const uint32_t o = c->r[0]; if (!o) return;
	if (RD32(o + 0xc) == 5) vk3_title_wait = display_frames() + 1;
	if (RD32(o + 0xc) != 6 || RD32(o + 0x14) != 6) return;
	const uint32_t v = RD32(o + 0x3c), sp = (c->r[13] - 0x200) & ~15u; const int sv = RD8(v + 0xc0) != 0, n = sv ? 3 : 2;   /* (sp: free stack under the game's) */
	if (v < 0x81000000u || (int32_t)RD32(v + 0xa8) != n) return;
	Cpu t = *c; t.r[13] = sp - 0x40; vk3_tmenu.n = 0;
	for (int i = 0; i < n; i++) { static const uint32_t fn[3] = { 0x811a68c1u, 0x811a691bu, 0x811a6965u };
		for (int k = 0; k < 4; k++) WR32(sp + 4 * (uint32_t)k, 0);
		guest_call4(&t, fn[i && !sv ? 2 : i], v, sp, sp + 8, 0);
		const float x0 = rdf(sp), y0 = rdf(sp + 4), x1 = rdf(sp + 8), y1 = rdf(sp + 12); if (!(x1 > x0 && y1 > y0)) return;
		vk3_tmenu.x[i] = (x0 + x1) / 2; vk3_tmenu.y[i] = (y0 + y1) / 2; vk3_tmenu.hw[i] = (x1 - x0) / 2; vk3_tmenu.hh[i] = (y1 - y0) / 2; }
	vk3_tmenu.n = n; vk3_tmenu.view = v; vk3_tmenu.cur = (int)RD32(RD32(v + 0xac) + 0x14); vk3_tmenu.at = display_frames();
}
void recomp_hook_vk3_skip_state(Cpu *c) { vk3_event_mgr = c->r[0]; if (!c->r[1]) fprintf(stderr, "vk3 skip: frame %llu: no skip\n", (unsigned long long)display_frames()); }
enum { VB_SELECT = 0x1, VB_START = 0x8, VB_UP = 0x10, VB_RIGHT = 0x20, VB_DOWN = 0x40, VB_LEFT = 0x80, VB_L = 0x100, VB_R = 0x200,
       VB_TRI = 0x1000, VB_CIR = 0x2000, VB_CRO = 0x4000, VB_SQU = 0x8000 };
typedef struct { const bool *keys; int nkeys; uint32_t mouse; int wheel; int captured; int blocked;
                 int pointer; int px, py; uint32_t pressed; } WindowKbmRaw;   /* runtime window.c (patches 0007, 0013: the menu pointer) */
enum { K_ATTACK, K_STRONG, K_LOCK, K_TGT_NEXT, K_TGT_PREV, K_DASH, K_BOOST, K_ACT, K_DETAIL, K_SQUARE, K_WALK, K_AUTORUN,
       K_MAP, K_MENU, K_HERO, K_CMDS, K_S1, K_S2, K_S3, K_S4, K_S5, K_S6, K_S7, K_S8,
       K_OK, K_BACK, K_TAB_L, K_TAB_R, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_PAGE, K_N };
static const struct { const char *name, *def; } vk3_kdefs[K_N] = {
	{"attack", "Mouse Left"}, {"strong", "Mouse Right"}, {"lock", "Mouse Middle"}, {"target_next", "Wheel Down"}, {"target_prev", "Wheel Up"},
	{"dash", "Space"}, {"boost", "R"}, {"action", "E"}, {"detail", "F"}, {"square", "C"}, {"walk", "Left Shift"}, {"autorun", "G"},
	{"map", "M"}, {"menu", "Escape"}, {"hero", "Tab"}, {"commands", "Q"},
	{"slot1", "1"}, {"slot2", "2"}, {"slot3", "3"}, {"slot4", "4"}, {"slot5", "F1"}, {"slot6", "F2"}, {"slot7", "F3"}, {"slot8", "F4"},   /* (the second set: F1-F4, the user's choice 2026-12-15 -- 1-4 again for the 4 the cross shows; was 5-8) */
	{"ok", "Return"}, {"back", "Escape"}, {"tab_left", "Q"}, {"tab_right", "E"},
	{"up", "Up"}, {"down", "Down"}, {"left", "Left"}, {"right", "Right"},
	{"slot_page", "none"},   /* the PS Nova way (the user's idea, 2026-12-15): 1-4 on the slot page this key flips (e.g. R, Boost then on G) */
};
enum { SRC_NONE, SRC_KEY, SRC_MOUSE, SRC_WHEEL };
static struct { int src, code; } vk3_kb[K_N];   /* code: a scancode, a mouse bit (1 2 4), the wheel's sign */
static volatile int vk3_kgen;                    /* the bindings' generation: game_kbm_reload bumps it (keyicons.c redraws) */
static volatile int vk3_kbm_dev;                 /* the last pressed: 0 a key, 1 a mouse button or the wheel */
static volatile uint64_t vk3_ctl_frame;          /* the last frame the player controller ran (in play) */
static volatile uint32_t vk3_ctl_who;            /* its character */
/* In play: the controller runs, or a blow has just landed. For the blow's stop (the character's +0x100, seconds) the game asks no controls
 * (fn_810280ce's caller), 3 frames of the console and 10 at 100 fps: taken for a menu, it let the target go at every blow that landed. */
static int vk3_in_play(uint64_t f) {
	if (f - vk3_ctl_frame <= 2) return 1;
	const uint32_t w = vk3_ctl_who; static uint64_t last;
	if (RD32(0x816a6360u) != 2 || w < 0x81000000u || vk3_menu_open || f - vk3_ctl_frame > 600) return 0;
	const float stop = rdf(w + 0x100); if (stop > 0.0f && stop < 5.0f) { last = f; return 1; }
	return f - last <= 3 && last > vk3_ctl_frame;   /* (the frames from the stop's end to the next look at the controls) */
}
static uint64_t vk3_run_req;   /* the auto-run key pressed: the frame */
static uint32_t vk3_char, vk3_data;              /* the hero in control (fn_81030f94's controller +8) and its data (its vtable's +0x20) */
uint32_t guest_call(Cpu *parent, uint32_t fn, uint32_t a0, uint32_t a1);
typedef struct { char label[64]; char sub[48]; char key[16]; float bar[2]; int dim; int hotkey; } OverlayWheelItem;   /* runtime overlay.h (patch 0007) */
int window_scancode(const char *name);
int window_wheel_open(const char *title, const OverlayWheelItem *items, int n, int hold_scancode);
int window_wheel_open2(const char *title, const OverlayWheelItem *items, int n, int hold_scancode, int layout);   /* layout 1: two rows (1-4 the top half, 5-8 the bottom half) */
int window_wheel_take(void);
static volatile int vk3_map_req; static volatile int vk3_hero_req, vk3_cmd_req;   /* a wheel asked for (game_kbm_input): the hook below opens it (it asks the game for the maxima) */
static int vk3_cmd_hold_sc;
/* A spell's chant (2026-12-15, mage-cast4): the slot starts it (state 0x25, then 0x26 while it goes on, the chant time at
 * the hero's +0xf0 in seconds); ○ lets it go at the stage reached -- fn_8101fa0c: -1 not yet (○ then does nothing and the
 * chant goes on), 0..2 the stages 1-3, about one second each, capped by the skill; × cancels. It never runs out. */
static volatile int vk3_hero_busy; /* reading a spell or letting it go (0x25..0x27): the game changes no hero then */ static volatile int vk3_chanting, vk3_chant_ready;   /* (set each frame by the hook below) */
static int vk3_hero_hold_sc;                     /* the key that holds it */
static int vk3_wheel_kind;                       /* the wheel up: 1 the commands, 2 the heroes */
/* The party (the game data's +0x58, the save's layout from its start: DAT_81626520 + 0x58): 7 entries of { kind 0..4,
 * index } at +0x39cb8 (a kind past 4 ends the list), the one in control at +0x39cf0. A member's record (fn_810979a6):
 * its name at +0x20, its data at +0x60 (what a hero's vtable +0x20 gives: HP +0, SP +4; the slots at +0xf8); the
 * maxima by fn_811ce976 / fn_811ce9ec (the game's GetHpMax; the SP twin, "PlayerSpMax"). Switching: SELECT steps to the
 * next member who can take control (fn_811dfe4e); the wheel's pick is reached by SELECT until +0x39cf0 is it. */
static uint32_t vk3_party(void) { const uint32_t g = RD32(0x81626520); return g ? g + 0x58 : 0; }
static int vk3_party_n(uint32_t p) { int n = 0; while (n < 7) { const int k = (int)RD32(p + 0x39cb8 + 8u * (uint32_t)n); if (k < 0 || k > 4) break; n++; } return n; }
static int window_scancode_n(int d) { char s[2] = {(char)('0' + d), 0}; return d >= 1 && d <= 9 ? window_scancode(s) : 0; }
static void vk3_bind_name(int k, char *out, size_t n) {   /* a binding as the player set it ("Q", "Tab", "Mouse Middle") */
	char key[48]; snprintf(key, sizeof key, "vk3_bind_%s", vk3_kdefs[k].name);
	settings_str(key, vk3_kdefs[k].def, out, n);
	if (!strcmp(out, "none")) out[0] = 0;
}
/* A member for the party wheel (wheels.c): the record (fn_810979a6) -- the name at +0x40, the data at +0x60 (HP, SP),
 * the classes at +0x6c / +0x70 / +0x74 (main, sub 1, sub 2; -1 none), a table of 40 entries of 16 bytes at +0x3c0, one
 * per class, its +0 the class level (the game's own: fn_81061fe4 gives data + 0x350 + class * 16, the save screen's
 * "%s - %s Lv.%d", fn_811c8dd0; 0 a class not opened), the two hands at +0x80 and +0xd4 (0x54 bytes each: the item's name, its ItemDataTable id at
 * +0x40; seen: "Wood Shield" 569, "Kukri" 0 -- the hero's two with no name). */
static void vk3_member(Cpu *c, uint32_t rec, Vk3Member *m) {
	const uint32_t d = rec + 0x60;
	memset(m, 0, sizeof *m); m->wcat = -1;
	memcpy(m->name, G(rec + 0x40), 32); m->name[32] = 0;
	m->hp = (int)RD32(d); m->sp = (int)RD32(d + 4);
	m->hpm = (int)guest_call(c, 0x811ce977, d, 0); m->spm = (int)guest_call(c, 0x811ce9ed, d, 0);
	for (int k = 0; k < 3; k++) {
		const int j = (int)RD32(rec + 0x6c + 4u * (uint32_t)k);
		m->job[k] = j > 0 && j <= 40 ? j : 0;
		if (m->job[k]) { const int lv = (int)RD32(rec + 0x3c0 + 16u * (uint32_t)(j - 1)); m->lv[k] = lv > 0 && lv < 1000 ? lv : 0; }
		snprintf(m->jobname[k], sizeof m->jobname[k], "%s", m->job[k] ? vk3_job_name(m->job[k]) : "");
	}
	for (int h = 1; h >= 0; h--) {   /* the weapon: the main hand (+0xd4; the game's party list shows it), else the other one -- not a shield */
		const uint32_t e = rec + 0x80 + 0x54u * (uint32_t)h; const int id = (int)RD32(e + 0x40), cat = vk3_item_cat(id);
		if (id < 0 || cat < 0 || cat == 10) continue;
		m->wcat = cat;   /* (its name: the record's copy -- the hero's is empty -- else the item table's) */
		const unsigned char *const sv = (const unsigned char *)G(e), *const tn = (const unsigned char *)vk3_item_name(id); int foreign = 0;   /* (a save begun in Japanese keeps the items' Japanese names: the table's then) */
		if (*tn && *tn < 0x80) for (int j = 0; j < 40 && sv[j]; j++) foreign |= sv[j] >= 0x80;
		if (foreign) snprintf(m->weapon, sizeof m->weapon, "%s", (const char *)tn); else if (*sv) { memcpy(m->weapon, G(e), 40); m->weapon[40] = 0; } else snprintf(m->weapon, sizeof m->weapon, "%s", vk3_item_name(id));
		break;
	}
	m->ko = m->hp <= 0;
	if (getenv("RECOMP_VK3_KBM_TRACE")) {
		fprintf(stderr, "vk3 member %s: %d \"%s\" Lv%d, %d \"%s\", %d \"%s\"\n", m->name, m->job[0], m->jobname[0], m->lv[0], m->job[1], m->jobname[1], m->job[2], m->jobname[2]);
		static int once; if (!once) { once = 1; for (int j = 1; j <= 41; j++) fprintf(stderr, "vk3 class %d: \"%s\"\n", j, vk3_job_name(j)); }
	}
}
static void vk3_open_hero_wheel(Cpu *c) {
	const uint32_t p = vk3_party(); if (!p) return;
	int n = vk3_party_n(p); const int cur = (int)RD32(p + 0x39cf0);
	if (n < 2) return;
	OverlayWheelItem it[7]; memset(it, 0, sizeof it);
	Vk3PartySnap *ps = &vk3_party_snap; memset(ps, 0, sizeof *ps);
	for (int i = 0; i < n; i++) {
		Vk3Member *m = &ps->m[i];
		const uint32_t rec = guest_call(c, 0x810979a7, p, (uint32_t)i);
		if (rec) vk3_member(c, rec, m); else { snprintf(m->name, sizeof m->name, "-"); m->ko = 1; m->wcat = -1; }
		m->cur = i == cur; if (vk3_hero_hold_sc >= 0) snprintf(m->key, sizeof m->key, "%d", i + 1); else m->key[0] = 0;   /* (a gamepad's wheel: no keys on it) */
		snprintf(it[i].label, sizeof it[i].label, "%s", m->name);
		snprintf(it[i].sub, sizeof it[i].sub, m->cur ? "HP %d/%d  (now)" : "HP %d/%d", m->hp, m->hpm);
		snprintf(it[i].key, sizeof it[i].key, "%d", i + 1);
		it[i].bar[0] = m->hpm > 0 ? (float)m->hp / (float)m->hpm : -1; it[i].bar[1] = m->spm > 0 ? (float)m->sp / (float)m->spm : -1;
		it[i].dim = m->ko; it[i].hotkey = window_scancode_n(i + 1);
	}
	ps->n = n; vk3_bind_name(K_HERO, ps->hold, sizeof ps->hold);
	{	/* RECOMP_VK3_PARTY_DEMO=n (test runs, the layout only): n members, the real ones then copies with made-up classes */
		const char *e = getenv("RECOMP_VK3_PARTY_DEMO"); const int dn = e ? atoi(e) : 0;
		static const char *const nm[5] = {"Veronica", "Paul", "Roger", "Kevin", "Galvani"};
		static const int jb[5][3] = {{4, 3, 0}, {19, 2, 5}, {12, 0, 0}, {10, 11, 0}, {18, 4, 3}}, wc[5] = {5, 1, 6, 2, 4};
		for (int i = n; i < dn && i < 7; i++) {
			Vk3Member *m = &ps->m[i]; *m = ps->m[i % n]; const int d = i - n;
			snprintf(m->name, sizeof m->name, "%s", nm[d % 5]); m->cur = 0; snprintf(m->key, sizeof m->key, "%d", i + 1);
			for (int k = 0; k < 3; k++) { m->job[k] = jb[d % 5][k]; m->lv[k] = m->job[k] ? 1 + 7 * (2 - k) + d : 0; snprintf(m->jobname[k], sizeof m->jobname[k], "%s", m->job[k] ? vk3_job_name(m->job[k]) : ""); }
			m->wcat = wc[d % 5]; snprintf(m->weapon, sizeof m->weapon, "%s", vk3_item_name(m->wcat == 5 ? 292 : m->wcat == 1 ? 93 : m->wcat == 6 ? 349 : m->wcat == 2 ? 149 : 245));
			m->hp = d == 1 ? 0 : m->hpm * (9 - d) / 10; m->sp = m->spm * (3 + d) / 8; m->ko = m->hp <= 0;
			it[i] = it[i % n]; snprintf(it[i].label, sizeof it[i].label, "%s", m->name); it[i].hotkey = window_scancode_n(i + 1);
		}
		if (dn > n && dn <= 7) ps->n = n = dn;
		if (getenv("RECOMP_VK3_PARTY_LONG")) {   /* (and the longest texts: weapons, classes, a hero's 16 letters) */
			static const int id[7] = {371, 60, 541, 539, 58, 173, 370};
			const int lj = 16;   /* "Hero of Legend" */
			for (int i = 0; i < n; i++) { Vk3Member *m = &ps->m[i]; snprintf(m->weapon, sizeof m->weapon, "%s", vk3_item_name(id[i]));
				if (i & 1) { snprintf(m->name, sizeof m->name, "%s", "Maximillian Wood"); for (int k = 0; k < 3; k++) { m->job[k] = lj; m->lv[k] = 99; snprintf(m->jobname[k], sizeof m->jobname[k], "%s", vk3_job_name(lj)); } } }
		}
	}
	if (window_wheel_open("Party", it, n, vk3_hero_hold_sc)) vk3_wheel_kind = 2;
}
static void vk3_open_cmd_wheel(Cpu *c);

/* The camera by the mouse itself (2026-12-22, the user: "disgusting", it went in steps): the runtime's stand-in made the mouse a right
 * stick, which has a top speed and goes on after the hand has stopped. fn_8100fac6 is the field camera's turn (yaw +0x2b0, height +0x2b4,
 * set by fn_8100f1fe(yaw, height, camera), which keeps the height in its range): here, before it reads the stick, the mouse's
 * counts are added as an angle. The stick's own way (a controller, the camera keys) is untouched, and where the stick does not
 * turn this camera (a scene, an enemy's camera: +0x2e8 == 2, fn_811ce372) the motion is left to the stand-in as before.
 * Speed: the F10 menu's mouse sensitivity; the game's own reverse options and the F10 menu's both hold. */
int window_mouse_delta(float *dx, float *dy); float window_mouse_sens(void); int window_mouse_invert(void); int window_raw_look(void);
/* The camera's two settings (F10, Controls; the user's wish 2026-12-22): how far it stands (the wheel in play, "vk3_cam_zoom", x the game's
 * own distance), and "vk3_cam_free": its height past the game's limits (+0x2bc .. +0x2c0: 0 .. 61 degrees), so that it looks up too. */
#define VK3_ZOOM_MIN 0.6f
#define VK3_ZOOM_MAX 2.5f
static volatile uint64_t vk3_cam_at; static volatile int vk3_cam_lock; static volatile float vk3_zoom_to; static float vk3_zoom_now; static uint64_t vk3_zoom_save;
double settings_float(const char *key, double def); void settings_set_float(const char *key, double v); int settings_save(void);
static float vk3_zoom_get(void);
/* a camera's own number, and ours over it: whatever the game writes there anew (another camera, another place) is its own number again */
static void vk3_cam_own(uint32_t at, float *own, float *put, float want_mul, float add_to, int widen) {
	const float now = rdf(at); if (now != *put || !(*own == *own)) *own = now;
	const float v = widen < 0 ? (*own > add_to ? add_to : *own) : widen > 0 ? (*own < add_to ? add_to : *own) : *own * want_mul;
	*put = v; if (v != now) memcpy(G(at), &v, 4);
}
static void vk3_cam_limits(uint32_t cam) {
	static uint32_t was; static float own[5], put[5]; if (cam != was) { was = cam; for (int i = 0; i < 5; i++) put[i] = own[i] = NAN; }
	const int on = settings_int("vk3_cam_free", 0);
	vk3_cam_own(cam + 0x2bc, &own[0], &put[0], 1, -0.55f, on ? -1 : 0);
	vk3_cam_own(cam + 0x2c0, &own[1], &put[1], 1, 1.4f, on ? 1 : 0);
	/* the distances (+0x320 field, +0x324 near / fight, +0x328 a fight's start): the game itself glides to them (fn_81010384, fn_81010702) */
	const float to = vk3_zoom_to > 0 ? vk3_zoom_to : vk3_zoom_get(); if (!(vk3_zoom_now > 0)) vk3_zoom_now = to;
	vk3_zoom_now += (to - vk3_zoom_now) * 0.3f; if (fabsf(to - vk3_zoom_now) < 0.004f) vk3_zoom_now = to;
	for (int i = 0; i < 3; i++) vk3_cam_own(cam + 0x320 + 4u * (uint32_t)i, &own[2 + i], &put[2 + i], vk3_zoom_now, 0, 0);
}
static float vk3_zoom_get(void) { const float z = (float)settings_float("vk3_cam_zoom", 1.0); return z < VK3_ZOOM_MIN ? VK3_ZOOM_MIN : z > VK3_ZOOM_MAX ? VK3_ZOOM_MAX : z; }
static void vk3_zoom_wheel(int notches, uint64_t f) {
	float z = (vk3_zoom_to > 0 ? vk3_zoom_to : vk3_zoom_get()) * powf(0.9f, (float)notches); z = z < VK3_ZOOM_MIN ? VK3_ZOOM_MIN : z > VK3_ZOOM_MAX ? VK3_ZOOM_MAX : z;
	if (fabsf(z - 1.0f) < 0.04f) z = 1.0f;
	vk3_zoom_to = z; vk3_zoom_save = f + 45;
	if (vk3_trace()) fprintf(stderr, "vk3 cam: frame %llu: zoom %.2f\n", (unsigned long long)f, z);
}
static void vk3_zoom_tick(uint64_t f) { if (vk3_zoom_save && f >= vk3_zoom_save) { vk3_zoom_save = 0; settings_set_float("vk3_cam_zoom", vk3_zoom_to); settings_save(); vk3_zoom_to = 0; } }   /* (kept once the wheel rests) */
void recomp_hook_vk3_camera(Cpu *c) {
	static uint64_t last; const uint64_t f = display_frames(); const uint32_t cam = c->r[0];
	vk3_cam_at = f; vk3_cam_hx = rdf(cam + 0x290); vk3_cam_hz = rdf(cam + 0x298); vk3_cam_lock = RD32(cam + 0x2e8) == 2; vk3_cam_limits(cam);
	if (vk3_trace() && f % 10 == 0) fprintf(stderr, "vk3 pos: frame %llu: %.2f %.2f %.2f, eye %.2f %.2f %.2f, dist %.2f, fight %d, lock %d, target 0x%x\n", (unsigned long long)f, rdf(cam + 0x290), rdf(cam + 0x294), rdf(cam + 0x298), rdf(cam + 0x280), rdf(cam + 0x284), rdf(cam + 0x288), rdf(cam + 0x320), (int)RD32(0x816a6360u), vk3_cam_lock, RD32(cam + 0x2dc));
	if (vk3_trace()) { static float yw, ew; const float y = rdf(cam + 0x2b0), e = rdf(cam + 0x2b4); if (y != yw || e != ew) fprintf(stderr, "vk3 cam: frame %llu: at %.4f %.4f\n", (unsigned long long)f, y, e); yw = y; ew = e; }
	if (!window_raw_look() || !guest_call(c, 0x8100f1c5, 0, 0) || RD32(cam + 0x2e8) == 2 || guest_call(c, 0x811ce373, 0, 0)) return;
	float dx = 0, dy = 0; const int on = window_mouse_delta(&dx, &dy), stale = f - last > 6; last = f;
	if (!on || stale || (dx == 0 && dy == 0)) return;   /* (stale: what gathered while a menu or a scene was up) */
	const uint32_t g = guest_call(c, 0x81080ecd, 0, 0); const float k = window_mouse_sens() * 0.0015f;
	float yaw = -dx * k, up = dy * k * (window_mouse_invert() ? -1.0f : 1.0f);   /* (+0x2b4 is the camera's height: the mouse up looks up, so the camera goes down -- it was the other way, the user 2026-12-22) */
	if (RD32(g + 0xa82f0) == 1) yaw = -yaw;
	if (RD32(g + 0xa82ec) == 1) up = -up;
	*(uint8_t *)G(cam + 0x2f8) = 0;   /* (the game's own turn behind the hero ends, as with the stick) */
	const uint32_t z = 0; memcpy(G(cam + 0x318), &z, 4); memcpy(G(cam + 0x31c), &z, 4);
	const float y0 = rdf(cam + 0x2b0), e0 = rdf(cam + 0x2b4);
	Cpu t = *c; t.vfp.f[0] = y0 + yaw; t.vfp.f[1] = e0 + up; guest_call(&t, 0x8100f1ff, cam, 0);
	if (vk3_trace()) fprintf(stderr, "vk3 cam: frame %llu: mouse %.1f,%.1f: yaw %.4f -> %.4f, height %.4f -> %.4f\n", (unsigned long long)f, dx, dy, y0, rdf(cam + 0x2b0), e0, rdf(cam + 0x2b4));
}
/* The party wheel's pick goes straight to that hero, as a touch on the member's plate does: fn_811dfefa(1), once a frame in play, takes the
 * place touched from [[fn_8103c902()+0x38]+0x28] (-1: none), with the game's own checks (alive, may take control, the hero's state). SELECT
 * only steps to the next one: the pick walked 1 -> 2 -> 3 (the user, 2026-12-22). Offered for half a second (a blow has to end), never kept
 * past a spell. */
static volatile int vk3_hero_pick = -1; static volatile uint64_t vk3_hero_pick_until;
static void vk3_hero_ask(int place, uint64_t f) { if (place < 0 || place > 6 || vk3_hero_busy) return; vk3_hero_pick_until = f + 15; vk3_hero_pick = place; }
void recomp_hook_vk3_hero_pick(Cpu *c) {
	static uint32_t at; static int32_t put, old;
	if (!(c->r[0] & 0xffu) || (vk3_hero_pick < 0 && !at)) return;
	const uint32_t p = guest_call(c, 0x8103c903, 0, 0), o = p ? RD32(p + 0x38) : 0, pa = vk3_party(); if (!o) { at = 0; return; }
	if (at) { if (at == o + 0x28 && (int32_t)RD32(at) == put) memcpy(G(at), &old, 4); at = 0; }   /* (ours for one look only) */
	if (vk3_hero_pick < 0) return;
	const int now = pa ? (int)RD32(pa + 0x39cf0) : -1;
	if (vk3_hero_busy || now == vk3_hero_pick || display_frames() > vk3_hero_pick_until) {
		if (vk3_trace()) fprintf(stderr, "vk3 hero: frame %llu: pick %d, in control %d%s\n", (unsigned long long)display_frames(), vk3_hero_pick, now, vk3_hero_busy ? ", a spell" : "");
		vk3_hero_pick = -1; return; }
	at = o + 0x28; old = (int32_t)RD32(at); put = vk3_hero_pick; memcpy(G(at), &put, 4);
}
void recomp_hook_vk3_player_ctl(Cpu *c) {
	vk3_ctl_frame = display_frames(); vk3_ctl_who = RD32(c->r[0] + 8);
	vk3_art_load();   /* (once: the wheels' art and font from the dump) */
	if (vk3_hero_req) { vk3_hero_req = 0; vk3_open_hero_wheel(c); }
	/* the map (fn_8121206c): the game takes L + □ for it only with "Touch Input" off in its options, else a touch on the small map -- so M did
	 * nothing (the user, 2026-12-22). The same two calls, whatever the option: open fn_81044a84, close fn_81044aac */
	if (vk3_map_req == 2) {   /* a gamepad's L + □: with "Touch Input" off the game opens the map by itself */
		const uint32_t o = !strcmp((const char *)G(0x81591c38u), "OPTION_TOUCH_INVALID") ? 0x81591c38u : 0x81591c50u;
		if (strcmp((const char *)G(o), "OPTION_TOUCH_INVALID") || guest_call(c, 0x81221061, guest_call(c, 0x8107f001, 0, 0), o)) vk3_map_req = 0;
	}
	if (vk3_map_req) { vk3_map_req = 0; const uint32_t p = guest_call(c, 0x8103c903, 0, 0);
		if (p && guest_call(c, 0x81211e1b, p, 8)) { const uint32_t o = RD32(p + 0x5c), st = RD32(o + 0xac); guest_call(c, st > 2 && st < 6 ? 0x81044aad : 0x81044a85, o, 0);
			if (vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: map, state %u\n", (unsigned long long)display_frames(), st); }
		else if (vk3_trace()) fprintf(stderr, "vk3 kbm: map: none here\n"); }
	if (vk3_cmd_req) { vk3_cmd_req = 0; vk3_open_cmd_wheel(c); }
	const uint32_t ctl = c->r[0], ch = ctl ? RD32(ctl + 8) : 0;
	if (ch && ch != vk3_char) {   /* a new hero in control: its data, by the game's own getter */
		const uint32_t vt = RD32(ch), fn = vt ? RD32(vt + 0x20) : 0;
		vk3_data = fn ? guest_call(c, fn, ch, 0) : 0; vk3_char = ch;
		if (vk3_trace()) { const uint32_t pa = vk3_party(); fprintf(stderr, "vk3 hero: frame %llu: place %d takes control\n", (unsigned long long)display_frames(), pa ? (int)RD32(pa + 0x39cf0) : -1); }
		if (getenv("RECOMP_VK3_KBM_TRACE")) fprintf(stderr, "vk3 kbm: hero %#x, data %#x\n", ch, vk3_data);
	}
	/* the auto-run: the game counts the seconds its button is held at +0x254 and runs once they reach AutoRunStartSecond (1.0;
	 * fn_81028410's end, fn_8101abb8), for as long as they stay there; whether it may (the tutorial seen, no fight) is its own test
	 * the same frame. The key fills the count, or empties it while the hero runs (held for 25 frames, 0.83 s, it never got there
	 * at normal speed: the user, 2026-12-22) */
	if (ch && vk3_run_req) { if (display_frames() - vk3_run_req <= 4) { const float z = 0, full = 1000; const int on = rdf(ch + 0x254) < 1; memcpy(G(ch + 0x254), on ? &full : &z, 4);
		if (vk3_trace()) fprintf(stderr, "vk3 autorun: frame %llu: %s\n", (unsigned long long)display_frames(), on ? "on" : "off"); } vk3_run_req = 0; }
	/* RECOMP_VK3_STATE_TRACE=1: the hero's state (+0x7c), sub-state (+0x80) and chant time (+0xf0) at each change, and
	 * every 5 frames while chanting (sub-state 0x25 / 0x26) -- research (the chant stages, 2026-12-15) */
	if (ch) {
		const uint32_t s = RD32(ch + 0x7c);
		vk3_chanting = s == 0x25 || s == 0x26; vk3_chant_ready = 0; vk3_hero_busy = s >= 0x25 && s <= 0x27;
		if (vk3_chanting) { const int skill = (int)guest_call(c, RD32(RD32(ch) + 0x2c), ch, 0); vk3_chant_ready = skill > 0 && skill < 0x21f && (int)guest_call(c, 0x8101fa0d, ch, (uint32_t)skill) >= 0; }
	}
	static int st = -1; if (st < 0) { const char *e = getenv("RECOMP_VK3_STATE_TRACE"); st = e && *e == '1'; }
	if (st && ch) {
		static uint32_t ls = ~0u, lsub = ~0u;
		const uint32_t s = RD32(ch + 0x7c), sub = RD32(ch + 0x80);
		const int chant = sub == 0x25 || sub == 0x26 || s == 0x25 || s == 0x26;
		{ static float lr; const float ar = rdf(ch + 0x254); if (ar != lr) { fprintf(stderr, "vk3 autorun: frame %llu held %.3f s, state %#x\n", (unsigned long long)display_frames(), ar, s); lr = ar; } }   /* (the auto-run's hold time, AutoRunStartSecond) */
		if (s != ls || sub != lsub || (chant && display_frames() % 5 == 0)) {
			int skill = -1, stage = -9;   /* while chanting: the skill (vtable +0x2c) and the stage fn_8101fa0c gives now (-1: not yet) */
			if (chant) { const uint32_t vt = RD32(ch); skill = (int)guest_call(c, RD32(vt + 0x2c), ch, 0); if (skill > 0 && skill < 0x21f) stage = (int)guest_call(c, 0x8101fa0d, ch, (uint32_t)skill); }
			fprintf(stderr, "vk3 state: frame %llu state %#x sub %#x chant %.3f charge %.3f skill %d stage %d\n", (unsigned long long)display_frames(), s, sub, rdf(ch + 0xf0), rdf(ch + 0xf4), skill, stage);
		}
		ls = s; lsub = sub;
	}
}

/* The command slots: the hero's data +0xf8, 2 sets (slot 1: the D-pad, slot 2: L + the D-pad) of 4 entries of 12 bytes,
 * { type, id, - }: type 0 a skill (id: SkillParamTable's row), 1 an item, 2 an order (id: the order table's, see
 * vk3_order_rec: 0 Attack!, 1 Defend!, 2-7 the others), 3 Taunt, 4 Crouch, -1 empty (seen in the saves: the save's hero
 * record holds the same table at +0x1b0). The entries go up, down, left, right: the game's own names for them (its
 * order table, 2026-12-16) put a new hero's slot 1 as Taunt, Crouch, Defend!, Attack!, and the game's cross shows
 * Defend! left, Attack! right. */
static const int vk3_dir_entry[4] = {0, 3, 1, 2};   /* our order (up, right, down, left: 1 2 3 4 clockwise) -> the entry */
static const char *vk3_skill_name(int id) {   /* SkillParamTable (DAT_816436d0: +8 rows of 0x38, +0xc count), field 7 the name */
	const uint32_t t = RD32(0x816436d0);
	if (!t || id <= 0 || id >= (int)RD32(t + 0xc)) return NULL;
	const uint32_t h = RD32(RD32(t + 8) + (uint32_t)id * 0x38), r = h ? RD32(h + 4) : 0;
	return r ? (const char *)G(r + RD32(r + 8 + 4 * 7)) : NULL;
}
/* A skill's row in SkillParamTable (a PAPA record: the field words at +8, a number as it is, a string at the record's
 * start + its word). The fields (2026-12-15, the table's 544 rows): 2 the icon ("ICON_ID_501".."507": buff, debuff,
 * recovery, technique, magic, passive, special), 7 the name, 8 and 9 the description, 10 what it needs ("[Required
 * equipment: ...]"), 13 the target in words, 16 the SP cost, 19 a spell (chanted), 20 its chant stages, 32 the target
 * (1 self, 2 one ally, 3 one enemy, 4 all allies, 5 all enemies; 0 other). */
static uint32_t vk3_skill_rec(int id) {
	const uint32_t t = RD32(0x816436d0);
	if (!t || id <= 0 || id >= (int)RD32(t + 0xc)) return 0;
	const uint32_t h = RD32(RD32(t + 8) + (uint32_t)id * 0x38);
	return h ? RD32(h + 4) : 0;
}
static int vk3_rec_int(uint32_t r, int f) { return (int)RD32(r + 8 + 4u * (uint32_t)f); }
static const char *vk3_rec_str(uint32_t r, int f) { const uint32_t o = RD32(r + 8 + 4u * (uint32_t)f); return o && o < RD32(r) ? (const char *)G(r + o) : ""; }
/* A class's name, as the game holds it (the save screen's "%s - %s Lv.%d", fn_811c8dd0: fn_8106a07c(class) = the class
 * table (DAT_8163e218) + 0x2b0 + class * 0x544, its name at +0x143; classes 0..0x46) */
const char *vk3_job_name(int job) {
	const uint32_t b = RD32(0x8163e218);
	if (!b || job <= 0 || job > 0x46) return "";
	const char *s = (const char *)G(b + 0x2b0 + (uint32_t)job * 0x544 + 0x143);
	return memchr(s, 0, 64) ? s : "";
}
/* An order's skill row, the game's own way (the HUD cross's labels, fn_8104bcbe): the order table at 0x814fafec (24 bytes
 * an entry, +0 the order's id, +8 its skill's key "SKILL_ID_578".., ended by id -1; fn_810b8ac2), then the row of
 * SkillParamTable whose field 1 is that key (fn_810a03fe). The row has the order's name (7), description (8, 9) and icon. */
static int vk3_text_worth(const char *s);
static uint32_t vk3_order_rec(int id) {
	if (id < 0 || id > 15 || (int)RD32(0x814fafecu + 24u * (uint32_t)id) != id) return 0;
	const uint32_t kp = RD32(0x814fafecu + 24u * (uint32_t)id + 8); if (!kp) return 0;
	const char *key = (const char *)G(kp);
	const uint32_t t = RD32(0x816436d0); if (!t) return 0;
	const int n = (int)RD32(t + 0xc);
	for (int i = 0; i < n && i < 4096; i++) {
		const uint32_t h = RD32(RD32(t + 8) + (uint32_t)i * 0x38), r = h ? RD32(h + 4) : 0;
		if (r && !strcmp(vk3_rec_str(r, 1), key)) return r;
	}
	return 0;
}
static void vk3_rec_desc(uint32_t r, char *o, size_t n) {   /* fields 8 and 9, the tag lines left out */
	const char *d1 = vk3_rec_str(r, 8), *d2 = vk3_rec_str(r, 9);
	snprintf(o, n, "%s%s%s", vk3_text_worth(d1) ? d1 : "", vk3_text_worth(d1) && vk3_text_worth(d2) ? " " : "", vk3_text_worth(d2) ? d2 : "");
}
static int vk3_text_worth(const char *s) { return s[0] && strcmp(s, "-") && s[0] != '[' && (unsigned char)s[0] != 0xe3; }   /* not "-", not a "[...]" / "【...】" tag line */
static void vk3_fill_cmd(int k, Vk3Cmd *cm) {
	memset(cm, 0, sizeof *cm); cm->icon = -1; cm->target = -1;
	if (!vk3_data) return;
	const uint32_t e = vk3_data + 0xf8 + (uint32_t)(k / 4) * 0x30 + (uint32_t)vk3_dir_entry[k & 3] * 0xc;
	const int type = (int)RD32(e), id = (int)RD32(e + 4);
	cm->id = id;
	switch (type) {
	case 0: {
		cm->kind = VK3C_SKILL; const uint32_t r = vk3_skill_rec(id);
		if (!r) { snprintf(cm->name, sizeof cm->name, "%s %d", vk3_ui("cmd.kind.skill"), id);   /* (a row the table lacks: never seen) */ break; }
		snprintf(cm->name, sizeof cm->name, "%s", vk3_rec_str(r, 7));
		const char *ic = vk3_rec_str(r, 2); cm->icon = !strncmp(ic, "ICON_ID_50", 10) && ic[10] >= '1' && ic[10] <= '7' ? ic[10] - '1' : -1;
		vk3_rec_desc(r, cm->desc, sizeof cm->desc);
		const char *rq = vk3_rec_str(r, 10);
		if (strstr(rq, "\xe5\xbf\x85\xe9\xa0\x88") || strstr(rq, "quip")) snprintf(cm->req, sizeof cm->req, "%s", rq);   /* ("必須": required) */
		cm->sp = vk3_rec_int(r, 16); cm->spell = vk3_rec_int(r, 19) == 1; cm->stages = vk3_rec_int(r, 20);
		const int tg = vk3_rec_int(r, 32); cm->target = tg >= 1 && tg <= 5 ? tg : -1;
		snprintf(cm->target_txt, sizeof cm->target_txt, "%s", vk3_text_worth(vk3_rec_str(r, 13)) ? vk3_rec_str(r, 13) : "");
		if (cm->sp < 0 || cm->sp > 9999) cm->sp = 0;
		if (cm->stages < 0 || cm->stages > 9) cm->stages = 0;
		break;
	}
	/* everything below as the game has it (its memory, its tables: the player's language, a translation's text) */
	case 1: cm->kind = VK3C_ITEM;   /* ItemDataTable: field 3 the name, 123 the description */
		snprintf(cm->name, sizeof cm->name, "%s", vk3_item_name(id)[0] ? vk3_item_name(id) : vk3_ui("cmd.kind.item"));
		snprintf(cm->desc, sizeof cm->desc, "%s", vk3_item_text(id, 123));
		for (char *q = cm->desc; *q; q++) if (*q == '\t' || *q == '\n' || *q == '\r') *q = ' ';
		break;
	case 2: { cm->kind = VK3C_ORDER; const uint32_t r = vk3_order_rec(id);
		cm->icon = r && *(const uint8_t *)G(0x814fafecu + 24u * (uint32_t)id + 0xc) ? 1 : 0;   /* the table's +0xc (fn_810b8afe): 1 the attacking orders, 0 Defend! and the healing one */
		if (r) { snprintf(cm->name, sizeof cm->name, "%s", vk3_rec_str(r, 7)); vk3_rec_desc(r, cm->desc, sizeof cm->desc); }
		else snprintf(cm->name, sizeof cm->name, "%s", (const char *)G(0x814cc7e8));   /* the HUD's own "Tactic" for an unknown one */
		break; }
	case 3: cm->kind = VK3C_TAUNT; snprintf(cm->name, sizeof cm->name, "%s", (const char *)G(0x814cc7f0)); snprintf(cm->desc, sizeof cm->desc, "%s", vk3_tip(11)); break;   /* the HUD's label; the loading tip on it */
	case 4: cm->kind = VK3C_CROUCH; snprintf(cm->name, sizeof cm->name, "%s", (const char *)G(0x814cc7f8)); snprintf(cm->desc, sizeof cm->desc, "%s", vk3_tip(10)); break;
	default: break;
	}
}
/* The command wheel: the 8 slots as the keys read, 1-4 across the top half, 5-8 across the bottom (wheels.c) */
static void vk3_open_cmd_wheel(Cpu *c) {
	if (!vk3_data) return;
	Vk3CmdSnap *cs = &vk3_cmd_snap; memset(cs, 0, sizeof *cs);
	const uint32_t p = vk3_party();
	if (p) { const uint32_t rec = guest_call(c, 0x810979a7, p, RD32(p + 0x39cf0)); if (rec) { memcpy(cs->hero, G(rec + 0x40), 32); cs->hero[32] = 0; cs->job = (int)RD32(rec + 0x6c); } }
	cs->hp = (int)RD32(vk3_data); cs->sp = (int)RD32(vk3_data + 4);
	cs->hpm = (int)guest_call(c, 0x811ce977, vk3_data, 0); cs->spm = (int)guest_call(c, 0x811ce9ed, vk3_data, 0);
	OverlayWheelItem it[8]; memset(it, 0, sizeof it);
	for (int k = 0; k < 8; k++) {
		vk3_fill_cmd(k, &cs->c[k]);
		if (vk3_cmd_hold_sc >= 0) vk3_bind_name(K_S1 + k, cs->key[k], sizeof cs->key[k]);   /* (a gamepad's wheel: no keys on it) */
		if (getenv("RECOMP_VK3_KBM_TRACE")) fprintf(stderr, "vk3 cmd %d: kind %d id %d \"%s\" | %s\n", k, cs->c[k].kind, cs->c[k].id, cs->c[k].name, cs->c[k].desc);
		snprintf(it[k].label, sizeof it[k].label, "%s", cs->c[k].kind ? cs->c[k].name : vk3_ui("cmd.empty"));
		snprintf(it[k].sub, sizeof it[k].sub, "%s", vk3_ui(k < 4 ? "cmd.set1" : "cmd.set2"));
		snprintf(it[k].key, sizeof it[k].key, "%s", cs->key[k]);
		it[k].hotkey = vk3_kb[K_S1 + k].src == SRC_KEY ? vk3_kb[K_S1 + k].code : 0;
		it[k].bar[0] = it[k].bar[1] = -1; it[k].dim = !cs->c[k].kind;
	}
	vk3_bind_name(K_CMDS, cs->hold, sizeof cs->hold);
	if (window_wheel_open2("Commands", it, 8, vk3_cmd_hold_sc, 1)) vk3_wheel_kind = 1;
}

static int vk3_mv[4];   /* the walk keys' scancodes: up, down, left, right */
static void vk3_kb_parse(int i, const char *v) {
	vk3_kb[i].src = SRC_NONE; vk3_kb[i].code = 0;
	if (!v || !*v || !strcmp(v, "none")) return;
	if (!strcmp(v, "Mouse Left")) { vk3_kb[i].src = SRC_MOUSE; vk3_kb[i].code = 1; return; }
	if (!strcmp(v, "Mouse Right")) { vk3_kb[i].src = SRC_MOUSE; vk3_kb[i].code = 2; return; }
	if (!strcmp(v, "Mouse Middle")) { vk3_kb[i].src = SRC_MOUSE; vk3_kb[i].code = 4; return; }
	if (!strcmp(v, "Wheel Up")) { vk3_kb[i].src = SRC_WHEEL; vk3_kb[i].code = 1; return; }
	if (!strcmp(v, "Wheel Down")) { vk3_kb[i].src = SRC_WHEEL; vk3_kb[i].code = -1; return; }
	const int sc = window_scancode(v);
	if (sc > 0) { vk3_kb[i].src = SRC_KEY; vk3_kb[i].code = sc; }
}
static void vk3_kb_load(void) {
	for (int i = 0; i < K_N; i++) {
		char key[48], buf[48]; snprintf(key, sizeof key, "vk3_bind_%s", vk3_kdefs[i].name);
		vk3_kb_parse(i, settings_str(key, vk3_kdefs[i].def, buf, sizeof buf));
	}
	static const char *const mv[4][2] = { {"bind_move_up", "W"}, {"bind_move_down", "S"}, {"bind_move_left", "A"}, {"bind_move_right", "D"} };
	for (int k = 0; k < 4; k++) { char buf[48]; const char *v = settings_str(mv[k][0], mv[k][1], buf, sizeof buf); vk3_mv[k] = v && *v && strcmp(v, "none") ? window_scancode(v) : 0; }
}
/* The walk keys as they are held now, like every other key of this layer. The runtime makes the stick from key events, and an event
 * that never came is a key that does nothing until the next press (the user's log of 2026-12-22: S and A reached the game, W no more).
 * A disagreement of 6 frames is written to the log: which key, and what the stick was. */
static int vk3_test_name(const char *want, uint64_t f);
static void vk3_move_keys(const WindowKbmRaw *r, uint64_t f, uint8_t s[4]) {
	static int tst = -1; if (tst < 0) tst = getenv("RECOMP_VK3_KEYS") != 0;
	if (!tst && (r->blocked || !r->keys)) return;
	static const char *const tn[4] = { "W", "S", "A", "D" };
	int h[4]; for (int k = 0; k < 4; k++) h[k] = tst && vk3_test_name(tn[k], f) ? 1 : r->blocked || !r->keys ? 0 : vk3_mv[k] > 0 && vk3_mv[k] < r->nkeys && r->keys[vk3_mv[k]];
	const int x = h[3] - h[2], y = h[1] - h[0]; if (!x && !y) return;
	/* (each axis whole: the game takes 0.7 and 0.7 for a stick half tilted and walks -- the user, 2026-12-22) */
	const uint8_t sx = x > 0 ? 255 : x < 0 ? 0 : 128, sy = y > 0 ? 255 : y < 0 ? 0 : 128;
	static uint64_t since, last, said; const int off = (x && (s[0] > 192) - (s[0] < 64) != x) || (y && (s[1] > 192) - (s[1] < 64) != y);
	if (!off || f - last > 2) since = f; last = f;
	if (off && f - since >= 6 && f - said > 60) { said = f; fprintf(stderr, "vk3 move: frame %llu: held%s%s%s%s, but the runtime's stick is %u,%u: put right\n", (unsigned long long)f, h[0] ? " up" : "", h[1] ? " down" : "", h[2] ? " left" : "", h[3] ? " right" : "", s[0], s[1]); }
	s[0] = sx; s[1] = sy;
}

/* The F10 menu's Controls page shows these (runtime patch 0007: overlay.cpp's "Game keys" table, its Change captures a key,
 * a mouse button or the wheel into the setting, then calls game_kbm_reload) */
static const char *const vk3_klabels[K_N] = {
	"Attack (weak)", "Strong attack / parry / guard", "Lock on", "Next target", "Previous target",
	"Dash", "Boost", "Action (talk, open, pick up)", "Details", "Square (menus)", "Walk (hold)", "Auto-run",
	"Map", "Camp menu / back", "Next hero (tap) / party wheel (hold)", "Command wheel (hold)",
	"Set 1: up command", "Set 1: right command", "Set 1: down command", "Set 1: left command",   /* (the battle cross's arms) */
	"Set 2: up command", "Set 2: right command", "Set 2: down command", "Set 2: left command",
	"Confirm", "Back", "Previous tab", "Next tab", "Up", "Down", "Left", "Right",
	"Flip 1-4 between sets 1 and 2",
};
static int vk3_kgroup(int i) { return i <= K_TGT_PREV || i == K_DASH || i == K_BOOST ? 0 : i == K_HERO || i == K_CMDS ? 2 : i < K_S1 ? 1 : i < K_OK || i == K_PAGE ? 2 : 3; }
static const char *const vk3_kgroups[4] = {"Combat", "Field", "Commands", "Menus"};
static int vk3_korder[K_N];
static void vk3_korder_build(void) { int n = 0; for (int g = 0; g < 4; g++) for (int i = 0; i < K_N; i++) if (vk3_kgroup(i) == g) vk3_korder[n++] = i; }
int game_kbm_action_count(void) { vk3_korder_build(); return K_N; }
const char *game_kbm_action_label(int i) { return i >= 0 && i < K_N ? vk3_klabels[vk3_korder[i]] : ""; }
const char *game_kbm_action_group(int i) { return i >= 0 && i < K_N ? vk3_kgroups[vk3_kgroup(vk3_korder[i])] : ""; }
const char *game_kbm_action_setting(int i) {
	static char names[K_N][40];
	if (i < 0 || i >= K_N) return "";
	if (!names[i][0]) snprintf(names[i], sizeof names[i], "vk3_bind_%s", vk3_kdefs[vk3_korder[i]].name);
	return names[i];
}
const char *game_kbm_action_default(int i) { return i >= 0 && i < K_N ? vk3_kdefs[vk3_korder[i]].def : ""; }
void game_kbm_reload(void) { vk3_kb_load(); vk3_kgen++; }
static const char *const vk3_opts[5][8] = {   /* label, setting, help, the words for 0, 1, ... (none: Off / On) */
	{"Free camera height", "vk3_cam_free", "The camera looks higher and lower than the game allows."},
	{"Target lock", "vk3_lock_hold", "Press: one press locks the target, the next lets it go. Hold: locked only while the button is down.", "Press", "Hold"},
	{"Cast spell", "vk3_chant_hold", "Press: one press starts charging, the next casts. Hold: charge while the key is down, let go to cast.", "Press", "Hold"},
	{"Button prompts", "vk3_icons", "Whose buttons the game shows. Auto: the device you are using, and the kind of controller it is.", "Auto", "Keyboard & Mouse", "PlayStation", "Xbox", "Nintendo"},
	{"Game language", "vk3_language", "The language of the game's text and pictures. It changes when the game starts again. Names already in a saved game stay as they are.", "English", "日本語 (Japanese)"}};
const char *game_kbm_option_choice(int i, int k) { return i >= 0 && i < 5 && k >= 0 && k < 5 && vk3_opts[i][3 + k] ? vk3_opts[i][3 + k] : ""; }
int game_kbm_option_count(void) { return 5; }
int game_kbm_slider_count(void) { return 1; }   /* (runtime patch 0016) */
const char *game_kbm_slider(int i, const char **setting, float *lo, float *hi, float *def) { (void)i; *setting = "vk3_cam_zoom"; *lo = VK3_ZOOM_MIN; *hi = VK3_ZOOM_MAX; *def = 1.0f; return "Camera distance"; }
const char *game_kbm_slider_help(int i) { (void)i; return "How far the camera stands. The mouse wheel does the same in play."; }
const char *game_kbm_option_help(int i) { return i >= 0 && i < 5 ? vk3_opts[i][2] : ""; }
const char *game_kbm_option_label(int i) { return i >= 0 && i < 5 ? vk3_opts[i][0] : ""; }
const char *game_kbm_option_setting(int i) { return i >= 0 && i < 5 ? vk3_opts[i][1] : ""; }

/* test runs: RECOMP_VK3_KEYS="100-110:Space,200-260:Mouse Left+W" -- the keys "held" over those frames */
static int vk3_test_name(const char *want, uint64_t f) {
	static char *spec; static int init;
	if (!init) { init = 1; const char *e = getenv("RECOMP_VK3_KEYS"); if (e && *e) spec = strdup(e); }
	if (!spec) return 0;
	const char *p = spec;
	while (*p) {
		unsigned long a = strtoul(p, (char **)&p, 10), z = a;
		if (*p == '-') z = strtoul(p + 1, (char **)&p, 10);
		if (*p != ':') return 0;
		const char *names = ++p; const char *end = strchr(names, ','); if (!end) end = names + strlen(names);
		if (f >= a && f <= z) {
			const char *n = names;
			while (n < end) {
				const char *e2 = memchr(n, '+', (size_t)(end - n)); if (!e2) e2 = end;
				char nm[32]; size_t l = (size_t)(e2 - n); if (l >= sizeof nm) l = sizeof nm - 1; memcpy(nm, n, l); nm[l] = 0;
				for (char *q = nm; *q; q++) if (*q == '_') *q = ' ';   /* ("Mouse_Left": the run's settings split at spaces) */
				if (!strcmp(nm, want)) return 1;
				n = e2 < end ? e2 + 1 : end;
			}
		}
		p = *end ? end + 1 : end;
	}
	return 0;
}
static int vk3_test_held(int i, uint64_t f) {
	static int on = -1; if (on < 0) on = getenv("RECOMP_VK3_KEYS") != 0;
	if (!on) return 0;
	char key[48], buf[48]; snprintf(key, sizeof key, "vk3_bind_%s", vk3_kdefs[i].name);
	return vk3_test_name(settings_str(key, vk3_kdefs[i].def, buf, sizeof buf), f);
}

static int vk3_held(const WindowKbmRaw *r, int i, uint64_t f) {
	if (vk3_test_held(i, f)) return 1;
	switch (vk3_kb[i].src) {
	case SRC_KEY: return vk3_kb[i].code < r->nkeys && r->keys && r->keys[vk3_kb[i].code];
	case SRC_MOUSE: return !r->pointer && (r->mouse & (uint32_t)vk3_kb[i].code) != 0;   /* (the menu pointer: its engine has the buttons, by their presses) */
	default: return 0;
	}
}

static int vk3_trace(void) { static int t = -1; if (t < 0) { const char *e = getenv("RECOMP_VK3_KBM_TRACE"); t = e && *e == '1'; } return t; }

static int vk3_talk_open(void);   /* (below: a line of talk waits) */
static int vk3_page2;             /* the slot page flipped: 1-4 use set 2 (vk3_bind_slot_page) */
static uint64_t vk3_hud_at;       /* the frame + 1 the battle HUD last ran (recomp_hook_vk3_hud_cross) */
static unsigned vk3_bar_used[8];  /* each slot: how often it was used (the battle bar flashes it) */
/* The menu pointer's engine (runtime patch 0013): over a described menu the mouse's place picks the item under it the way the
 * keys would -- the game's own cursor is stepped there with the arrows (its highlight, its sound, its description below),
 * once the pointer moves; a left click confirms the item under the pointer (○, after the steps), a right click is × (back),
 * the wheel steps up / down. A press is 3 frames on, 3 off. The mouse buttons' bindings press nothing meanwhile (vk3_held).
 * The camp's top (CAMP_TOP): the rows on the left are its layer-0 nodes (0x8156fd48[tab*4+row] in fn_8100978e(menu,0)+0x10c,
 * x/y +0x18/+0x1c), 0x8156fde8[tab] rows; the < > by the big tab icon are nodes 38 / 39 (Left / Right). */
static uint64_t vk3_mp_from, vk3_mp_until, vk3_mp_next; static uint32_t vk3_mp_bits;   /* the one timed press under way */
static int vk3_mp_target = -1, vk3_mp_click = -1, vk3_mp_steps;                          /* the row to reach, the row to confirm there, queued wheel / tab steps (+ down / right) */
static uint32_t vk3_mp_steps_dir[2];
static uint32_t vk3_mp_node(uint32_t menu, uint32_t i) {   /* a layer-0 node of the menu (0: none) */
	const uint32_t ls = RD32(menu + 0x80), l0 = ls >= 0x81000000u ? RD32(ls) : 0, t = l0 >= 0x81000000u ? RD32(l0 + 0x10c) : 0;
	return t >= 0x81000000u ? RD32(t + 4 * i) : 0;
}
/* The camp's row of tab icons along the top: drawn by layer-0 node 7 (at 480,272, the screen's middle), one part of its
 * frame per icon (frame: node+0x5c + node+0x8c; parts: L = node+0xc, L+0x18 [frame] -> part numbers ending -1, each
 * L+0x14 + 0x60 * n: +0x10..+0x1c its rect in the icon atlas, +0x20 / +0x24 its offset, x right, y up). Which tab an icon
 * is: the big one (atlas 4) the current, the small ones (atlas 5) right of it the next tabs in turn. The row turns 6 frames a tab: at rest node 7's time (float +0x60) is
 * tab * 6 -- the game takes no tab step before (fn_81168ac4 / fn_81168d20). Found 2026-12-16 (work/stage3/camp-dump.txt). */
static uint32_t vk3_mp_node(uint32_t menu, uint32_t i);
static int vk3_camp_rest(uint32_t o) { const uint32_t n7 = vk3_mp_node(o, 7); return n7 >= 0x81000000u && (int)rdf(n7 + 0x60) == (int)RD32(o + 0xa8) * 6; }
static int vk3_camp_icon_at(uint32_t o, int px, int py) {   /* how many tabs right the icon under the pointer is (-1: none, 0: the current) */
	const uint32_t n7 = vk3_mp_node(o, 7); if (n7 < 0x81000000u) return -1;
	const uint32_t L = RD32(n7 + 0xc), parts = RD32(L + 0x14), fi = RD32(n7 + 0x5c) + RD32(n7 + 0x8c), lst = fi < 4096 ? RD32(RD32(L + 0x18) + 4 * fi) : 0;
	if (lst < 0x81000000u || parts < 0x81000000u) return -1;
	float xs[8], ys[8]; int n = 0, cur = -1;
	for (int k = 0; k < 8; k++) {
		const int32_t p = (int32_t)RD32(lst + 4 * (uint32_t)k); if (p < 0) break;
		const uint32_t pt = parts + 0x60 * (uint32_t)p;
		if (RD32(pt) == 4) cur = n;   /* (the current tab's big icon: atlas 4; the others' small ones: atlas 5) */
		xs[n] = rdf(n7 + 0x18) + rdf(pt + 0x20); ys[n] = rdf(n7 + 0x1c) - rdf(pt + 0x24); n++;
	}
	if (cur < 0) return -1;
	for (int k = 0; k < n; k++) {   /* within half the gap to its neighbours across, 40 points up and down; its place right of the big one */
		float gap = 1e9f; for (int j = 0; j < n; j++) if (j != k && fabsf(xs[j] - xs[k]) < gap) gap = fabsf(xs[j] - xs[k]);
		if (fabsf((float)px - xs[k]) > gap * 0.5f || fabsf((float)py - ys[k]) > 40.f || xs[k] < xs[cur]) continue;
		int slot = 0; for (int j = 0; j < n; j++) if (xs[j] > xs[cur] && xs[j] <= xs[k]) slot++;
		return slot < 7 ? slot : -1;
	}
	return -1;
}
/* The shared list's engine (vk3_ls): the pointer over a row steps the game's cursor there with the arrows (index + 1 is
 * down, or right in a row of icons), one press at a time, while each brings the lit row nearer; a step that does not (the
 * list wrapped round, paged, or has no item there) ends it, and that row is left alone until the pointer leaves it. A left
 * click on a row: there, then ○; the wheel: up / down; a right click: ×. */
static float vk3_lt_x, vk3_lt_y, vk3_dead_x = -1e9f, vk3_dead_y; static int vk3_lt_on, vk3_lt_click, vk3_lt_dist, vk3_lt_ord;   /* (ord: going by the list's order, not the screen's way) */
static uint32_t vk3_ra_pend;   /* (a clicked ‹ › of another row: the key to press once that row is lit) */
static int vk3_vt_on, vk3_vt_col, vk3_vt_was;   /* a clicked value (vk3_ls.vals): its column in the row vk3_lt_x / y, the chosen one at the last press */
static int vk3_list_hit_in(const Vk3Ls *ls, int px, int py) {
	int best = -1; float bd = 1e9f;   /* (boxes may overlap, as in the shortcut slot's cross: the nearest place wins) */
	for (int i = 0; i < ls->n; i++) { const float dx = (float)px - ls->x[i], dy = (float)py - ls->y[i];
		const int ow = ls->vi < 200 && (ls->own >> i & 1);
		if (dx >= (ow ? ls->ol[i] : ls->l) && dx <= (ow ? ls->or_[i] : ls->r) && dy >= ls->t && dy <= ls->b && fabsf(dx) + fabsf(dy) < bd) { bd = fabsf(dx) + fabsf(dy); best = i; } }
	return best;
}
static int vk3_list_hit(int px, int py) { return vk3_list_hit_in(&vk3_ls, px, py); }
/* the shortest way from slot a to slot b over a move table of 20 rows (up, down, left, right: slot numbers); returns the
 * first move's arrow (0: no way) and the way's length */
static uint32_t vk3_nav_step(uint32_t nav, int a, int b, int *dist) {
	static const uint32_t arrow[4] = { VB_UP, VB_DOWN, VB_LEFT, VB_RIGHT };
	int from[20], first[20], q[20], h = 0, e = 0;
	for (int i = 0; i < 20; i++) from[i] = -1;
	if (a < 0 || a >= 20 || b < 0 || b >= 20) return 0;
	from[a] = a; first[a] = -1; q[e++] = a;
	while (h < e) { const int s = q[h++]; if (s == b) break;
		for (int k = 0; k < 4; k++) { const int32_t nx = (int32_t)RD32(nav + 16 * (uint32_t)s + 4 * (uint32_t)k);
			if (nx < 0 || nx >= 20 || from[nx] >= 0) continue; from[nx] = s; first[nx] = s == a ? k : first[s]; q[e++] = nx; } }
	if (from[b] < 0 || b == a) return 0;
	int n = 0; for (int s = b; s != a; s = from[s]) n++;
	*dist = n; return arrow[first[b]];
}
static void vk3_list_frame(const WindowKbmRaw *r, uint64_t f, uint32_t pressed, int wheel) {
	static int px_was = -2, py_was = -2;
	const int moved = r->px != px_was || r->py != py_was; px_was = r->px; py_was = r->py;
	/* (a line of talk waiting over a view's list -- "Who would you like to remove from the clan?" -- has the keys: the rows under
	 * it take nothing, a click anywhere is the talk's ○: 2026-12-22 cl_b, cl_c. The choice boxes, "views" 200..202, are in front of it) */
	const int hover = r->px >= 0 && !(vk3_ls.vi < 200 && vk3_talk_open()) ? vk3_list_hit(r->px, r->py) : -1;
	/* (the character making: a click on another race while the gender list is open -- the races are no list then, and it did nothing:
	 * back to the races, then that race's click. The lit race's own row: nothing) */
	{ static Vk3Ls races; static float rx, ry; static uint64_t at;
	  if (pressed || wheel || vk3_ls.vi != 91 || (at && f > at + VK3_T(90))) at = 0;
	  if (vk3_ls.vi == 91 && !vk3_ls.sex) { races = vk3_ls;
		  if (at) { at = 0; vk3_lt_on = 1; vk3_lt_click = 1; vk3_ra_pend = 0; vk3_vt_on = 0; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; vk3_lt_x = rx; vk3_lt_y = ry; vk3_dead_x = -1e9f; vk3_mp_steps = 0; } }
	  else if (vk3_ls.vi == 91 && hover < 0 && (pressed & 1) && races.view == vk3_ls.view && !vk3_talk_open()) {
		  const int k = r->px >= 0 ? vk3_list_hit_in(&races, r->px, r->py) : -1;
		  if (k >= 0 && k != races.cur) { rx = races.x[k]; ry = races.y[k]; at = f; vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_CRO; vk3_mp_next = f + 6;
			  if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: race %d clicked past the gender list (lit %d): back, then it\n", (unsigned long long)f, k, races.cur);
			  return; } }
	  if (at) return; }   /* (on the way back: the pointer moves nothing) */
	/* a row's values (vk3_ls.vals): the value under the pointer, from 8 points left of its text on */
	/* the arrows drawn in the rows (vk3_rar): ‹ › the row first, then ← / →; ▲ ▼ one row past the first / last shown; held 20 frames
	 * they repeat. The wheel between a row's ‹ › while it is lit: ← / → (as over the options' values) */
	{ static uint64_t held_at, rep_at; static int held_k = -1; static float held_y; int ah = -1, in = 0; const float px = (float)r->px, py = (float)r->py;
	  for (int k = 0; k < vk3_rar.n && r->px >= 0 && vk3_ls.vi < 200 && !vk3_talk_open(); k++) {
		  if (fabsf(px - vk3_rar.x[k]) <= vk3_rar.hw[k] + 4 && fabsf(py - vk3_rar.y[k]) <= vk3_rar.hh[k]) ah = k;
		  if (vk3_rar.kind[k] == 0 && px >= vk3_rar.x[k]) for (int j = 0; j < vk3_rar.n; j++) if (vk3_rar.kind[j] == 1 && fabsf(vk3_rar.y[j] - vk3_rar.y[k]) < 4 && px <= vk3_rar.x[j] && fabsf(py - vk3_rar.y[k]) <= 13) in = 1; }
	  const int kd = ah >= 0 ? vk3_rar.kind[ah] : -1;
	  int row = -1; if (kd == 0 || kd == 1) { float bd = 14; for (int i = 0; i < vk3_ls.n; i++) if (fabsf(vk3_ls.y[i] - vk3_rar.y[ah]) < bd) { bd = fabsf(vk3_ls.y[i] - vk3_rar.y[ah]); row = i; } }
	  if (!(r->mouse & 1) || kd != held_k || (kd < 2 && ah >= 0 && fabsf(vk3_rar.y[ah] - held_y) > 4)) { if (!(pressed & 1)) held_at = 0; }
	  const int again = held_at && ah >= 0 && f >= rep_at && !vk3_mp_steps && f >= vk3_mp_next;
	  if (((pressed & 1) || again) && (row >= 0 || kd >= 2)) {
		  if (!again) { held_at = f; rep_at = f + VK3_T(20); held_k = kd; held_y = vk3_rar.y[ah]; } else rep_at = f + VK3_T(6);
		  vk3_vt_on = 0; vk3_dead_x = -1e9f; vk3_ra_pend = 0;
		  if (kd >= 2 && vk3_ls.n > 0) { const int e = kd == 3 ? vk3_ls.n - 1 : 0;   /* (the last / first shown row, then one step past it) */
			  vk3_lt_on = 1; vk3_lt_click = 0; vk3_ra_pend = kd == 3 ? VB_DOWN : VB_UP; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; vk3_lt_x = vk3_ls.x[e]; vk3_lt_y = vk3_ls.y[e]; vk3_mp_steps = 0; }
		  else if (row == vk3_ls.cur) { vk3_lt_on = 0; vk3_mp_steps = kd ? 1 : -1; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; }
		  else { vk3_lt_on = 1; vk3_lt_click = 0; vk3_ra_pend = kd ? VB_RIGHT : VB_LEFT; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; vk3_lt_x = vk3_ls.x[row]; vk3_lt_y = vk3_ls.y[row]; vk3_mp_steps = 0; }
		  if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: row arrow %s %s (row %d, lit %d)\n", (unsigned long long)f, kd == 0 ? "left" : kd == 1 ? "right" : kd == 2 ? "up" : "down", again ? "held" : "clicked", row, vk3_ls.cur);
		  pressed &= ~1u; }
	  else if (pressed & 1) vk3_ra_pend = 0;
	  if (wheel && in && hover >= 0 && hover == vk3_ls.cur) { vk3_mp_steps = wheel; vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; wheel = 0; } }
	int vcol = -1;
	if (hover >= 0 && vk3_ls.vals && vk3_ls.vn[hover] > 0) for (int k = 0; k < vk3_ls.vn[hover]; k++) if ((float)r->px >= vk3_ls.vx[hover][k] - 8) vcol = k;
	if (hover < 0 || fabsf(vk3_ls.x[hover] - vk3_dead_x) > 1 || fabsf(vk3_ls.y[hover] - vk3_dead_y) > 1) vk3_dead_x = -1e9f;   /* (left the dead row) */
	/* (a click on a value of a row with a chosen one: the row first, then ← / → to that value; on a row without -- a volume,
	 * "reset" -- the click is the row's ○, as anywhere on a row) */
	const int vclick = vcol >= 0 && vk3_ls.vc[hover] >= 0 && !vk3_ls.spend;
	const int spend = vcol >= 0 && vk3_ls.spend;
	if (hover >= 0 && (pressed & 1)) { vk3_lt_on = 1; vk3_lt_click = !vclick && !spend; vk3_ra_pend = spend ? VB_RIGHT : 0; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; vk3_lt_x = vk3_ls.x[hover]; vk3_lt_y = vk3_ls.y[hover]; vk3_dead_x = -1e9f; vk3_mp_steps = 0;
		vk3_vt_on = vclick; vk3_vt_col = vcol; vk3_vt_was = -9;
		if (vclick && vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: value %d of row %d clicked (chosen %d)\n", (unsigned long long)f, vcol, hover, vk3_ls.vc[hover]); }
	else if (moved && hover >= 0 && vk3_dead_x < -1e8f && !(vk3_lt_on && vk3_lt_x == vk3_ls.x[hover] && vk3_lt_y == vk3_ls.y[hover])) {
		vk3_lt_on = 1; vk3_lt_click = 0; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; vk3_lt_x = vk3_ls.x[hover]; vk3_lt_y = vk3_ls.y[hover]; }
	if (wheel && vcol >= 0 && hover == vk3_ls.cur) {   /* the wheel over the lit row's values: ← / → (up: →) */
		vk3_mp_steps = wheel; vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; wheel = 0; }
	if (wheel && vk3_ls.vi == 13 && vk3_hb.live && vk3_hb.has[1]) { vk3_mp_steps = wheel < 0 ? 1 : -1; vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps_dir[0] = VB_L; vk3_mp_steps_dir[1] = VB_R; wheel = 0; }   /* (two plates in a row, no up / down: the wheel is the hero) */
	if (wheel) { vk3_mp_steps = -wheel; vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps_dir[0] = VB_UP; vk3_mp_steps_dir[1] = VB_DOWN;
		/* (a list in pages: the wheel past its last row turns to the next page, past its first to the one before -- the arrows
		 * would only wrap round the page) */
		if (vk3_ls.pages > 1 && ((wheel < 0 && vk3_ls.cur == vk3_ls.n - 1) || (wheel > 0 && vk3_ls.cur == 0))) { vk3_mp_steps = wheel < 0 ? 1 : -1; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; }
		/* (kind P: a screen whose help bar offers L / R -- the hero, the class, the page: the wheel past the list's last item is R,
		 * past its first L, one a turn; before that it stops at the end instead of wrapping round. Not in the number window,
		 * whose L / R are its tens) */
		else if (vk3_ls.pages > 1 && vk3_ls.gr && vk3_ls.cur >= 0 && (wheel < 0 ? vk3_ls.cur % vk3_ls.gr == vk3_ls.gr - 1 : vk3_ls.cur % vk3_ls.gr == 0)) {   /* (a grid: as many columns as it takes) */
			vk3_mp_steps = wheel < 0 ? vk3_ls.n / vk3_ls.gr - vk3_ls.cur / vk3_ls.gr : -(vk3_ls.cur / vk3_ls.gr + 1); vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; }
		else if (!vk3_ls.pages && vk3_hb.live && vk3_hb.has[1] && !vk3_ls.any && vk3_ls.vert && vk3_ls.cur >= 0 && vk3_ls.n > 0) {
			/* (the list's range when it keeps one (view +0xb4 < +0xb8), else -- options, whose rows are its own (view +0x334),
			 * the list's range stays 0..0 -- the rows on screen and the lit one) */
			const int rng = vk3_ls.ix >= 0 && vk3_ls.hi > vk3_ls.lo && vk3_ls.hi - vk3_ls.lo < 4096;
			const int ix = rng ? vk3_ls.ix : vk3_ls.cur, lo = rng ? vk3_ls.lo : 0, hi = rng ? vk3_ls.hi : vk3_ls.n - 1;
			if ((wheel < 0 && ix >= hi) || (wheel > 0 && ix <= lo)) { vk3_mp_steps = wheel < 0 ? 1 : -1; vk3_mp_steps_dir[0] = VB_L; vk3_mp_steps_dir[1] = VB_R;
				if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: wheel past the %s item (%s %d of %d..%d): %s\n", (unsigned long long)f, wheel < 0 ? "last" : "first", rng ? "index" : "row", ix, lo, hi, wheel < 0 ? "R" : "L"); }
			else if (wheel < 0 && -wheel > hi - ix) vk3_mp_steps = hi - ix;
			else if (wheel > 0 && wheel > ix - lo) vk3_mp_steps = -(ix - lo);
		} }
	if (vk3_ls.any && vk3_ls.arrows) {   /* the number window's ▲ / ▼: a click is one step (up +1, down -1), held 20 frames they repeat */
		static uint64_t held_at, rep_at; int ah = -1;
		for (int k = 0; k < 2 && r->px >= 0; k++) if (fabsf((float)r->px - vk3_ls.x[k]) <= 20 && fabsf((float)r->py - vk3_ls.y[k]) <= 13) ah = k;
		if ((pressed & 1) && ah >= 0) { pressed &= ~1u; held_at = f; rep_at = f + VK3_T(20); vk3_lt_on = 0; vk3_mp_steps = ah ? 1 : -1; vk3_mp_steps_dir[0] = VB_UP; vk3_mp_steps_dir[1] = VB_DOWN;
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: number %s\n", (unsigned long long)f, ah ? "▼ -1" : "▲ +1"); }
		else if (held_at && ah >= 0 && (r->mouse & 1) && f >= rep_at && !vk3_mp_steps) { rep_at = f + VK3_T(4); vk3_mp_steps = ah ? 1 : -1; vk3_mp_steps_dir[0] = VB_UP; vk3_mp_steps_dir[1] = VB_DOWN; }
		if (!(r->mouse & 1) && !(pressed & 1)) held_at = 0;
	}
	if (pressed & 2) { vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_CRO; vk3_mp_next = f + 6; }
	/* (a click off the rows while a line of talk waits over the list -- the clerk's "thank you" after a sale -- is ○, as the
	 * talk wants it: 2026-12-17, work/stage3/shop10) */
	else if ((pressed & 1) && ((vk3_ls.any && vk3_ls.n == 0) || (hover < 0 && vk3_talk_open()))) { vk3_lt_on = 0; vk3_mp_steps = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_CIR; vk3_mp_next = f + 6;
		if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: click anywhere: ○ (list view %d)\n", (unsigned long long)f, vk3_ls.vi); }
	/* (after an arrow the next press waits only until the game has moved its light, not the whole 6 frames) */
	static uint64_t step_at; static int step_cur, step_vi; static float jmp_x, jmp_y;
	static int now_on; static uint8_t now_ok[256], now_no[256];   /* (the last arrow went the straight way; the views it is known to move, and not to) */
	if (now_on) {
		const int lit = vk3_ls.vi == step_vi && vk3_ls.cur >= 0 && (vk3_ls.cur != step_cur || (vk3_vt_on && !vk3_lt_on && vk3_ls.cur < 24 && vk3_ls.vc[vk3_ls.cur] != vk3_vt_was));
		if (vk3_now_st == 0 && lit) { now_ok[step_vi & 255] = 1; now_on = 0; vk3_mp_next = f; }
		else if (f < step_at + 6) return;
		else { now_on = 0; if (!now_ok[step_vi & 255] && vk3_ls.vi == step_vi) {   /* (given and nothing moved, or never asked for: the pad's way there) */ now_no[step_vi & 255] = 1; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; jmp_x = -1e9f; }
			vk3_now_st = 0; vk3_set_view = 0; }
	}
	#define VK3_NOW(b_) do { now_on = 1; vk3_now_bits = (b_); vk3_now_st = 1; step_at = f; step_cur = vk3_ls.cur; step_vi = vk3_ls.vi; vk3_mp_next = f + 6; } while (0)
	if (step_at && f >= step_at + 3 && vk3_mp_next == step_at + 6 && vk3_ls.vi == step_vi && vk3_ls.cur >= 0 && (vk3_ls.cur != step_cur || (vk3_vt_on && !vk3_lt_on && vk3_ls.cur < 24 && vk3_ls.vc[vk3_ls.cur] != vk3_vt_was))) vk3_mp_next = f;
	{ /* the straight way (vk3_hv_go, on the game's thread) has the row; the slower one below only if the light has not come in 8 frames */
	  static float hx, hy; static int hc, hv; static uint64_t ht;
	  if (__atomic_exchange_n(&vk3_hv_no, 0, __ATOMIC_ACQUIRE) && vk3_lt_on && vk3_lt_x == vk3_hv_nx && vk3_lt_y == vk3_hv_ny) { vk3_lt_on = 0; vk3_ra_pend = 0; vk3_hv.on = 0; vk3_dead_x = vk3_lt_x; vk3_dead_y = vk3_lt_y; return; }   /* (no such row to the game) */
	  const int t = vk3_lt_on && !vk3_mp_steps ? vk3_hv_row(&vk3_ls, vk3_lt_x, vk3_lt_y) : -1;
	  const int way = t >= 0 && t != vk3_ls.cur && vk3_ls.view && vk3_ls.vi < 200, going = t >= 0 && t != vk3_ls.cur && hx == vk3_lt_x && hy == vk3_lt_y && hv == vk3_ls.vi && f - ht < 8;   /* (going: the index is there, the light a frame behind) */
		  if (way || going) {
		  if (way && (hx != vk3_lt_x || hy != vk3_lt_y || hc != vk3_ls.cur || hv != vk3_ls.vi)) { hx = vk3_lt_x; hy = vk3_lt_y; hc = vk3_ls.cur; hv = vk3_ls.vi; ht = f; }
		  if (f - ht < 8) { vk3_hv.x = vk3_lt_x; vk3_hv.y = vk3_lt_y; vk3_hv.on = 1; vk3_mp_next = f; return; } }
	  vk3_hv.on = 0; }
	if (f < vk3_mp_next || (vk3_now_st && !now_on)) return;
	uint32_t press = 0; int jump = -1;
	if (vk3_mp_steps) { press = vk3_mp_steps_dir[vk3_mp_steps > 0]; vk3_mp_steps += vk3_mp_steps > 0 ? -1 : 1; }
	else if (vk3_lt_on) {
		int t = -1; for (int i = 0; i < vk3_ls.n; i++) if (fabsf(vk3_ls.x[i] - vk3_lt_x) < 1 && fabsf(vk3_ls.y[i] - vk3_lt_y) < 1) { t = i; break; }
		if (t < 0) { int k = 0; for (int i = 0; i < vk3_ls.n; i++) if (fabsf(vk3_ls.y[i] - vk3_lt_y) < 1 && fabsf(vk3_ls.x[i] - vk3_lt_x) < 160) { t = i; k++; }   /* (the column slid in: the row at that height, when it is the only one) */
			if (k != 1) t = -1; else vk3_lt_x = vk3_ls.x[t]; }
		/* the arrow toward the row on screen (a column, a row, a cross, a grid alike), while each press brings the cursor nearer */
		const float dx = t >= 0 && vk3_ls.cur >= 0 ? vk3_ls.x[t] - vk3_ls.x[vk3_ls.cur] : 0, dy = t >= 0 && vk3_ls.cur >= 0 ? vk3_ls.y[t] - vk3_ls.y[vk3_ls.cur] : 0;
		const int d = t - vk3_ls.cur, ad = (int)(fabsf(dx) + fabsf(dy) + 0.5f);
		/* (lists whose controller moves the index itself -- the camp's members, two columns: no key comes through fn_8119d9f0. There the
		 * index is put on the row beside the wanted one, vk3_set_*, and one ordinary step ends on it) */
		static float set_x, set_y; static int col_tries;
		if (vk3_lt_dist == 1 << 20) { jmp_x = set_x = -1e9f; col_tries = 0; }   /* (a new target: it may be jumped to, once) */
		if (vk3_jmp_view && f >= vk3_jmp_at + 3 && vk3_ls.vi < 200 && d) { vk3_own_keys[vk3_ls.vi] = 1; vk3_jmp_view = 0; vk3_lt_dist = 1 << 20; vk3_lt_ord = 0; }
		if (vk3_jmp_no && t >= 0 && d && jmp_x == vk3_lt_x && jmp_y == vk3_lt_y && (vk3_jmp_no == 2 || d > 1 || d < -1)) {   /* (no item at that place: not another round through the list) */
			vk3_jmp_no = 0; vk3_lt_on = 0; vk3_ra_pend = 0; vk3_dead_x = vk3_lt_x; vk3_dead_y = vk3_lt_y;
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: list row %d: no item there (lit %d), left alone\n", (unsigned long long)f, t, vk3_ls.cur);
			return; }
		if (t >= 0 && vk3_ls.cur >= 0 && d && vk3_ls.vi < 200 && vk3_own_keys[vk3_ls.vi] && !vk3_ls.nav && vk3_ls.ix == vk3_ls.cur && vk3_ls.view && (set_x != vk3_lt_x || set_y != vk3_lt_y)) {
			int k = -1; float kd = 1e9f; set_x = vk3_lt_x; set_y = vk3_lt_y;
			for (int i = 0; i < vk3_ls.n; i++) { if (i == t || vk3_ls.y[i] < 0 || (vk3_ls.hi > vk3_ls.lo && (i < vk3_ls.lo || i > vk3_ls.hi))) continue;
				const float ex = fabsf(vk3_ls.x[i] - vk3_ls.x[t]), ey = fabsf(vk3_ls.y[i] - vk3_ls.y[t]); if (ex > 2 && ey > 2) continue;
				if (ex + ey < kd) { kd = ex + ey; k = i; } }
			if (k >= 0 && k != vk3_ls.cur && ad > (int)(kd + 2)) { const float ex = vk3_ls.x[t] - vk3_ls.x[k], ey = vk3_ls.y[t] - vk3_ls.y[k];
				vk3_set_to = k; vk3_set_view = vk3_ls.view; vk3_lt_dist = 1 << 19; const uint32_t bt = fabsf(ey) > 2 ? (ey > 0 ? VB_DOWN : VB_UP) : (ex > 0 ? VB_RIGHT : VB_LEFT);
				if (!now_no[vk3_ls.vi]) VK3_NOW(bt); else { vk3_mp_from = f + 2; vk3_mp_until = f + 4; vk3_mp_bits = bt; step_at = f + 2; step_cur = vk3_ls.cur; step_vi = vk3_ls.vi; vk3_mp_next = f + 8; }   /* (the step comes after the tick has put it there, whatever the light shows meanwhile) */
				if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: index put beside row %d: %d (list view %d)\n", (unsigned long long)f, t, k, vk3_ls.vi);
				return; } }
		if (t < 0 || vk3_ls.cur < 0) { vk3_lt_on = 0; if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: target %.0f,%.0f gone (row %d, lit %d)\n", (unsigned long long)f, vk3_lt_x, vk3_lt_y, t, vk3_ls.cur); }
		else if (!d) { if (vk3_lt_click) press = VB_CIR; else if (vk3_ra_pend) press = vk3_ra_pend; vk3_ra_pend = 0; vk3_lt_on = 0; }
		else if (vk3_ls.nav && (jmp_x != vk3_lt_x || jmp_y != vk3_lt_y)) {   /* (the tree: its own keys too -- the index on a slot the table leads from, and that one move) */
			static const uint32_t arrow[4] = { VB_UP, VB_DOWN, VB_LEFT, VB_RIGHT }; int dist = -1, way = -1, from = -1; const uint32_t mv = vk3_nav_step(vk3_ls.nav, vk3_ls.cur, t, &dist);
			jmp_x = vk3_lt_x; jmp_y = vk3_lt_y; vk3_lt_dist = 1 << 19; vk3_mp_next = f + 1;
			if (mv && dist > 1) for (int i = 0; i < 20 && way < 0; i++) for (int k = 0; k < 4 && i != t && vk3_ls.x[i] > 0; k++) if ((int32_t)RD32(vk3_ls.nav + 16 * (uint32_t)i + 4 * (uint32_t)k) == t) { way = k; from = i; break; }
			if (way >= 0) { vk3_set_to = from; vk3_set_view = vk3_ls.view; if (!now_no[vk3_ls.vi]) VK3_NOW(arrow[way]); else { vk3_mp_from = f + 2; vk3_mp_until = f + 4; vk3_mp_bits = arrow[way]; step_at = 0; vk3_mp_next = f + 6; }
				if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: index put beside slot %d: %d (press 0x%x)\n", (unsigned long long)f, t, from, arrow[way]); }
			return; }
		else if (vk3_ls.gr > 0 && vk3_ls.vi < 200 && !vk3_own_keys[vk3_ls.vi] && vk3_ls.ix == vk3_ls.cur % vk3_ls.gr && t / vk3_ls.gr != vk3_ls.cur / vk3_ls.gr && col_tries < 8) {   /* (a grid whose index is the row in the column: the column first) */
			col_tries++; press = t > vk3_ls.cur ? VB_RIGHT : VB_LEFT; vk3_lt_dist = 1 << 19; }
		else if (vk3_ls.gr > 0 && vk3_ls.vi < 200 && !vk3_own_keys[vk3_ls.vi] && vk3_ls.ix == vk3_ls.cur % vk3_ls.gr && (d > 1 || d < -1) && t / vk3_ls.gr == vk3_ls.cur / vk3_ls.gr && (jmp_x != vk3_lt_x || jmp_y != vk3_lt_y)) {
			jmp_x = vk3_lt_x; jmp_y = vk3_lt_y; jump = t % vk3_ls.gr; vk3_lt_dist = ad; press = d > 0 ? VB_DOWN : VB_UP; }
		else if ((d > 1 || d < -1) && !vk3_ls.nav && (vk3_ls.vi == 200 || vk3_ls.vi == 202 || vk3_ls.vi == 203) && (jmp_x != vk3_lt_x || jmp_y != vk3_lt_y)) {
			jmp_x = vk3_lt_x; jmp_y = vk3_lt_y; jump = t; vk3_lt_dist = ad; press = d > 0 ? VB_DOWN : VB_UP; }
		else if ((d > 1 || d < -1) && !vk3_ls.nav && vk3_ls.vi < 200 && vk3_ls.ix >= 0
			&& !vk3_own_keys[vk3_ls.vi] && (vk3_ls.hi > vk3_ls.lo ? vk3_ls.ix + d >= vk3_ls.lo && vk3_ls.ix + d <= vk3_ls.hi : vk3_ls.ix == vk3_ls.cur) && (jmp_x != vk3_lt_x || jmp_y != vk3_lt_y)) {
			jmp_x = vk3_lt_x; jmp_y = vk3_lt_y; jump = vk3_ls.ix + d; vk3_lt_dist = ad;
			press = vk3_ls.vert || vk3_ls.gr || fabsf(dy) > 2 ? (d > 0 ? VB_DOWN : VB_UP) : (d > 0 ? VB_RIGHT : VB_LEFT); }
		else if (vk3_lt_ord || vk3_ls.col || (!vk3_ls.nav && ad >= vk3_lt_dist)) {
			/* (the screen's way brings it no nearer: then the list's order, ↓ / → toward a later row -- the job change's "decision"
			 * stands right of and below Sub2, but ↓ reaches it, → does nothing: 2026-12-21 job3) */
			const int ai = d < 0 ? -d : d;
			if (!vk3_lt_ord) { vk3_lt_ord = 1; vk3_lt_dist = ai + 1; if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: list row %d: by the list's order (lit %d)\n", (unsigned long long)f, t, vk3_ls.cur); }
			static int again; static float ax, ay; if (ax != vk3_lt_x || ay != vk3_lt_y || ai < vk3_lt_dist) { ax = vk3_lt_x; ay = vk3_lt_y; again = 0; }
			if (ai >= vk3_lt_dist && vk3_ls.col && ++again <= 6) { vk3_mp_next = f + 6; press = d > 0 ? VB_DOWN : VB_UP; vk3_lt_dist = ai; }   /* (the character making takes no key while its model changes: again) */
			else if (ai >= vk3_lt_dist) { vk3_lt_on = 0; vk3_dead_x = vk3_lt_x; vk3_dead_y = vk3_lt_y;
				if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: list row %d: no nearer (lit %d), left alone\n", (unsigned long long)f, t, vk3_ls.cur); }
			else { vk3_lt_dist = ai; press = vk3_ls.vert ? (d > 0 ? VB_DOWN : VB_UP) : (d > 0 ? VB_RIGHT : VB_LEFT); } }
		else if (vk3_ls.nav) {   /* a move table (the skill tree): the first move of the shortest way, while the way gets shorter */
			int dist = -1; const uint32_t mv = vk3_nav_step(vk3_ls.nav, vk3_ls.cur, t, &dist);
			if (!mv || dist >= vk3_lt_dist) { vk3_lt_on = 0; vk3_dead_x = vk3_lt_x; vk3_dead_y = vk3_lt_y;
				if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: slot %d: no way (lit %d, %d moves), left alone\n", (unsigned long long)f, t, vk3_ls.cur, dist); }
			else { vk3_lt_dist = dist; press = mv; }
		}
		else { vk3_lt_dist = ad; press = fabsf(dy) >= fabsf(dx) ? (dy > 0 ? VB_DOWN : VB_UP) : (dx > 0 ? VB_RIGHT : VB_LEFT); }
	}
	else if (vk3_vt_on) {   /* a clicked value, its row lit: ← / → while the chosen one moves toward it */
		const int t = vk3_ls.cur; const int c = t >= 0 && t < vk3_ls.n ? vk3_ls.vc[t] : -1;
		if (t < 0 || fabsf(vk3_ls.x[t] - vk3_lt_x) > 1 || fabsf(vk3_ls.y[t] - vk3_lt_y) > 1 || c < 0 || c == vk3_vt_col || c == vk3_vt_was) {
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: value %d: %s (chosen %d)\n", (unsigned long long)f, vk3_vt_col, c == vk3_vt_col ? "reached" : "left alone", c);
			vk3_vt_on = 0; }
		else { vk3_vt_was = c; press = vk3_vt_col > c ? VB_RIGHT : VB_LEFT; }
	}
	if (press) {
		const int arrow = (press & (VB_UP | VB_DOWN | VB_LEFT | VB_RIGHT)) != 0;
		vk3_jmp_view = 0; if (jump >= 0) { vk3_jmp_no = 0; vk3_jmp_to = jump; vk3_jmp_at = f; vk3_jmp_view = vk3_ls.view; }
		if (arrow && vk3_ls.vi >= 0 && vk3_ls.vi < 200 && !now_no[vk3_ls.vi]) VK3_NOW(press);   /* (200 and on -- the choice windows, the title -- read the pad themselves, fn_8112b780 is not called there: the title took no click, the user 2026-12-22) */
		else { vk3_mp_from = f; vk3_mp_until = f + (arrow ? 2 : 3); vk3_mp_bits = press; vk3_mp_next = f + 6; step_at = arrow ? f : 0; step_cur = vk3_ls.cur; step_vi = vk3_ls.vi; }
		if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: press 0x%x (list view %d, lit %d, hover %d)\n", (unsigned long long)f, press, vk3_ls.vi, vk3_ls.cur, hover);
	}
}
static int vk3_mp_near(uint32_t n, int px, int py, float hw, float hh) { return n >= 0x81000000u && fabsf((float)px - rdf(n + 0x18)) <= hw && fabsf((float)py - rdf(n + 0x1c)) <= hh; }
static void vk3_menu_ptr_frame(const WindowKbmRaw *r, uint64_t f, uint32_t pressed, int wheel) {
	vk3_ls_take();
	static int px_was = -2, py_was = -2;
	const uint32_t o = vk3_menu_obj;
	if (vk3_tut.on) {   /* a tutorial picture covers everything: its pages' plate by half and the wheel ← / →, a click elsewhere the next page, on
		 * the last one (or on "Close", or a right click) × */
		vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps = 0; vk3_mp_target = vk3_mp_click = -1;
		if (!r->pointer || f < vk3_mp_next) return;
		#define VK3_IN(k) ((float)r->px >= vk3_tut.b[k][0] && (float)r->px <= vk3_tut.b[k][1] && (float)r->py >= vk3_tut.b[k][2] && (float)r->py <= vk3_tut.b[k][3])
		uint32_t b = 0; const int last = vk3_tut.page >= vk3_tut.pages - 1;
		if (pressed & 2) b = VB_CRO;
		else if (pressed & 1) b = VK3_IN(1) ? VB_CRO : VK3_IN(0) ? ((float)r->px < (vk3_tut.b[0][0] + (vk3_tut.b[1][0] < vk3_tut.b[0][1] ? vk3_tut.b[1][0] : vk3_tut.b[0][1])) / 2 ? VB_LEFT : VB_RIGHT) : last ? VB_CRO : VB_RIGHT;
		else if (wheel) b = wheel < 0 ? VB_RIGHT : VB_LEFT;
		#undef VK3_IN
		if (b) { vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = b; vk3_mp_next = f + 6; if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: tutorial: press 0x%x\n", (unsigned long long)f, b); }
		return;
	}
	if (vk3_skip_on && r->pointer && (pressed & 1) && (float)r->px >= vk3_skipb[0] && (float)r->px <= vk3_skipb[1] && (float)r->py >= vk3_skipb[2] && (float)r->py <= vk3_skipb[3]) {
		if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: the skip prompt: START\n", (unsigned long long)f);
		pressed &= ~1u; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_START; vk3_mp_next = f + 6; return; }
	if (vk3_card.on) {   /* the quest's card: with "Accept" / "Decline" only a click on a plate answers (their pictures' empty
		 * right ends lie under the next plate: the right one first; × from the right button), else a click anywhere is ○ */
		vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps = 0; vk3_mp_target = vk3_mp_click = -1;
		if (!r->pointer || f < vk3_mp_next || !(pressed & 3)) return;
		uint32_t b = pressed & 2 ? VB_CRO : vk3_card.on != 3 ? VB_CIR : 0;
		for (int k = 1; k >= 0 && !b; k--) if ((float)r->px >= vk3_card.b[k][0] && (float)r->px <= vk3_card.b[k][1] && (float)r->py >= vk3_card.b[k][2] && (float)r->py <= vk3_card.b[k][3]) b = k ? VB_CRO : VB_CIR;
		if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: quest card: press 0x%x\n", (unsigned long long)f, b);
		if (b) { vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = b; vk3_mp_next = f + 6; }
		return;
	}
	/* a left click on the help bar is that slot's key, in any menu (slot 0, the D-pad's "Choose": nothing; slot 1, the tabs:
	 * its left half L, its right half R); only a slot with a label -- a key the menu takes now */
	if (r->pointer && (pressed & 1) && vk3_hb.live && r->px >= 0 && fabsf((float)r->py - vk3_hb.y) <= 14.f) {
		static const uint32_t bits[7] = {0, VB_L, VB_CIR, VB_CRO, VB_TRI, VB_SQU, VB_SELECT};
		for (int i = 0; i < 7; i++) {
			const float right = vk3_hb.plate[i], left = i ? vk3_hb.plate[i - 1] : 2 * vk3_hb.plate[0] - vk3_hb.plate[1];
			if (!vk3_hb.lab[i] || right <= left || (float)r->px <= left || (float)r->px > right) continue;
			uint32_t b = vk3_hb.has[i] ? bits[i] : 0;
			if (b == VB_L && (float)r->px > (left + right) * 0.5f) b = VB_R;
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: help bar slot %d: press 0x%x\n", (unsigned long long)f, i, b);
			if (b) { vk3_mp_target = vk3_mp_click = -1; vk3_mp_steps = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = b; vk3_mp_next = f + 6; }
			pressed &= ~1u;
			break;
		}
	}
	if (r->pointer && (pressed & 1) && vk3_date.on && !vk3_talk_open() && r->px >= vk3_date.x0 && r->px <= vk3_date.x1 && r->py >= vk3_date.y0 && r->py <= vk3_date.y1) {
		if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: the date plate: □\n", (unsigned long long)f);
		pressed &= ~1u; vk3_lt_on = 0; vk3_mp_steps = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_SQU; vk3_mp_next = f + 6; }
	{ /* kind P: a drawn L / R (vk3_arw): a click is that key, held 20 frames it repeats every 8 */
	  static uint64_t held_at, rep_at; static int held_k = -1; int ah = -1;
	  for (int k = 0; k < vk3_arw.n && r->pointer && r->px >= 0; k++)
		  if (fabsf((float)r->px - vk3_arw.x[k]) <= vk3_arw.hw[k] + 4 && fabsf((float)r->py - vk3_arw.y[k]) <= vk3_arw.hh[k] + 4) ah = k;
	  uint32_t b = 0;
	  /* (o: the camp's top, ← / →; a help bar offering L / R: L / R; a screen with no list under a help bar -- the records, whose
	   * pages turn with ← / →, R does nothing there (p-rec2): ← / →) */
	  const int dir = vk3_arw.n > 0 && vk3_arw.dir[0], pg = dir || (!o && !vk3_ls.ok && vk3_hb.live && !vk3_hb.has[1]);
	  const int lp = !o && !pg && vk3_ls.ok && vk3_ls.vi < 200 && vk3_ls.pages > 1 && !(vk3_hb.live && vk3_hb.has[1]);   /* (a list in pages, no L / R: the page) */
	  const uint32_t kl = o || pg || lp ? VB_LEFT : vk3_hb.live && vk3_hb.has[1] ? VB_L : 0, kr = o || pg || lp ? VB_RIGHT : VB_R;
	  if (!kl) ah = -1;
	  if ((pressed & 1) && ah >= 0) { pressed &= ~1u; held_at = f; rep_at = f + VK3_T(20); held_k = ah; b = vk3_arw.lft[ah] ? kl : kr;
		  if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: drawn %s clicked: press 0x%x\n", (unsigned long long)f, vk3_arw.lft[ah] ? "L" : "R", b); }
	  else if (held_at && ah >= 0 && ah == held_k && (r->mouse & 1) && f >= rep_at && f >= vk3_mp_next) { rep_at = f + VK3_T(8); b = vk3_arw.lft[ah] ? kl : kr;
		  if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: drawn %s held: press 0x%x\n", (unsigned long long)f, vk3_arw.lft[ah] ? "L" : "R", b); }
	  if (!(r->mouse & 1) || ah != held_k) held_at = 0;
	  if (b && lp && vk3_ls.gr) { vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps = (b == VB_RIGHT ? 1 : -1) * (vk3_ls.n / vk3_ls.gr); vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; }   /* (each column a step) */
	  else if (b) { vk3_mp_target = vk3_mp_click = -1; vk3_mp_steps = 0; vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = b; vk3_mp_next = f + 6; } }
	if (r->pointer && wheel && vk3_arw.n > 0 && vk3_arw.dir[0] && vk3_ls.vi < 200 && f >= vk3_mp_next) {   /* (one picture at a time: the wheel turns it) */
		vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = wheel < 0 ? VB_RIGHT : VB_LEFT; vk3_mp_next = f + 6; wheel = 0; }
	{ /* the formation's board: the member is where the pointer is, as near as the board lets it; a left click puts it down there, a right
	   * click takes it back */
	  static int bx = -2, by = -2, click, idle, was;
	  if (!vk3_board.on) { was = 0; click = 0; }
	  else if (r->pointer) {
		  if (!was) { was = 1; bx = r->px; by = r->py; idle = 1 << 20; }   /* (where the choosing click left the pointer: no order) */
		  if (r->px != bx || r->py != by) { bx = r->px; by = r->py; idle = 0; }
		  vk3_lt_on = 0; vk3_vt_on = 0; vk3_mp_steps = 0;
		  if (pressed & 2) { click = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_CRO; vk3_mp_next = f + 6; return; }
		  if (pressed & 1) { click = 1; if (idle < 1 << 20) idle = 0; }
		  if (r->px >= 0 && idle == 0) { vk3_board_px = r->px; vk3_board_py = r->py; vk3_board_req = 1; }   /* (the game's thread puts it there: vk3_board_walk) */
		  if (idle < 1 << 20) idle++;
		  if (f < vk3_mp_next || vk3_board_req) return;
		  if (click) { click = 0; vk3_mp_from = f + 3; vk3_mp_until = f + 6; vk3_mp_bits = VB_CIR; vk3_mp_next = f + 9;
			  if (vk3_trace()) fprintf(stderr, "vk3 board: frame %llu: put down at %.0f,%.0f (pointer %d,%d)\n", (unsigned long long)f, vk3_board.x, vk3_board.y, r->px, r->py); }
		  return; } }
	if (!r->pointer || o || !vk3_ls.ok) vk3_hv.on = 0;
	if (r->pointer && !o && vk3_ls.ok) { vk3_mp_target = vk3_mp_click = -1; px_was = py_was = -2; vk3_list_frame(r, f, pressed, wheel); return; }
	{ /* (a list gone for a few frames -- the character making's races while the model changes -- keeps the click on its way: 2026-12-22 s2_en) */
	  static uint64_t gone, last; if (last + 2 < f) gone = 0; last = f; if (!vk3_lt_on || !r->pointer || o || pressed || wheel) gone = 0; else { if (!gone) gone = f + 1; if (f + 1 - gone < VK3_T(60)) return; gone = 0; } }
	if (vk3_lt_on && vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: list target dropped (pointer %d, list %d)\n", (unsigned long long)f, r->pointer, vk3_ls.ok);
	vk3_lt_on = 0;
	if (!r->pointer || !o) {
		vk3_mp_target = vk3_mp_click = -1; vk3_mp_steps = 0; px_was = py_was = -2;
		/* a menu not described yet, a dialogue, the title: the pointer is free all the same (no capture coming and going), a
		 * left click ○ (START at the title's "PRESS START BUTTON"), a right click × -- what the captured mouse did there */
		const uint32_t p = r->pointer ? pressed & 3 : 0;
		if (p && f >= vk3_mp_next) {
			const int title = vk3_title_wait && f + 1 <= vk3_title_wait + 2;
			vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = p & 1 ? (title ? VB_START : VB_CIR) : VB_CRO; vk3_mp_next = f + 6;
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: press 0x%x (no described menu)\n", (unsigned long long)f, vk3_mp_bits);
		}
		/* (kind P on a screen with no list under a help bar: the wheel is L / R while the help bar offers them, else ← / → -- the
		 * records' pages (p-rec2); down R / →) */
		else if (r->pointer && wheel && vk3_hb.live && f >= vk3_mp_next) {
			vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = vk3_hb.has[1] ? (wheel < 0 ? VB_R : VB_L) : (wheel < 0 ? VB_RIGHT : VB_LEFT); vk3_mp_next = f + 6;
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: wheel on a screen with no list: press 0x%x\n", (unsigned long long)f, vk3_mp_bits);
		}
		return;
	}
	const int moved = r->px != px_was || r->py != py_was; px_was = r->px; py_was = r->py;
	/* the camp's top */
	const uint32_t tab = RD32(o + 0xa8), row = RD32(o + 0xac), nrows = tab < 7 ? RD32(0x8156fde8 + 4 * tab) : 0;
	int hover = -1;
	if (r->px >= 0) for (uint32_t i = 0; i < nrows && i < 4; i++) if (vk3_mp_near(vk3_mp_node(o, RD32(0x8156fd48 + 4 * (tab * 4 + i))), r->px, r->py, 104.f, 15.f)) hover = (int)i;
	if (moved && hover >= 0) vk3_mp_target = hover;
	if (pressed & 1) {
		const int icon = hover >= 0 || r->px < 0 ? -1 : vk3_camp_icon_at(o, r->px, r->py);
		if (hover >= 0) { vk3_mp_target = vk3_mp_click = hover; }
		else if (vk3_mp_near(vk3_mp_node(o, 38), r->px, r->py, 20.f, 20.f)) { vk3_mp_steps = -1; vk3_mp_target = -1; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; }
		else if (vk3_mp_near(vk3_mp_node(o, 39), r->px, r->py, 20.f, 20.f)) { vk3_mp_steps = 1; vk3_mp_target = -1; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT; }
		else if (icon >= 0) {   /* an icon in the top row: as many tabs right (the row turns that way); the current one: nothing */
			vk3_mp_steps = icon > 0; vk3_tab_to = icon > 1 ? (int)((tab + (uint32_t)icon) % 7) : -1; vk3_tab_at = f; vk3_mp_target = -1; vk3_mp_steps_dir[0] = VB_LEFT; vk3_mp_steps_dir[1] = VB_RIGHT;
			if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: tab icon %d right of tab %u\n", (unsigned long long)f, icon, tab);
		}
	}
	if (wheel) { vk3_mp_steps = -wheel; vk3_mp_target = vk3_mp_click = -1; vk3_mp_steps_dir[0] = VB_UP; vk3_mp_steps_dir[1] = VB_DOWN; }
	if (pressed & 2) { vk3_mp_target = vk3_mp_click = -1; vk3_mp_steps = 0; vk3_mp_from = f; vk3_mp_until = f + 3; vk3_mp_bits = VB_CRO; vk3_mp_next = f + 6; }
	static uint64_t step_at; static uint32_t step_row;   /* (the next step once the game has moved its light, as in the lists) */
	if (step_at && f >= step_at + 3 && vk3_mp_next == step_at + 6 && row != step_row) vk3_mp_next = f;
	if (f < vk3_mp_next) return;
	uint32_t press = 0;
	if (vk3_mp_steps && vk3_mp_steps_dir[0] == VB_LEFT && !vk3_camp_rest(o)) { vk3_tab_at = f; return; }   /* (a tab step: the row at rest first) */
	if (vk3_mp_steps) { press = vk3_mp_steps_dir[vk3_mp_steps > 0]; vk3_mp_steps += vk3_mp_steps > 0 ? -1 : 1; }
	else if (vk3_mp_target >= 0 && (uint32_t)vk3_mp_target < nrows && (uint32_t)vk3_mp_target != row) { vk3_camp_tab = (int)tab; vk3_camp_to = vk3_mp_target; return; }
	else if (vk3_mp_target >= 0) { if (vk3_mp_click == vk3_mp_target && (uint32_t)vk3_mp_click == row) press = VB_CIR; vk3_mp_target = vk3_mp_click = -1; }
	if (press) {
		const int ud = (press & (VB_UP | VB_DOWN)) != 0; step_at = ud ? f : 0; step_row = row;
		vk3_mp_from = f; vk3_mp_until = f + (ud ? 2 : 3); vk3_mp_bits = press; vk3_mp_next = f + 6;
		if (vk3_trace()) fprintf(stderr, "vk3 ptr: frame %llu: press 0x%x (tab %u row %u, hover %d, target %d)\n", (unsigned long long)f, press, tab, row, hover, vk3_mp_target);
	}
}
int game_kbm_input(const WindowKbmRaw *r, uint32_t *b, uint8_t s[4]) {
	static int loaded; if (!loaded) { loaded = 1; vk3_kb_load(); }
	const uint64_t f = display_frames();
	static uint64_t last_f = ~0ull;
	static int was[K_N];                 /* held at the last frame (edges once a frame, however often the game reads) */
	static int edge[K_N];                /* pressed this frame */
	static int play_was = -1;
	static int lock_on;                  /* the lock-on toggled on */
	static uint64_t pulse_until[17], pulse_from[17]; static uint32_t pulse_bits[17];   /* timed presses: slots, auto-run, map, SELECT, a spell's release */
	static int chant_slot = -1, chant_key = -1, release_wait;   /* the slot (and key: -1 the wheel) that started the chant; a release asked before stage 1 */
	static int rel[K_N];                 /* let go this frame */
	static int wheel_q;                  /* target switches queued (+ next, - previous) */
	static uint64_t wheel_until, wheel_gap_until; static int wheel_dir;
	static uint64_t hero_down;           /* the frame the hero key went down (0: up) */
	const int play = vk3_in_play(f) && !vk3_tut.on && !vk3_card.on, talk = !play && vk3_talk_open();
	if (vk3_trace() && f != last_f && RD32(0x816a6360u) == 2) { static int w = -1; const int n = (int)(f - vk3_ctl_frame > 2) | vk3_menu_open << 1 | vk3_cam_lock << 2 | lock_on << 3 | talk << 4; if (n != w) fprintf(stderr, "vk3 lock: frame %llu: hero %s, menu %d, camera locked %d, ours %d, talk %d\n", (unsigned long long)f, n & 1 ? "busy" : "free", n >> 1 & 1, n >> 2 & 1, n >> 3 & 1, n >> 4); w = n; }
	vk3_move_keys(r, f, s);
	int held[K_N];
	static uint8_t wait_up[K_N];         /* down while a window of ours had the keys (the name window, the save dialog, F10): the game waits for it to be let go -- the Enter that
	                                      * closed the name window opened it again */
	for (int i = 0; i < K_N; i++) { const int d = vk3_held(r, i, f); if (r->blocked) wait_up[i] = 1; else if (!d) wait_up[i] = 0; held[i] = d && !wait_up[i]; }
	static uint32_t ptr_pressed_acc; static int wheel_acc;   /* clicks and notches from every read of a frame (the runtime hands each over once) */
	ptr_pressed_acc |= r->pressed; wheel_acc += r->wheel;
	{ static uint64_t tw; if (f != tw) { tw = f; wheel_acc += vk3_test_name("Wheel Up", f) - vk3_test_name("Wheel Down", f); } }   /* (test runs: RECOMP_VK3_KEYS names the wheel too, a notch a frame) */
	if (f != last_f) {   /* a new frame: the edges */
		for (int i = 0; i < K_N; i++) { edge[i] = held[i] && !was[i]; rel[i] = !held[i] && was[i]; was[i] = held[i]; }
		last_f = f;
		int wheel = wheel_acc; uint32_t pressed = ptr_pressed_acc; wheel_acc = 0; ptr_pressed_acc = 0;
		WindowKbmRaw sv_r; if (vk3_sv_on) {   /* (RECOMP_VK3_MENU_SURVEY: the survey's pointer and clicks stand for the mouse) */
			sv_r = *r; sv_r.pointer = 1; sv_r.px = vk3_sv_px; sv_r.py = vk3_sv_py; pressed |= vk3_sv_press; vk3_sv_press = 0; wheel += vk3_sv_wheel; vk3_sv_wheel = 0; r = &sv_r; }
		vk3_menu_ptr_frame(r, f, play ? 0 : pressed, play ? 0 : wheel);
		if (!play && window_menu_pointer_hint) window_menu_pointer_hint(vk3_ptr_art_load());   /* (out of play: the free pointer -- over a described menu the engine, elsewhere the clicks as before; drawn as the game's own cursor, wheels.c ptr_draw, the OS arrow if its picture is missing) */
		{ static int ptr_was; static int px_was = -2, py_was = -2;   /* the menu pointer in the log (RECOMP_VK3_KBM_TRACE=1) */
		  if (vk3_trace() && (r->pointer != ptr_was || pressed || wheel || (r->pointer && (r->px != px_was || r->py != py_was))))
			  fprintf(stderr, "vk3 ptr: frame %llu: %s %d,%d held %u pressed %u wheel %d\n", (unsigned long long)f, r->pointer ? "on" : "off", r->px, r->py, r->mouse, pressed, wheel);
		  ptr_was = r->pointer; px_was = r->px; py_was = r->py; }
		{ static uint32_t mouse_was; const int dev0 = vk3_kbm_dev;   /* the device in use: the last press (the key icons follow it) */
		  if ((r->mouse & ~mouse_was) || wheel) vk3_kbm_dev = 1;
		  for (int i = 0; i < K_N; i++) if (edge[i]) vk3_kbm_dev = vk3_kb[i].src == SRC_KEY ? 0 : 1;
		  mouse_was = r->mouse;
		  if (vk3_kbm_dev != dev0 && vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: the %s in use\n", (unsigned long long)f, vk3_kbm_dev ? "mouse" : "keyboard"); }
		{ static int talk_was = -1; if (talk != talk_was && vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: talk %s\n", (unsigned long long)f, talk ? "waits" : "none"); talk_was = talk; }
		if (play != play_was) { if (vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: %s\n", (unsigned long long)f, play ? "in play" : "menu / dialogue"); play_was = play; }
		if (RD32(0x816a6360u) != 2) lock_on = 0;   /* (the lock lasts until its key or the fight's end: not a menu, a card of help or a blow) */
		if (vk3_trace()) for (int i = 0; i < K_N; i++) if (edge[i]) fprintf(stderr, "vk3 kbm: frame %llu: %s (%s)\n", (unsigned long long)f, vk3_kdefs[i].name, play ? "play" : "menu");
		/* the wheel, the binding's way: notches queue target switches */
		const int locked = play && vk3_cam_lock && f - vk3_cam_at <= 2;
		if (wheel && play && !locked) vk3_zoom_wheel(wheel, f);   /* (no target held: the wheel is the camera's distance; it pushed the camera's stick before) */
		vk3_zoom_tick(f);
		if (!locked) wheel_q = 0;
		if (wheel && locked) for (int i = K_TGT_NEXT; i <= K_TGT_PREV; i++) if (vk3_kb[i].src == SRC_WHEEL && (wheel > 0) == (vk3_kb[i].code > 0)) wheel_q += i == K_TGT_NEXT ? 1 : -1;
		if (play) {
			static const uint32_t dirs[4] = {VB_UP, VB_RIGHT, VB_DOWN, VB_LEFT};
			int page2 = vk3_page2;   /* the slot page K_PAGE flipped to: 1-4 are slot 2's */
			if (edge[K_PAGE]) { page2 = !page2; if (vk3_trace()) fprintf(stderr, "vk3 kbm: slot page %d\n", page2 + 1); }
			if (vk3_kb[K_PAGE].src == SRC_NONE) page2 = 0;
			vk3_page2 = page2;
			int slot = -1;
			int slot_key = -1;
			for (int k0 = 0; k0 < 8; k0++) if (edge[K_S1 + k0]) { slot = k0 < 4 && page2 ? k0 + 4 : k0; slot_key = K_S1 + k0; }
			/* the command wheel (Q held): the 8 slots around, the game paused under it; its answer comes back here */
			const int took = window_wheel_take();   /* (-2: a wheel is up; -3: nothing; -1 backed out; else the pick) */
			if (took >= -1) {
				if (vk3_wheel_kind == 1 && took >= 0 && took < 8) slot = took;   /* (the wheel's items are the keys' order) */
				if (vk3_wheel_kind == 2 && took >= 0) vk3_hero_ask(took, f);
				if (vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: wheel %d answered %d\n", (unsigned long long)f, vk3_wheel_kind, took);
				vk3_wheel_kind = 0;
			}
			{ static const char *t; static int init; if (!init) { init = 1; t = getenv("RECOMP_VK3_HERO"); }   /* (test runs: RECOMP_VK3_HERO=<frame>:<place>,... -- the party wheel's pick) */
			  while (t && *t && strtoull(t, 0, 10) <= f) { const char *q = strchr(t, ':'); if (q) vk3_hero_ask(atoi(q + 1), f); t = strchr(t, ','); if (t) t++; } }
			if (edge[K_CMDS] && took != -2 && !vk3_wheel_kind) { vk3_cmd_hold_sc = vk3_kb[K_CMDS].src == SRC_KEY ? vk3_kb[K_CMDS].code : 0; vk3_cmd_req = 1; }   /* (the hook opens it) */

			/* a spell: the same slot key again (or, with vk3_chant_hold=1, letting it go) casts it -- at once if stage 1 is
			 * reached, else as soon as it is (the game itself ignores ○ before that) */
			if (vk3_chanting && chant_slot >= 0) {
				if (slot == chant_slot || (chant_key >= 0 && rel[chant_key] && settings_int("vk3_chant_hold", 0))) { release_wait = 1; slot = -1; }
			} else release_wait = 0;
			if (release_wait && vk3_chant_ready) {
				release_wait = 0; pulse_from[16] = f; pulse_until[16] = f + 3; pulse_bits[16] = VB_CIR;
				if (vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: spell released (slot %d)\n", (unsigned long long)f, chant_slot + 1);
			}
			if (slot >= 0) {
				const int k = slot; chant_slot = k; chant_key = slot_key; int p = k; pulse_from[p] = f + (k >= 4 ? 2 : 0); pulse_until[p] = pulse_from[p] + 3; pulse_bits[p] = dirs[k & 3];
				if (k >= 4) { pulse_from[8 + k - 4] = f; pulse_until[8 + k - 4] = f + 6; pulse_bits[8 + k - 4] = VB_L; }   /* slot 2: L held around the direction */
				if (vk3_trace()) fprintf(stderr, "vk3 kbm: frame %llu: slot key %d\n", (unsigned long long)f, k + 1);
				vk3_bar_used[k]++;
			}
			if (edge[K_AUTORUN]) vk3_run_req = f;   /* (on the console □ is held a second, as it is Boost too; our key is its own: at once -- the hero's hook) */
			if (edge[K_MAP]) vk3_map_req = 1;
			/* (the lock-on is a fight's: in the field R held only flipped the game's camera distance. There the key taps R: the camera behind the hero) */
			const int fight = RD32(0x816a6360u) == 2;
			if (!fight) { if (edge[K_LOCK]) { pulse_from[13] = f; pulse_until[13] = f + 3; pulse_bits[13] = VB_R; } }
			else if (edge[K_LOCK]) lock_on = !lock_on;
			/* Tab: a tap the next hero (SELECT); held, the party wheel (the hook opens it: it asks the game for the maxima) */
			static int hero_wheel_asked;
			if (edge[K_HERO] && !vk3_hero_busy) { hero_down = f; hero_wheel_asked = 0; }   /* (while a spell is read the game changes no hero: the key does nothing, nothing is kept for later -- the user, 2026-12-22) */
			if (vk3_hero_busy) hero_down = 0;
			if (held[K_HERO] && hero_down && !hero_wheel_asked && f - hero_down >= VK3_T(8) && !vk3_wheel_kind) {
				hero_wheel_asked = 1; vk3_hero_hold_sc = vk3_kb[K_HERO].src == SRC_KEY ? vk3_kb[K_HERO].code : 0; vk3_hero_req = 1;
			}
			if (!held[K_HERO] && hero_down) { if (!hero_wheel_asked) { pulse_from[15] = f; pulse_until[15] = f + 3; pulse_bits[15] = VB_SELECT; } hero_down = 0; }
			if (locked) for (int i = K_TGT_NEXT; i <= K_TGT_PREV; i++) if (vk3_kb[i].src != SRC_WHEEL && edge[i]) wheel_q += i == K_TGT_NEXT ? 1 : -1;
			if (f >= wheel_gap_until && wheel_q) { wheel_dir = wheel_q > 0 ? 1 : -1; wheel_q -= wheel_dir; wheel_until = f + VK3_T(4); wheel_gap_until = f + VK3_T(8); }
		} else { wheel_q = 0; hero_down = 0; vk3_cmd_req = vk3_hero_req = 0; }   /* (out of play: a wheel asked for is dropped) */
	}
	/* (Esc means what it meant when it went down: held a moment longer, it opened the camp and was "back" there too, or closed the
	 * options and was START after them) 1 in play, 2 START to a scene or the title, 3 back */
	static int esc; static uint64_t esc_f;
	if ((edge[K_MENU] || edge[K_BACK]) && esc_f != f) { esc_f = f;
		esc = play ? 1 : (vk3_event_mgr && RD32(vk3_event_mgr + 0x38) != 0 && (!vk3_menu_open || vk3_skip_on)) || (vk3_title_wait && f + 1 <= vk3_title_wait + 2) ? 2 : 3; }
	uint32_t v = 0;
	for (int p = 0; p < 17; p++) if (f >= pulse_from[p] && f < pulse_until[p]) v |= pulse_bits[p];
	if (play) {
		if (held[K_ATTACK] || held[K_ACT]) v |= VB_CIR;
		if (held[K_STRONG] || held[K_DETAIL]) v |= VB_TRI;
		if (held[K_DASH]) v |= VB_CRO;
		if (held[K_BOOST] || held[K_SQUARE]) v |= VB_SQU;
		if (held[K_MENU] && esc == 1) v |= VB_START;
		if (settings_int("vk3_lock_hold", 0) ? held[K_LOCK] && RD32(0x816a6360u) == 2 : lock_on) v |= VB_R;
		/* (a target held: the camera is the game's, and its stick picks the next target -- by the wheel or the keys, never by the mouse moving) */
		if (vk3_cam_lock && f - vk3_cam_at <= 2) { s[2] = s[3] = 128; if (f < wheel_until) s[2] = wheel_dir > 0 ? 255 : 0; }
		if (held[K_WALK] && (s[0] != 128 || s[1] != 128)) { s[0] = (uint8_t)(128 + ((int)s[0] - 128) * 45 / 100); s[1] = (uint8_t)(128 + ((int)s[1] - 128) * 45 / 100); }
	} else {
		/* ○: the click and Enter; Space and E too while a line of talk waits (not in the menus) */
		if (held[K_ATTACK] || held[K_OK] || (talk && (held[K_DASH] || held[K_ACT]))) v |= VB_CIR;
		/* a scene the script lets the player skip (the event manager's skip prompt exists: SetSkipNextEvent / SetSkipNextMap,
		 * gone at ClearSkipState): Esc is START there, the game's skip -- else Esc is × (back) (found 2026-12-15: with
		 * Esc only ever ×, a keyboard could not skip a scene at all) */
		/* (the game leaves the prompt's object there after the scene: with a menu open Esc is ×, unless the prompt itself shows -- in the
		 * options Esc did nothing, the user 2026-12-22) */
		const int skippable = esc == 2;
		/* the title's "PRESS START BUTTON": confirm or Esc is START there */
		const int title = vk3_title_wait && f + 1 <= vk3_title_wait + 2;
		/* "back" on the menu key (Esc, by default): the menu key's START wins where it is START (a skippable scene, the title) */
		const int back_is_menu = vk3_kb[K_BACK].src == vk3_kb[K_MENU].src && vk3_kb[K_BACK].code == vk3_kb[K_MENU].code;
		if (held[K_STRONG] || (held[K_BACK] && !(back_is_menu && (skippable || title || esc != 3))) || (held[K_MENU] && esc == 3)) v |= VB_CRO;
		if (held[K_MENU] && skippable) v |= VB_START;
		if (title && (held[K_ATTACK] || held[K_OK] || held[K_DASH] || held[K_ACT])) v |= VB_START;
		if (held[K_DETAIL]) v |= VB_TRI;
		if (held[K_SQUARE]) v |= VB_SQU;
		if (held[K_TAB_L]) v |= VB_L;
		if (held[K_TAB_R]) v |= VB_R;
		if (held[K_HERO]) v |= VB_SELECT;
		if (held[K_UP]) v |= VB_UP;
		if (held[K_DOWN]) v |= VB_DOWN;
		if (held[K_LEFT]) v |= VB_LEFT;
		if (held[K_RIGHT]) v |= VB_RIGHT;
	}
	/* E is both "action" (○ in play and talk) and "tab right" (R in menus) by default: in talk the page turn wins (2026-12-16,
	 * talk1: the tab won there too, so E never turned a page); in the menus E is only the tab */
	if (talk && held[K_ACT] && vk3_kb[K_TAB_R].src == vk3_kb[K_ACT].src && vk3_kb[K_TAB_R].code == vk3_kb[K_ACT].code) v &= ~VB_R;
	if (!play && f >= vk3_mp_from && f < vk3_mp_until) v |= vk3_mp_bits;   /* (the menu pointer's press) */
	if (vk3_sw_bits && f <= vk3_sw_until) v |= vk3_sw_bits;   /* (the sweep's keys, vk3_sweep.h) */
	*b |= v;
	return 1;
}

/* ---- the gamepad's extra actions (runtime patch 0032; the user, 2026-12-25): the original controls stay whole, and what the PC version
 * adds can be put on any button in F10 -> Controls, nothing by default. ---- */
int window_kbm_active(void);
enum { PX_CMDS, PX_PARTY, PX_LOCK, PX_MAP, PX_RUN, PX_N };
static const char *const vk3_px[PX_N][2] = {{"Command wheel", "vk3_pad_commands"}, {"Party wheel", "vk3_pad_party"}, {"Target lock", "vk3_pad_lock"}, {"Map", "vk3_pad_map"}, {"Auto-run", "vk3_pad_autorun"}};
int game_pad_action_count(void) { return PX_N; }
const char *game_pad_action_label(int i) { return i >= 0 && i < PX_N ? vk3_px[i][0] : ""; }
const char *game_pad_action_setting(int i) { return i >= 0 && i < PX_N ? vk3_px[i][1] : ""; }
/* the F10 menu's Controls page (runtime patch 0032): every control by what it is for, the key and the pad's button side by side
 * (the user, 2026-12-25: gameplay and extras were mixed). pad: PADB_ (runtime pad_bind.h), 100 + PX_ an extra action, 105 the fast-forward */
typedef struct { const char *group, *label, *help, *key, *key_text; int pad, pad2; const char *pad_text; } GameCtlRow;
static const GameCtlRow vk3_ctl_rows[] = {
	{"Combat", "Weak attack", "", "vk3_bind_attack", NULL, 1, -1, NULL},
	{"Combat", "Strong attack, parry, guard", "Which one it is depends on the weapon.", "vk3_bind_strong", NULL, 3, -1, NULL},
	{"Combat", "Dash", "", "vk3_bind_dash", NULL, 0, -1, NULL},
	{"Combat", "Boost", "When the Boost gauge is full.", "vk3_bind_boost", NULL, 2, -1, NULL},
	{"Combat", "Lock on", "Keyboard and mouse: press or hold, by Target lock on the Extras page. Controller: locked while the button is held, as on the Vita.", "vk3_bind_lock", NULL, 13, -1, NULL},
	{"Combat", "Lock on, one press", "For the controller: one press locks the target, the next lets it go.", NULL, "Same key", 102, -1, NULL},
	{"Combat", "Next target", "While locked on.", "vk3_bind_target_next", NULL, -1, -1, "Right stick"},
	{"Combat", "Previous target", "While locked on.", "vk3_bind_target_prev", NULL, -1, -1, "Right stick"},
	{"Moving and camera", "Move forward", "", "bind_move_up", NULL, -1, -1, "Left stick"},
	{"Moving and camera", "Move back", "", "bind_move_down", NULL, -1, -1, "Left stick"},
	{"Moving and camera", "Move left", "", "bind_move_left", NULL, -1, -1, "Left stick"},
	{"Moving and camera", "Move right", "", "bind_move_right", NULL, -1, -1, "Left stick"},
	{"Moving and camera", "Walk (hold)", "", "vk3_bind_walk", NULL, -1, -1, "Tilt the left stick a little"},
	{"Moving and camera", "Auto-run", "On the Vita: hold Square.", "vk3_bind_autorun", NULL, 104, -1, NULL},
	{"Moving and camera", "Camera", "", NULL, "Mouse", -1, -1, "Right stick"},
	{"Moving and camera", "Talk, open, pick up", "", "vk3_bind_action", NULL, 1, -1, NULL},
	{"Moving and camera", "Second action (give, details)", "", "vk3_bind_detail", NULL, 3, -1, NULL},
	{"Moving and camera", "Map", "", "vk3_bind_map", NULL, 103, -1, NULL},
	{"Moving and camera", "Fast-forward", "Its speed and how the key works are on the Extras page.", "speed_key", NULL, 105, -1, NULL},
	{"Commands and party", "Command wheel", "All eight commands at once. Controller: hold the button, point with either stick and let go; or tap it, point and press it again. The stick clicks are free for this.", "vk3_bind_commands", NULL, 100, -1, NULL},
	{"Commands and party", "Party wheel", "Take control of any member of the party. Controller: hold the button, point with either stick and let go; or tap it, point and press it again. The stick clicks are free for this.", NULL, "Hold the next hero key", 101, -1, NULL},
	{"Commands and party", "Next hero", "", "vk3_bind_hero", NULL, 5, -1, NULL},
	{"Commands and party", "Set 1: up", "", "vk3_bind_slot1", NULL, 6, -1, NULL},
	{"Commands and party", "Set 1: right", "", "vk3_bind_slot2", NULL, 9, -1, NULL},
	{"Commands and party", "Set 1: down", "", "vk3_bind_slot3", NULL, 7, -1, NULL},
	{"Commands and party", "Set 1: left", "", "vk3_bind_slot4", NULL, 8, -1, NULL},
	{"Commands and party", "Set 2: up", "", "vk3_bind_slot5", NULL, 12, 6, NULL},
	{"Commands and party", "Set 2: right", "", "vk3_bind_slot6", NULL, 12, 9, NULL},
	{"Commands and party", "Set 2: down", "", "vk3_bind_slot7", NULL, 12, 7, NULL},
	{"Commands and party", "Set 2: left", "", "vk3_bind_slot8", NULL, 12, 8, NULL},
	{"Menus", "Camp menu", "", "vk3_bind_menu", NULL, 4, -1, NULL},
	{"Menus", "Confirm", "", "vk3_bind_ok", NULL, 1, -1, NULL},
	{"Menus", "Back", "", "vk3_bind_back", NULL, 0, -1, NULL},
	{"Menus", "Extra menu action", "What it does, the bar at the bottom of each menu says.", "vk3_bind_square", NULL, 2, -1, NULL},
	{"Menus", "Previous tab", "", "vk3_bind_tab_left", NULL, 12, -1, NULL},
	{"Menus", "Next tab", "", "vk3_bind_tab_right", NULL, 13, -1, NULL},
	{"Menus", "Up", "", "vk3_bind_up", NULL, 6, -1, NULL},
	{"Menus", "Down", "", "vk3_bind_down", NULL, 7, -1, NULL},
	{"Menus", "Left", "", "vk3_bind_left", NULL, 8, -1, NULL},
	{"Menus", "Right", "", "vk3_bind_right", NULL, 9, -1, NULL},
	{NULL, "Touch screen", "For the parts of the game played on the touch screen. Controller: hold the button, move the cursor with a stick, touch with the Back button.", NULL, "Mouse", 14, -1, NULL},
};
const GameCtlRow *game_control_rows(int *n) { *n = (int)(sizeof vk3_ctl_rows / sizeof vk3_ctl_rows[0]); return vk3_ctl_rows; }
int game_kbm_option_running(int i) { return i == 4 ? vk3_ja : -1; }   /* the language: read as the game starts (runtime patch 0034 asks to restart) */
int game_kbm_option_page(int i) { return i == 3 ? 1 : i == 4 ? 2 : 0; }   /* Button prompts: on the Controls page; Game language: on its own */
void game_pad_input(uint32_t held, uint32_t pressed, uint32_t *b, uint8_t s[4]) {
	(void)s;
	const uint64_t f = display_frames(); const int play = vk3_in_play(f) && !vk3_tut.on && !vk3_card.on, fight = RD32(0x816a6360u) == 2;
	static int lock; static uint64_t from[3], until[3]; static uint32_t bits[3];   /* timed presses: the slot's direction, its L, the camera's R */
	{ static const char *t; static int init; if (!init) { init = 1; t = getenv("RECOMP_VK3_PAD_ACTION"); }   /* (test runs without a window: <frame>:<action>,...) */
	  while (t && *t && strtoull(t, 0, 10) <= f) { const char *q = strchr(t, ':'); if (q) pressed |= 1u << atoi(q + 1); t = strchr(t, ','); if (t) t++; } }
	if (!fight) lock = 0;
	if (play) {
		if (vk3_wheel_kind && !window_kbm_active()) {   /* the wheel's answer (with keyboard and mouse in use, game_kbm_input takes it) */
			const int took = window_wheel_take();
			if (took >= -1) {
				if (vk3_wheel_kind == 1 && took >= 0 && took < 8) {   /* slot 1-4: the D-pad; 5-8: L held around it */
					static const uint32_t dirs[4] = {VB_UP, VB_RIGHT, VB_DOWN, VB_LEFT}; const int two = took >= 4;
					from[0] = f + (two ? 2 : 0); until[0] = from[0] + 3; bits[0] = dirs[took & 3];
					if (two) { from[1] = f; until[1] = f + 6; bits[1] = VB_L; }
				}
				if (vk3_wheel_kind == 2 && took >= 0) vk3_hero_ask(took, f);
				if (vk3_trace()) fprintf(stderr, "vk3 pad: frame %llu: wheel %d answered %d\n", (unsigned long long)f, vk3_wheel_kind, took);
				vk3_wheel_kind = 0; pressed = 0;
			}
		}
		if (pressed && vk3_trace()) fprintf(stderr, "vk3 pad: frame %llu: extra actions %x\n", (unsigned long long)f, pressed);
		if (!vk3_wheel_kind) {
			if (pressed >> PX_CMDS & 1) { vk3_cmd_hold_sc = -1 - PX_CMDS; vk3_cmd_req = 1; }
			else if (pressed >> PX_PARTY & 1 && !vk3_hero_busy) { vk3_hero_hold_sc = -1 - PX_PARTY; vk3_hero_req = 1; }
		}
		if (pressed >> PX_MAP & 1) vk3_map_req = 1;
		{ static uint32_t was; const uint32_t two = *b & (VB_L | 0x8000u); if (two == (VB_L | 0x8000u) && was != two && !fight && !window_kbm_active()) vk3_map_req = 2; was = two; }
		if (pressed >> PX_RUN & 1) vk3_run_req = f;
		if (pressed >> PX_LOCK & 1) { if (fight) lock = !lock; else { from[2] = f; until[2] = f + 3; bits[2] = VB_R; } }
	} else if (!window_kbm_active() && !vk3_wheel_kind) vk3_cmd_req = vk3_hero_req = 0;
	for (int i = 0; i < 3; i++) if (f >= from[i] && f < until[i]) *b |= bits[i];
	if (play && fight && (settings_int("vk3_lock_hold", 0) ? held >> PX_LOCK & 1 : lock)) *b |= VB_R;
}

/* ---- Key icons (stage 3): keyicons.c redraws the menus' help bar atlas with the keys bound here, for the device in use ---- */
void vk3_keyicons_tick(int device, int gen);   /* keyicons.c: 0 keyboard, 1 mouse, 2 gamepad; gen: the bindings' */
void vk3_tutorial_open(int id, int device, int gen); void vk3_tutorial_tick(int on, int device, int gen);   /* vk3_tutorial.h (in keyicons.c): the tutorial pictures */
float vk3_keyicons_shift(int slot);            /* keyicons.c: how far slot's label moves right (points) */
int vk3_keyicons_text(int cell, int *width, int *yoff);   /* keyicons.c: an in-text icon's width and y offset now (0: the game's) */
int settings_str_c(const char *key, const char *def, char *buf, int n) { settings_str(key, def, buf, n); return 1; }   /* (for keyicons.c) */
int window_kbm_active(void);                   /* runtime window.c: keyboard and mouse in use (else the controller) */
/* a help bar label's width in the game font's units (its advances: FontBase's 36 px cells), 0 for "" (wheels.c's font) */
typedef struct { unsigned code; int page, x, y, w, h; float lsb, top, adv; } Vk3Glyph;   /* = runtime game_art.h OverlayGlyph */
int vk3_font_get(const Vk3Glyph **g, int *n, const unsigned char **pages);
static float vk3_text_adv(const char *s) {
	const Vk3Glyph *g; int n; const unsigned char *pages;
	if (!s || !vk3_font_get(&g, &n, &pages)) return 0;
	float w = 0;
	for (const unsigned char *p = (const unsigned char *)s; *p;) {
		unsigned c = *p, len = 1;
		if (c >= 0xf0) { c &= 7; len = 4; } else if (c >= 0xe0) { c &= 15; len = 3; } else if (c >= 0xc0) { c &= 31; len = 2; }
		for (unsigned k = 1; k < len && p[k]; k++) c = c << 6 | (p[k] & 63u);
		p += len;
		for (int i = 0; i < n; i++) if (g[i].code == c) { w += g[i].adv; break; }
	}
	return w;
}
/* RECOMP_VK3_BAR_TABLE=1: every help bar of the game (DAT_8162bd60: 88 bars x 7 label pointers) with its labels' widths */
static void vk3_bar_table_dump(void) {
	for (uint32_t b = 0; b < 88; b++) for (uint32_t i = 0; i < 7; i++) {
		const uint32_t sp = RD32(0x8162bd60 + b * 0x1c + 4 * i);
		const char *s = sp ? (const char *)G(sp) : "";
		if (*s) fprintf(stderr, "vk3 bartab: %u %u %.1f %s\n", b, i, (double)vk3_text_adv(s), s);
	}
}
/* the help bar's label nodes seen (recomp_hook_vk3_helpbar): the x the game gave, the x we set, its y, its slot */
static struct { uint32_t node; float base, ours, y, sbase, sours, adv, plate; int slot; } vk3_lab[64]; static int vk3_nlab;

/* a label where its keys leave it room: moved right by the keys' push, and squeezed (its x scale, +0x30) when its text
 * then runs past its plate's end -- the room: the plate's x - the game's label x - 2.25 points (measured on the camp bar,
 * 2026-12-15: the text starts 8.5 left of the label's x, the plate's slanted end 7.75 left of the plate's x at the text's
 * top, a 3 point margin); the text's width: its advances x its scale x 0.5 (FontBase's 36 px cells at 18 points) */
static void vk3_lab_place(int j) {
	const uint32_t ln = vk3_lab[j].node; const float shift = vk3_keyicons_shift(vk3_lab[j].slot);
	const float x = vk3_lab[j].base + shift, room = vk3_lab[j].plate - vk3_lab[j].base - 2.25f - shift, w = vk3_lab[j].adv * vk3_lab[j].sbase * 0.5f;
	float sx = vk3_lab[j].sbase;
	if (vk3_lab[j].plate > 0 && w > room) sx = room > 4 ? vk3_lab[j].sbase * room / w : vk3_lab[j].sbase * 0.3f;
	if (sx < vk3_lab[j].sbase * 0.3f) sx = vk3_lab[j].sbase * 0.3f;
	int dirty = 0;
	if (rdf(ln + 0x18) != x) { memcpy(G(ln + 0x18), &x, 4); dirty = 1; }
	if (rdf(ln + 0x30) != sx) { memcpy(G(ln + 0x30), &sx, 4); dirty = 1; }
	if (dirty) *(uint8_t *)G(ln + 0x9c) = 1;
	vk3_lab[j].ours = x; vk3_lab[j].sours = sx;
}
/* a binding by its action's name, as the player set it (keyicons.c) */
const char *vk3_bind_by_name(const char *action, char *buf, size_t n) {
	for (int k = 0; k < K_N; k++) if (!strcmp(vk3_kdefs[k].name, action)) { vk3_bind_name(k, buf, n); return buf; }
	return "";
}
/* the device the player last used: keyboard and mouse vs the controller is the runtime's call; between those two, the
 * last press (game_kbm_input). Test runs: RECOMP_VK3_DEVICE=keyboard|mouse|gamepad fixes it, or "frame:device,..." from
 * those frames on (display_frames). */
static int vk3_dev_name(const char *e) { return !strncmp(e, "mouse", 5) ? 1 : !strncmp(e, "gamepad", 7) ? 2 : !strncmp(e, "keyboard", 8) ? 0 : -1; }
static int vk3_device(void) {
	const char *e = getenv("RECOMP_VK3_DEVICE");
	if (e && *e) {
		if (*e < '0' || *e > '9') { const int d = vk3_dev_name(e); if (d >= 0) return d; }
		int d = -1; const uint64_t f = display_frames();
		for (const char *p = e; *p; p += strcspn(p, ",") + (p[strcspn(p, ",")] != 0)) { const char *c = strchr(p, ':'); if (c && strtoull(p, 0, 10) <= f) d = vk3_dev_name(c + 1); }
		if (d >= 0) return d;
	}
	static int force = -1; if (force < 0) { const char *v = getenv("RECOMP_KBM_FORCE"); force = v && *v == '1'; }
	return window_kbm_active() || force ? vk3_kbm_dev : 2;
}
/* whose buttons the prompts show: the device in use, or the player's choice (F10 -> Controls, vk3_icons: 0 automatic, 1 keyboard
 * and mouse, 2 PlayStation, 3 Xbox, 4 Nintendo). With a gamepad, automatic is the pad's own kind (runtime patch 0031) */
int window_pad_family(void) __attribute__((weak)); void vk3_keyicons_pad_family(int fam); unsigned long long vk3_keyicons_pad_hash(unsigned long long h);
static int vk3_icon_set;
static int vk3_icon_device(void) { const int d = vk3_device(); return vk3_icon_set == 1 ? (d == 2 ? vk3_kbm_dev : d) : vk3_icon_set ? 2 : d; }
/* each frame: the device, and every half second the bindings as the settings hold them now -- the F10 menu's Change calls
 * game_kbm_reload, but any other way a setting changes (the shared settings file, a test's RECOMP_SETTINGS_SWITCH) shows too */
static void vk3_keyicons(void) {
	static uint64_t next; const uint64_t f = display_frames();
	if (f >= next) {
		next = f + 30;
		vk3_icon_set = settings_int("vk3_icons", 0); if (vk3_icon_set < 0 || vk3_icon_set > 4) vk3_icon_set = 0;
		vk3_keyicons_pad_family(vk3_icon_set == 2 ? 0 : vk3_icon_set == 3 ? 1 : vk3_icon_set == 4 ? 3 : window_pad_family ? window_pad_family() : 0);
		static uint64_t last; uint64_t h = vk3_keyicons_pad_hash(1469598103934665603ull); char buf[48];
		for (int k = 0; k < K_N; k++) { vk3_bind_name(k, buf, sizeof buf); for (const char *q = buf; ; q++) { h = (h ^ (unsigned char)*q) * 1099511628211ull; if (!*q) break; } }
		if (last && h != last) { vk3_kb_load(); vk3_kgen++; fprintf(stderr, "vk3 keys: the bindings changed (frame %llu)\n", (unsigned long long)f); }
		last = h;
	}
	static int tab_done; if (!tab_done) { tab_done = 1; if (getenv("RECOMP_VK3_BAR_TABLE")) vk3_bar_table_dump(); }
	{ void vk3_keyicons_play(int on); const int on = vk3_in_play(f) && !vk3_tut.on && !vk3_card.on; vk3_keyicons_play(on);
	  static int was = -1; if (on != was) { was = on; if (vk3_trace()) fprintf(stderr, "vk3 keys: frame %llu: the text's circle is the %s\n", (unsigned long long)f, on ? "attack's key" : "confirm key"); } }
	vk3_keyicons_tick(vk3_icon_device(), vk3_kgen);
	vk3_tutorial_tick(vk3_tut.on, vk3_icon_device(), vk3_kgen);
	/* the in-text icons' table (0x815883dc, 16 bytes an entry: tag, cell, width, y offset): the keys' widths, or the game's */
	{ static uint32_t orig[11][2]; static int saved;
	  if (!saved) { saved = 1; for (int i = 0; i < 11; i++) { orig[i][0] = RD32(0x815883dc + 16 * i + 8); orig[i][1] = RD32(0x815883dc + 16 * i + 12); } }
	  for (int i = 0; i < 11; i++) {
		  const uint32_t cell = RD32(0x815883dc + 16 * i + 4); int w, y;
		  const uint32_t want_w = cell < 11 && vk3_keyicons_text((int)cell, &w, &y) ? (uint32_t)w : orig[i][0], want_y = cell < 11 && vk3_keyicons_text((int)cell, &w, &y) ? (uint32_t)y : orig[i][1];
		  if (RD32(0x815883dc + 16 * i + 8) != want_w) WR32(0x815883dc + 16 * i + 8, want_w);
		  if (RD32(0x815883dc + 16 * i + 12) != want_y) WR32(0x815883dc + 16 * i + 12, want_y);
	  } }
	/* the shifts changed (another device, other keys) with a menu up: its labels move now, not at its next fill -- each one
	 * only while it is still where we put it (x and y as we left them: a node gone and its memory reused is left alone) */
	float sig = 0; for (int i = 0; i < 7; i++) sig = sig * 1.37f + vk3_keyicons_shift(i);
	static float last_sig = -1;
	if (sig != last_sig) {
		last_sig = sig;
		for (int j = 0; j < vk3_nlab; j++) {
			const uint32_t ln = vk3_lab[j].node;
			if (rdf(ln + 0x18) != vk3_lab[j].ours || rdf(ln + 0x1c) != vk3_lab[j].y || rdf(ln + 0x30) != vk3_lab[j].sours) continue;
			vk3_lab_place(j);
		}
	}
}

/* ---- fn_8121f56a(tutorials, id): the game opens a tutorial -- its pictures drawn in English first (vk3_tutorial.h) */
void recomp_hook_vk3_tutorial(Cpu *c) { vk3_keyicons(); vk3_tutorial_open((int)c->r[1], vk3_icon_device(), vk3_kgen); }

/* ---- The help bar: fn_8118eebe(menu, bar) fills the 7-slot help bar at the bottom of the menus; slot i's plate is node
 * table[DAT_8157d67c[i]], its label node table[DAT_8157d698[i]] (table: the menu's fn_8100978e(menu, 0) + 0x10c). A
 * node's +0x18 / +0x1c: its x / y (floats, the 960x544 layout), +0x9c a byte: redraw it. Each label moves right by what its
 * keys need past the Vita icon's room (keyicons.c), from the x the game gave it (kept per node: a value not ours is the
 * game's new one). RECOMP_VK3_BAR_PROBE=1 prints those nodes' first 0x140 bytes (as floats) once per menu. */
void recomp_hook_vk3_helpbar(Cpu *c) {
	static int probe = -1; if (probe < 0) probe = getenv("RECOMP_VK3_BAR_PROBE") != 0;
	const uint32_t menu = c->r[0], bar = c->r[1];
	const uint32_t obj = guest_call(c, 0x8100978f, menu, 0), tab = obj ? RD32(obj + 0x10c) : 0;
	if (!tab) return;
	vk3_keyicons();
	vk3_bar_menu = menu;
	memset(vk3_hb.lab, 0, sizeof vk3_hb.lab); memset(vk3_hb.has, 0, sizeof vk3_hb.has);
	for (int i = 0; i < 7; i++) {
		const uint32_t ln = RD32(tab + 4 * RD32(0x8157d698 + 4 * i)), pn = RD32(tab + 4 * RD32(0x8157d67c + 4 * i));
		if (!ln) continue;
		int j = 0; while (j < vk3_nlab && vk3_lab[j].node != ln) j++;
		const float x = rdf(ln + 0x18), sx = rdf(ln + 0x30);
		if (j == vk3_nlab) { if (vk3_nlab == 64) { vk3_nlab = 0; j = 0; } vk3_lab[j].node = ln; vk3_lab[j].base = vk3_lab[j].ours = x; vk3_lab[j].sbase = vk3_lab[j].sours = sx; vk3_nlab++; }
		if (x != vk3_lab[j].ours) vk3_lab[j].base = x;      /* the game moved it since */
		if (sx != vk3_lab[j].sours) vk3_lab[j].sbase = sx;  /* or scaled it */
		const uint32_t sp = bar < 88 ? RD32(0x8162bd60 + bar * 0x1c + 4 * (uint32_t)i) : 0;   /* the text this fill gives it */
		vk3_lab[j].slot = i; vk3_lab[j].y = rdf(ln + 0x1c); vk3_lab[j].adv = sp ? vk3_text_adv((const char *)G(sp)) : 0;
		vk3_lab[j].plate = pn ? rdf(pn + 0x18) : 0;
		vk3_lab_place(j);
		vk3_hb.lab[i] = ln; vk3_hb.plate[i] = vk3_lab[j].plate; vk3_hb.y = vk3_lab[j].y;
		vk3_hb.has[i] = sp && *(const char *)G(sp);
	}
	vk3_hb.sig = vk3_menu_stack_sig(c);
	if (vk3_trace()) { fprintf(stderr, "vk3 bar: frame %llu: menu 0x%x bar %u y %.1f, plates", (unsigned long long)display_frames(), menu, bar, vk3_hb.y);
		for (int i = 0; i < 7; i++) fprintf(stderr, " %.1f%s", vk3_hb.plate[i], vk3_hb.has[i] ? "*" : ""); fprintf(stderr, "\n"); }
	static uint32_t seen[16]; static int nseen;
	int known = 0; for (int i = 0; i < nseen; i++) if (seen[i] == menu) known = 1;
	if (probe && !known && nseen < 16) {
		seen[nseen++] = menu;
		for (int i = 0; i < 7; i++) {
			const uint32_t pn = RD32(tab + 4 * RD32(0x8157d67c + 4 * i)), ln = RD32(tab + 4 * RD32(0x8157d698 + 4 * i));
			for (int k = 0; k < 2; k++) {
				const uint32_t n = k ? ln : pn;
				fprintf(stderr, "vk3 bar: menu %#x bar %u slot %d %s %#x:", menu, bar, i, k ? "label" : "plate", n);
				for (uint32_t o = 0; n && o < 0x140; o += 4) {
					const float f = rdf(n + o); const uint32_t w = RD32(n + o);
					if (w && f > -4000 && f < 4000 && (f > 0.001f || f < -0.001f)) fprintf(stderr, " %x=%g", o, (double)f); else if (w) fprintf(stderr, " %x=#%x", o, w);
				}
				fprintf(stderr, "\n");
			}
		}
	}
}

/* ---- The battle HUD's command cross (006 #353-357): it pops up under the hero for a moment after a command is used.
 * fn_8104bcbe(hud) labels it each frame from the set at hud+0xb4 (0: set 1, 1: set 2 -- fn_8106d2c8(slots, set, entry));
 * the game shows set 2 only while L is held, else set 1 (2026-12-16, cross1: after F1 the cross came back as set 1 with
 * F1-F4 on it, when its keys followed the last set pressed). So its keys follow the set it shows. */
/* ---- the battle bar (wheels.c draws it, over the picture, keyboard and mouse only): both command sets at once, 1-4 and
 * F1-F4 (the game's own cross only pops up for a moment after a command). Shown while the game's battle HUD runs and the
 * hero is in play; filled here, on the game's thread, each frame: the slots refilled from the game's data when what is
 * on them, the hero or the bindings change; the SP each frame. Two buffers, the drawing reads the one published. */
Vk3BarSnap vk3_bar_snap[2]; volatile int vk3_bar_cur;
static void vk3_bar_tick(void) {
	const uint64_t f = display_frames();
	const Vk3BarSnap *o = &vk3_bar_snap[vk3_bar_cur]; Vk3BarSnap *s = &vk3_bar_snap[vk3_bar_cur ^ 1];
	static uint64_t on_since;   /* (all of it 10 frames in a row: a town runs the HUD a few frames on arrival, the hero in play at the last) */
	const int now_on = vk3_data && vk3_hud_at && f + 1 - vk3_hud_at <= 3 && vk3_in_play(f) && vk3_device() != 2;
	if (!now_on) on_since = 0; else if (!on_since) on_since = f;
	const int on = now_on && f - on_since >= VK3_T(10);
	static uint32_t raw[17]; static int gen = -1; uint32_t now[17] = {0}; now[16] = vk3_data;
	for (int k = 0; k < 8 && vk3_data; k++) { const uint32_t e = vk3_data + 0xf8 + (uint32_t)(k / 4) * 0x30 + (uint32_t)vk3_dir_entry[k & 3] * 0xc; now[2 * k] = RD32(e); now[2 * k + 1] = RD32(e + 4); }
	const int refill = on && (memcmp(now, raw, sizeof now) || gen != vk3_kgen);
	if (on == o->on && !refill && (!on || (int)RD32(vk3_data + 4) == o->sp) && vk3_page2 == o->page2 && !memcmp(vk3_bar_used, o->used, sizeof o->used)) return;
	memcpy(s, o, sizeof *s);
	s->on = on; s->page2 = vk3_page2; memcpy(s->used, vk3_bar_used, sizeof s->used);
	if (on) {
		s->sp = (int)RD32(vk3_data + 4);
		if (refill) {
			memcpy(raw, now, sizeof raw); gen = vk3_kgen;
			for (int k = 0; k < 8; k++) { vk3_fill_cmd(k, &s->c[k]); vk3_bind_name(K_S1 + k, s->key[k], sizeof s->key[k]); }
			{ const char *e = getenv("RECOMP_VK3_BAR_NAMES");   /* test runs: "slot:name|slot:name" (1..8) -- long names on the bar */
			  for (const char *q = e; q && *q; ) { const int k = atoi(q) - 1; const char *col = strchr(q, ':'), *end = strchr(q, '|'); if (!col) break;
				  if (k >= 0 && k < 8) { const int n = (int)((end ? end : col + strlen(col)) - col - 1); snprintf(s->c[k].name, sizeof s->c[k].name, "%.*s", n, col + 1); for (char *u = s->c[k].name; *u; u++) if (*u == '_') *u = ' '; if (!s->c[k].kind) s->c[k].kind = VK3C_ORDER; }
				  q = end ? end + 1 : col + strlen(col); } }
			for (int k = 0; k < 4; k++) vk3_bind_name(K_S1 + k, s->key14[k], sizeof s->key14[k]);
			if (vk3_trace()) fprintf(stderr, "vk3 bar: frame %llu: filled (%s | %s | %s | %s || %s | %s | %s | %s)\n", (unsigned long long)f, s->c[0].name, s->c[1].name, s->c[2].name, s->c[3].name, s->c[4].name, s->c[5].name, s->c[6].name, s->c[7].name);
		}
	}
	if (on != o->on && vk3_trace()) fprintf(stderr, "vk3 bar: frame %llu: %s\n", (unsigned long long)f, on ? "shown" : "hidden");
	vk3_bar_cur ^= 1;
}
/* While the battle bar is up, the game's own command cross (it pops up under the hero for a moment after a command) is
 * not drawn: right after the game has set its pictures and labels for the frame (fn_8104bcbe, then 0x8104c254) each of
 * the cross's 37 layout nodes (layer 0 of the HUD object, fn_8104bb3c sets them up) gets its hidden bit (+0x10, bit 4: the
 * game's own, set by the node's vtable +8); at the next frame's fn_8104bcbe they get their own state back before the game
 * looks at them. The game's timers and its "command in use" are never touched. */
static struct { int n; uint32_t node[37], flags[37]; } vk3_xhide;
static void vk3_cross_restore(void) {
	for (int i = 0; i < vk3_xhide.n; i++) if (RD32(vk3_xhide.node[i] + 0x10) == (vk3_xhide.flags[i] | 0x10u)) WR32(vk3_xhide.node[i] + 0x10, vk3_xhide.flags[i]);
	vk3_xhide.n = 0;
}
void recomp_ihook_vk3_hud_after(Cpu *c, int reg) {
	(void)reg;
	vk3_cross_restore();
	if (!vk3_bar_snap[vk3_bar_cur].on || RD32(c->r[0]) != 0x8160a5a8u) return;
	const uint32_t lo = guest_call(c, 0x8100978f, c->r[0], 0), lt = lo >= 0x81000000u ? RD32(lo + 0x10c) : 0;
	if (lt < 0x81000000u) return;
	for (int i = 0; i < 37; i++) {
		const uint32_t nd = RD32(lt + 4u * (uint32_t)i); if (nd < 0x81000000u) continue;
		const uint32_t fl = RD32(nd + 0x10); if (fl & 0x10u) continue;
		vk3_xhide.node[vk3_xhide.n] = nd; vk3_xhide.flags[vk3_xhide.n] = fl; vk3_xhide.n++; WR32(nd + 0x10, fl | 0x10u);
	}
}
void recomp_hook_vk3_hud_cross(Cpu *c) {
	vk3_cross_restore();
	void vk3_keyicons_cross(int group);
	const uint32_t set = RD32(c->r[0] + 0xb4);
	{ const uint64_t f = display_frames() + 1;   /* (the battle bar shows while this runs: each frame in the field; in a town once, on arrival) */
	  vk3_hud_at = f; }
	if (set <= 1) vk3_keyicons_cross(set == 1 && !vk3_page2 ? 1 : 0);   /* (the slot page flipped: set 2 is on 1-4) */
}

/* ---- A line of talk on screen (2026-12-16, talk2: the first scene of the Light District): the speech bubble is a message
 * window of class 0x81613cd0 (its text "<NAME_EMA><FUKI_TALK_WINDOW_NORMAL>..."), reused line after line; its +8 is 3 while it
 * opens, 4 while the line waits for ○, 2 once it closed (between lines, after the scene). While one waits, the confirm
 * keys of the field (Space, E) turn the page too, as in PC games; in the menus they don't (the user's choice 2026-12-16). */
static uint32_t vk3_talk_win[8]; static int vk3_ntalk;
static void vk3_talk_seen(uint32_t w) {
	if (RD32(w) != 0x81613cd0u) return;
	for (int i = 0; i < vk3_ntalk; i++) if (vk3_talk_win[i] == w) return;
	if (vk3_ntalk == 8) vk3_ntalk = 0;
	vk3_talk_win[vk3_ntalk++] = w;
}
static int vk3_talk_open(void) {   /* (a window gone: its class word no longer the bubble's, or not open) */
	for (int i = 0; i < vk3_ntalk; i++) { const uint32_t w = vk3_talk_win[i], st = RD32(w + 8); if (RD32(w) == 0x81613cd0u && (st == 3 || st == 4)) return 1; }
	return 0;
}

/* ---- A message window makes its letters ahead (fn_811adba8(pool, 0, 0x80): one object each) and shows at most as many on a
 * page; the 129th took one that is not there: a C++ exception, the game gone (2026-12-22, the text tutorial "Battle Area").
 * No Japanese page has more than 124, 64 English ones do (212 at most): twice the letters. */
void recomp_hook_vk3_msgroom(Cpu *c) { if (c->r[2] == 0x80) c->r[2] = 0x100; }

/* ---- Message windows: fn_811b2f90(window, text) puts a text into a message window (fn_8103bcf4, the tutorials' fn_8121f56a
 * and ~190 other callers). RECOMP_VK3_MSG_LOG=1 logs each text shown (which windows a run met). */
void recomp_hook_vk3_msgtext(Cpu *c) {
	static int log = -1; if (log < 0) log = getenv("RECOMP_VK3_MSG_LOG") != 0;
	if (log) { const char *t = c->r[1] ? (const char *)G(c->r[1]) : ""; fprintf(stderr, "vk3 msg: frame %llu: window %#x (class %#x): %.90s\n", (unsigned long long)display_frames(), c->r[0], RD32(c->r[0]), t); }
	vk3_talk_seen(c->r[0]);
}
