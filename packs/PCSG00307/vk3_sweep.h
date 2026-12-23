/*
 * The arrows-against-mouse sweep (test runs, the user's decision of 2026-12-22): the yardstick is the game, not our reading of its lists.
 * RECOMP_VK3_SWEEP=<frame>:<step>,<step>,... (needs RECOMP_KBM_FORCE=1), the steps in turn:
 *   m<type hex> opens a menu as RECOMP_VK3_CALL_MENU does; w<n> waits n frames; k<bits hex> presses the pad; s<depth> sweeps the menu
 *   in front, and, depth > 0, those its rows open; n<n>: at most n places; a4: the arrows only, not L / R (they change the hero or the set there); f<n> t<n>: only rows n..n of the first menu are pressed; d<n> u<n>: n notches of the wheel (D U: at the row's left edge);
 *   c<row> o<row>: that row clicked, or lit by the keys and ○; q ends the run.
 * A sweep: 1) up, right, down, left, L, R from every state, till no new one turns up (a state: the index and page the game keeps for each open
 * list, the window's lit choice, the camp's tab and row); a key that changes none of these but some small number of the menu is told too
 * ("unseen change"); 2) the pointer on each state's place, coming from another: the game must be in that state then; 3) depth > 0: ○ on each
 * row and a click on it must open the same. Log: "vk3 sweep: ...".
 * It is written as plain waiting code on a fiber of its own, given a turn once a frame.
 */
#ifdef _WIN32
__declspec(dllimport) void *__stdcall ConvertThreadToFiber(void *);
__declspec(dllimport) void *__stdcall CreateFiber(size_t, void(__stdcall *)(void *), void *);
__declspec(dllimport) void __stdcall SwitchToFiber(void *);
#define SW_MAX 120
#define SW_LOG(...) (fprintf(stderr, "vk3 sweep: frame %llu: ", (unsigned long long)display_frames()), fprintf(stderr, __VA_ARGS__), fputc('\n', stderr))
typedef struct { uint32_t key, group; int vi, idx, page, ok; float x, y; int8_t to[6]; char what[72]; } SwState;
typedef struct { int n; SwState s[SW_MAX]; uint32_t base; char name[160]; } SwLevel;
static void *sw_home, *sw_fiber; static uint32_t sw_m; static const char *sw_spec;
static volatile uint32_t vk3_sw_bits; static volatile uint64_t vk3_sw_until;
static int sw_cap = SW_MAX, sw_dirs = 6; static SwLevel sw_lv[7]; static uint32_t sw_seen[256]; static int sw_nseen;
static const uint32_t sw_dir[6] = { 0x10, 0x20, 0x40, 0x80, 0x100, 0x200 }; static const char *const sw_dn[6] = { "up", "right", "down", "left", "L", "R" };

static void sw_wait(int n) { if (display_speed() == 1 && display_frame_rate() > 30) n = n * display_frame_rate() / 30;   /* (its waits are frames of 1/30 s) */
	while (n-- > 0) SwitchToFiber(sw_home); }
static uint32_t sw_mix(uint32_t h, uint32_t v) { h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2); return h; }
static int sw_ptr(uint32_t p) { return p >= 0x81000000u && p < 0xe0000000u && !(p & 3); }
static uint32_t sw_view(uint32_t vi) {   /* an open view of the shared list class */
	const uint32_t vs = sw_m ? RD32(sw_m + 0x3c) : 0, cnt = sw_m ? RD32(sw_m + 0x5c) : 0; if (!sw_ptr(vs) || !sw_ptr(cnt)) return 0;
	const uint32_t v = RD32(vs + 4 * vi); return sw_ptr(v) && (int32_t)RD32(cnt + 4 * vi) > 0 && RD32(RD32(v) + 0x38) == 0x8119d9f1u ? v : 0; }
static char sw_what[72];   /* the parts of the last key, to read */
/* where the game stands; group: the same with the indices left out (pages, tabs, which step takes the keys) */
static uint32_t sw_key(uint32_t *group, int *vi_, int *idx_, int *page_) {
	size_t wl = 0; sw_what[0] = 0; uint32_t k = 1, g = 1; int fvi = vk3_lw.ok ? vk3_lw.vi : -1, fi = -1, fp = 0;
	for (uint32_t vi = 0; vi < 0x74; vi++) { const uint32_t v = sw_view(vi); if (!v) continue;
		if (fvi >= 0 && fvi < 91 && (int)vi != fvi) continue;   /* (a list behind keeps what its own turn left; one that moves unasked is told as an unseen change) */
		static const uint16_t actb[6] = { 0xc4, 0xc4, 0xc0, 0x10c, 0xc0, 0xc0 };
		if (vi >= 91 && vi <= 96) { const uint32_t a = RD8(v + actb[vi - 91]) | (vi == 91 ? RD32(v + 0xc0) << 8 : 0); k = sw_mix(k, a); g = sw_mix(g, a); }
		if (fvi >= 0 && fvi < 200 && (int)vi != fvi) continue;   /* (the character making's other steps keep their own rows) */
		const uint32_t lb = RD32(v + 0xac); if (!sw_ptr(lb)) continue;
		const int i = (int32_t)RD32(lb + 0x14), p = RD32(lb + 0x50) == 0x816139a0u ? (int)RD32(lb + 0x58) : 0;
		const uint32_t cnt = RD32(v + 0xa8) + 1000 * RD32(v + 0xb8) + (vi == 26 ? 100000 * RD32(v + 0xc0) : 0);   /* (the items: the options' two pages, 11 and 4 rows; the last index: another hero's list; the skill tree's class) */
		k = sw_mix(sw_mix(sw_mix(sw_mix(k, vi), (uint32_t)i), (uint32_t)p), cnt); g = sw_mix(sw_mix(sw_mix(g, vi), (uint32_t)p), cnt);
		if (wl < sizeof sw_what) wl += (size_t)snprintf(sw_what + wl, sizeof sw_what - wl, "%u:%d/%d/%u ", vi, i, p, cnt);
		if ((int)vi == fvi) { fi = i; fp = p; } }
	if (vk3_menu_obj) { const uint32_t t = RD32(vk3_menu_obj + 0xa8), r = RD32(vk3_menu_obj + 0xac); k = sw_mix(sw_mix(k, t), r); g = sw_mix(g, t); fvi = 3; fi = (int)r; fp = (int)t; }
	if (vk3_lw.ok && vk3_lw.vi >= 200) { k = sw_mix(sw_mix(k, (uint32_t)vk3_lw.vi), (uint32_t)vk3_lw.cur); g = sw_mix(g, (uint32_t)vk3_lw.vi); fi = vk3_lw.cur; }
	if (group) *group = g; if (vi_) *vi_ = fvi; if (idx_) *idx_ = fi; if (page_) *page_ = fp;
	return k; }
static uint32_t sw_settle(int least) { uint32_t was = 0; int same = 0; sw_wait(least);
	for (int i = 0; i < 60; i++) { const uint32_t k = sw_key(0, 0, 0, 0); same = k == was ? same + 1 : 0; was = k; if (same >= 3) break; sw_wait(1); } return was; }
static void sw_press(uint32_t bits) { vk3_sv_px = vk3_sv_py = -1; sw_wait(1); vk3_sw_bits = bits; vk3_sw_until = display_frames() + 3; sw_wait(4); vk3_sw_bits = 0; }
/* what is open: the menus' stack, the list or window in front, a line of talk */
static uint32_t sw_open(char *s, size_t n) {
	uint32_t h = 7; size_t l = 0; if (s) *s = 0;
	const uint32_t sb = sw_m ? RD32(sw_m + 0xb0) : 0, se = sw_m ? RD32(sw_m + 0xb4) : 0; 
	#define SW_ADD(...) do { if (s && l < n) l += (size_t)snprintf(s + l, n - l, __VA_ARGS__); } while (0)
	SW_ADD("menus"); if (sw_ptr(sb) && se - sb < 0x100) for (uint32_t p = sb; p < se; p += 4) { h = sw_mix(h, RD32(p)); SW_ADD(" 0x%x", RD32(p)); }
	const int vi = vk3_menu_obj ? 3 : vk3_lw.ok ? vk3_lw.vi : -1; h = sw_mix(h, (uint32_t)vi); SW_ADD(", front %d", vi);
	if (vi >= 91 && vi <= 96) { const uint32_t v = sw_view(91); const uint32_t a = v && vi == 91 ? RD32(v + 0xc0) : 0; h = sw_mix(h, a); SW_ADD(" step %u", a); }
	/* (a step inside one view -- the slot's cross after the three slots, a class's skills after the classes: other rows than before; not the
	 * options' second page, nor a list of several pages, whose last one is shorter) */
	if (!vk3_menu_obj && vk3_lw.ok && vi >= 0 && vi < 91 && vi != 29) { const uint32_t v = sw_view((uint32_t)vi); const int c = v ? (int)RD32(v + 0xa8) : 0; if (vk3_lw.pages <= 1 && (c <= vk3_lw.n || c <= 0)) { h = sw_mix(h, (uint32_t)vk3_lw.n); SW_ADD(" rows %d", vk3_lw.n); } }
	if (vk3_talk_open()) { h = sw_mix(h, 99); SW_ADD(", talk"); }
	return h; }
static uint32_t sw_open_settled(char *s, size_t n) { uint32_t was = 0; int same = 0; for (int i = 0; i < 200 && same < 30; i++) { const uint32_t h = sw_open(s, n); same = h == was ? same + 1 : 0; was = h; sw_wait(1); } return was; }

static int sw_stack(void) { const uint32_t sb = sw_m ? RD32(sw_m + 0xb0) : 0, se = sw_m ? RD32(sw_m + 0xb4) : 0; return sw_ptr(sb) && se - sb < 0x100 ? (int)(se - sb) / 4 : 0; }
/* what a press led to: lines of talk are read to their end by ○ (their number is not told), a choice stops it */
static uint32_t sw_outcome(char *s, size_t n) { uint32_t h = 0; for (int i = 0; i < 8; i++) { h = sw_open_settled(s, n); if (!vk3_talk_open() || (vk3_lw.ok && vk3_lw.vi >= 200)) break; sw_press(0x2000); } return h; }
static long sw_type = -1, sw_from, sw_to = 99;   /* the menu opened last (again when a row closed it); the rows of the first menu to press */

/* the small numbers of the open lists and of the running controller, to see what a key changes besides the known ones */
enum { SW_W = 0x74 * 62 + 80 };
static uint32_t sw_a[SW_W], sw_b[SW_W]; static uint8_t sw_noise[SW_W];
static void sw_words(uint32_t *w) { memset(w, 0xff, sizeof sw_a);
	for (uint32_t vi = 0; vi < 0x74; vi++) { const uint32_t v = sw_view(vi); if (!v) continue; const uint32_t lb = RD32(v + 0xac);
		for (uint32_t i = 0; i < 38; i++) w[vi * 62 + i] = RD32(v + 0xa8 + 4 * i);
		if (sw_ptr(lb)) for (uint32_t i = 0; i < 24; i++) if ((i != 5 || (int)vi != (vk3_lw.ok ? vk3_lw.vi : -1)) && i != 22) w[vi * 62 + 38 + i] = RD32(lb + 4 * i); } }
static void sw_unseen(int d, int state) {
	static uint32_t told[64]; static int nt; sw_words(sw_b);
	for (uint32_t i = 0; i < SW_W; i++) if (sw_a[i] != sw_b[i] && !sw_noise[i] && sw_a[i] < 0x1000 && sw_b[i] < 0x1000) {
		const uint32_t id = i * 8 + (uint32_t)d + 1; int k = 0; while (k < nt && told[k] != id) k++; if (k < nt || nt >= 64) continue; told[nt++] = id;
		const uint32_t o = i % 62; SW_LOG("  unseen change: %s in state %d: view %u %s+0x%x: %u -> %u", sw_dn[d], state, i / 62, o < 38 ? "" : "list base ", o < 38 ? 0xa8 + 4 * o : 4 * (o - 38), sw_a[i], sw_b[i]); } }

static int sw_back(SwLevel *L);
static int sw_find(SwLevel *L, uint32_t key) { for (int i = 0; i < L->n; i++) if (L->s[i].key == key) return i; return -1; }
static float sw_lit_x(void);
static int sw_here(SwLevel *L) {   /* the state the game is in, a new one written down */
	uint32_t g; int vi, ix, pg; const uint32_t k = sw_key(&g, &vi, &ix, &pg); int i = sw_find(L, k); if (i >= 0 || L->n >= sw_cap) return i;
	i = L->n++; SwState *s = &L->s[i]; memset(s, 0, sizeof *s); memcpy(s->what, sw_what, sizeof s->what); s->key = k; s->group = g; s->vi = vi; s->idx = ix; s->page = pg; memset(s->to, -1, sizeof s->to);
	if (vk3_menu_obj) { const uint32_t r = RD32(vk3_menu_obj + 0xac), n = vk3_mp_node(vk3_menu_obj, RD32(0x8156fd48 + 4 * (RD32(vk3_menu_obj + 0xa8) * 4 + r))); if (n) { s->ok = 1; s->x = rdf(n + 0x18); s->y = rdf(n + 0x1c); } }
	else if (vk3_lw.ok && vk3_lw.cur >= 0 && vk3_lw.cur < vk3_lw.n) { s->x = sw_lit_x(); s->y = vk3_lw.y[vk3_lw.cur]; s->ok = s->x > 0 && s->x < 960 && s->y > 0 && s->y < 544; }
	return i; }
static int sw_step(SwLevel *L, int from, int d) { (void)from;
	sw_press(sw_dir[d]); sw_settle(4); return sw_here(L); }
/* by known keys to a state (goal >= 0), else to the nearest with a key not tried; the state reached */
static int sw_at[7]; static uint32_t sw_by[7];   /* each level: the row and the key that opened the next */
static int sw_go(SwLevel *L, int goal) {
	for (int tries = 0; tries < 80; tries++) {
		const int at = sw_here(L); if (at < 0) { if (goal < 0 || tries > 40) return -1; sw_press(0x80); sw_settle(4); continue; }   /* (a place past the written ones: on by the keys) */
		int8_t via[SW_MAX]; int q[SW_MAX], qh = 0, qt = 0, hit = -1, pre[SW_MAX]; memset(via, -1, sizeof via); q[qt++] = at; via[at] = 9; pre[at] = -1;
		while (qh < qt) { const int s = q[qh++]; int open = 0; for (int d = 0; d < sw_dirs; d++) open |= L->s[s].to[d] == -1;
			if (goal >= 0 ? s == goal : open) { hit = s; break; }
			for (int d = 0; d < 6; d++) { const int t = L->s[s].to[d]; if (t >= 0 && via[t] < 0) { via[t] = (int8_t)d; pre[t] = s; q[qt++] = t; } } }
		if (hit < 0) { if (goal < 0 || tries > 40) return -1; sw_press(0x80); sw_settle(4); continue; } if (hit == at) return at;
		int s = hit; while (pre[s] != at) s = pre[s];
		const int d = via[s], got = sw_step(L, at, d); if (got != s && got >= 0) L->s[at].to[d] = (int8_t)got; }
	return -1; }

static void sw_explore(SwLevel *L) {
	L->n = 0; memset(sw_noise, 0, sizeof sw_noise); sw_words(sw_a); for (int i = 0; i < 24; i++) { sw_wait(1); sw_words(sw_b); for (uint32_t k = 0; k < SW_W; k++) if (sw_a[k] != sw_b[k]) sw_noise[k] = 1; }
	const uint32_t base = sw_open(0, 0); int full = 0;
	for (int presses = 0; presses < 500; presses++) {
		const int at = sw_go(L, -1); if (at < 0) break;
		int d = 0; while (d < sw_dirs && L->s[at].to[d] != -1) d++; if (d == sw_dirs) break;
		sw_words(sw_a); int to = sw_step(L, at, d);
		if (to == at && L->s[at].vi >= 91 && L->s[at].vi <= 96) { sw_wait(20); to = sw_step(L, at, d); }   /* (no key taken while the model changes) */
		if (to == at) sw_unseen(d, at);
		if (to < 0) { full = 1; L->s[at].to[d] = -2; break; }
		L->s[at].to[d] = (int8_t)to;
		if (sw_open(0, 0) != base) { char b[160]; const uint32_t h = sw_open_settled(b, sizeof b); if (h != base) { SW_LOG("  %s in state %d opened: %s", sw_dn[d], at, b); L->s[at].to[d] = -3; if (!sw_back(L)) { SW_LOG("  LOST"); return; } } } }
	if (full) SW_LOG("  more than %d states: the first ones only", sw_cap); }

static float sw_lit_x(void) {   /* the lit row's place, or its box's middle when the cursor stands at the box's edge or beside it */
	const int i = vk3_lw.cur; const int own = i < 32 && (vk3_lw.own >> i & 1); const float l = own ? vk3_lw.ol[i] : vk3_lw.l, r = own ? vk3_lw.or_[i] : vk3_lw.r;
	return l > -4 || r < 4 ? vk3_lw.x[i] + (l + r) / 2 : vk3_lw.x[i]; }
static int sw_try(SwLevel *L, int t) { vk3_sv_px = (int)lrintf(L->s[t].x); vk3_sv_py = (int)lrintf(L->s[t].y); for (int i = 0; i < 40; i++) { sw_wait(1); if (i >= 4 && sw_key(0, 0, 0, 0) == L->s[t].key) { sw_wait(4); return sw_key(0, 0, 0, 0) == L->s[t].key; } } return 0; }
static void sw_hover(SwLevel *L) {
	int good = 0, bad = 0, slow = 0, blind = 0, groups = 0; char out[1200]; size_t l = 0; out[0] = 0;
	for (int i = 0; i < L->n; i++) { int first = 1; for (int k = 0; k < i; k++) if (L->s[k].group == L->s[i].group) first = 0; groups += first; }
	for (int j = 0; j < L->n; j++) { const int tt = L->n % 7 ? (j * 7 + 3) % L->n : j;   /* (far rows in turn) */
		SwState *s = &L->s[tt]; const char *why = 0; char w[220];
		if (!s->ok && s->vi < 0) continue;   /* (a screen with no rows: its pages below) */
		if (!s->ok) { blind++; why = "no place known to the mouse"; }
		else {
			int from = -1; for (int k = 0; k < L->n && from < 0; k++) if (k != tt && L->s[k].group == s->group) from = k;
			if (from < 0) { snprintf(w, sizeof w, "alone on its page"); good++; continue; }
			/* from another row of the same page: where the game stands now if it is one, else there by the keys */
			int at = sw_here(L); if (at < 0 || at == tt || L->s[at].group != s->group) at = sw_go(L, from);
			vk3_sv_px = vk3_sv_py = -1; sw_wait(2);
			int hit = at >= 0 && sw_try(L, tt);
			const float ox = s->x, oy = s->y; const int first = hit;
			if (!hit) {   /* (a list that scrolls: its place as it is now, from the neighbour) */
				if (sw_go(L, tt) == tt && vk3_lw.ok && vk3_lw.cur >= 0 && !vk3_menu_obj) { s->x = sw_lit_x(); s->y = vk3_lw.y[vk3_lw.cur]; }
				for (int d = 0; d < 4 && !hit; d++) if (s->to[d] >= 0 && s->to[d] != tt && L->s[s->to[d]].group == s->group) {   /* (a neighbour on another page does not show it: the next one) */
					if (sw_go(L, tt) != tt) break; sw_step(L, tt, d); vk3_sv_px = vk3_sv_py = -1; sw_wait(2); hit = sw_try(L, tt); } }
			if (hit && !first && at >= 0 && fabsf(ox - s->x) < 2 && fabsf(oy - s->y) < 2) { slow++; snprintf(w, sizeof w, "FROM SOME PLACES ONLY, not from state %d", at); why = w; }   /* (nothing scrolled: the first try should have done) */
			if (hit) good++; else { bad++; sw_key(0, 0, 0, 0); snprintf(w, sizeof w, "at %.0f,%.0f: [%s] not [%s]", s->x, s->y, sw_what, s->what); why = w; } }
		if (why && l < sizeof out - 160) l += (size_t)snprintf(out + l, sizeof out - l, " [state %d: view %d index %d page %d: %s]", tt, s->vi, s->idx, s->page, why); }
	vk3_sv_px = vk3_sv_py = -1;
	SW_LOG("RESULT %s: %d places by the arrows, %d pages; mouse reaches %d, misses %d, not from everywhere %d, no place %d%s", L->name, L->n, groups, good, bad, slow, blind, out); }

/* the pages (tabs, columns) by the mouse alone: from each page reached, the wheel past its last and first row, and every drawn arrow clicked */
static void sw_pages(SwLevel *L) {
	uint32_t g[64]; uint8_t got[64] = {0}, done[64] = {0}; int n = 0, reached = 1;
	for (int i = 0; i < L->n; i++) { int k = 0; while (k < n && g[k] != L->s[i].group) k++; if (k == n && n < 64) g[n++] = L->s[i].group; }
	if (n < 2) return;
	if (sw_go(L, 0) != 0) { SW_LOG("PAGES %s: not reached for the test", L->name); return; } got[0] = 1; char how[200] = ""; size_t hl = 0;
	for (int again = 1; again;) { again = 0;
		for (int p = 0; p < n; p++) if (got[p] && !done[p]) { done[p] = 1; again = 1;
			int lo = -1, hi = -1; for (int i = 0; i < L->n; i++) if (L->s[i].group == g[p]) { if (lo < 0 || L->s[i].idx < L->s[lo].idx) lo = i; if (hi < 0 || L->s[i].idx > L->s[hi].idx) hi = i; }
			for (int a = 0; a < 2 + 8 + 8 && reached < n; a++) {
				const int from = a == 1 ? lo : hi; if (sw_go(L, from) != from) break;
				float x = 480, y = 272; if (L->s[from].ok) { x = L->s[from].x; y = L->s[from].y; }
				if (a >= 2 && a < 10) { if (a - 2 >= vk3_arw.n) continue; x = vk3_arw.x[a - 2]; y = vk3_arw.y[a - 2]; }
				if (a >= 10) { if (a - 10 >= vk3_rarw.n) break; x = vk3_rarw.x[a - 10]; y = vk3_rarw.y[a - 10]; }
				vk3_sv_px = (int)lrintf(x); vk3_sv_py = (int)lrintf(y); sw_wait(4); if (a < 2) vk3_sv_wheel = a ? 1 : -1; else vk3_sv_press = 1;
				sw_wait(12); sw_settle(12); vk3_sv_px = vk3_sv_py = -1; sw_wait(1); uint32_t now; sw_key(&now, 0, 0, 0);
				for (int k = 0; k < n; k++) if (g[k] == now && !got[k]) { got[k] = 1; reached++; if (hl < sizeof how - 40) hl += (size_t)snprintf(how + hl, sizeof how - hl, " %d>%d %s", p, k, a == 0 ? "wheel down" : a == 1 ? "wheel up" : a < 10 ? "drawn L/R" : "row arrow"); }
				if (sw_open_settled(0, 0) != L->base && !sw_stack()) return; } } }
	SW_LOG("PAGES %s: %d of %d by the mouse:%s", L->name, reached, n, how); }

static int sw_back(SwLevel *L) { 
	for (int i = 0; i < 16; i++) { const uint32_t h = sw_outcome(0, 0); if (h == L->base) return 1;
		/* (a press that closed more than its own menu: down again from the menu above, by the row and key that led here) */
		int up = (int)(L - sw_lv) - 1; while (up >= 0 && sw_lv[up].base != h) up--;
		if (up >= 0) { if (sw_go(&sw_lv[up], sw_at[up]) != sw_at[up]) return 0; sw_press(sw_by[up]); continue; }
		if (!sw_stack() && sw_type >= 0) { vk3_cm_req_type = sw_type; vk3_cm_req = (long)display_frames(); sw_wait(200); }
		else if (vk3_lw.ok && vk3_lw.vi == 202) { if (vk3_lw.cur == 0) { sw_press(0x40); sw_settle(6); } sw_press(0x2000); }   /* (a question in talk takes no ×: its No) */
		else sw_press(0x4000); }
	return sw_outcome(0, 0) == L->base; }
static void sw_level(int depth, int left, const char *path) {
	SwLevel *L = &sw_lv[depth]; char a[160], b[160]; L->base = sw_outcome(L->name, sizeof L->name);
	for (int i = 0; i < sw_nseen; i++) if (sw_seen[i] == L->base) return;
	if (sw_nseen < 256) sw_seen[sw_nseen++] = L->base;
	SW_LOG("BEGIN %s (by %s), the menus take keys: %d", L->name, path, vk3_keys_ok);
	if (!vk3_lw.ok && !vk3_menu_obj) SW_LOG("RESULT %s: NO LIST for the mouse, keys taken %d", L->name, vk3_keys_ok);
	if (vk3_lw.ok && vk3_lw.any) { SW_LOG("RESULT %s: a click anywhere", L->name); return; }
	sw_explore(L); for (int i = 0; i < L->n; i++) SW_LOG("  state %d: view %d index %d page %d at %.0f,%.0f%s", i, L->s[i].vi, L->s[i].idx, L->s[i].page, L->s[i].x, L->s[i].y, L->s[i].ok ? "" : " (no place)");
	if (sw_open_settled(0, 0) != L->base && !sw_back(L)) return;
	sw_hover(L); sw_pages(L);
	int same = 0, diff = 0; const int n = L->n;
	for (int i = 0; left > 0 && i < n; i++) {
		if (!depth && (i < sw_from || i > sw_to)) continue;
		if (sw_go(L, i) != i) { SW_LOG("  state %d: not reached again", i); continue; }
		if (!L->s[i].ok) sw_wait(40);   /* (a pane still turning takes no key) */
		sw_press(0x2000); const uint32_t ha = sw_outcome(a, sizeof a);
		if (!sw_stack() && sw_type >= 0) { SW_LOG("  state %d closes the menu", i); if (!sw_back(L)) { SW_LOG("  LOST after state %d", i); return; } }
		else if (ha != L->base) { char p[64]; snprintf(p, sizeof p, "%s > %d", path, i); sw_at[depth] = i; sw_by[depth] = 0x2000; sw_level(depth + 1, left - 1, p); if (!sw_back(L)) { SW_LOG("  LOST after state %d", i); return; } }
		if (!L->s[i].ok && L->s[i].vi >= 0) continue;
		if (sw_go(L, i) != i) { SW_LOG("  state %d: not reached for the click", i); continue; }
		if (vk3_lw.ok && !vk3_menu_obj && vk3_lw.cur >= 0) { L->s[i].x = sw_lit_x(); L->s[i].y = vk3_lw.y[vk3_lw.cur]; }
		if (!L->s[i].ok) { L->s[i].x = 480; L->s[i].y = 272; }   /* (no rows: a click anywhere is ○) */
		/* (the click comes with the pointer from elsewhere: straight on the row) */
		for (int d = 0; d < 4; d++) if (L->s[i].to[d] >= 0 && L->s[i].to[d] != i && L->s[L->s[i].to[d]].group == L->s[i].group) { sw_step(L, i, d); break; }
		vk3_sv_px = (int)lrintf(L->s[i].x); vk3_sv_py = (int)lrintf(L->s[i].y); sw_wait(2); vk3_sv_press = 1; sw_wait(20);
		const uint32_t hb = sw_outcome(b, sizeof b); vk3_sv_px = vk3_sv_py = -1;
		uint32_t ha2 = ha; if (ha != hb && L->s[i].ok == 0 && sw_back(L) && sw_go(L, i) == i) { sw_press(0x2000); ha2 = sw_outcome(a, sizeof a); }   /* (a pane still turning took no key the first time) */
		if (ha2 == hb) same++; else { diff++; SW_LOG("  CLICK DIFFERS state %d: ○ -> %s | click -> %s", i, a, b); }
		if (hb != L->base && !sw_back(L)) { SW_LOG("  LOST after the click on state %d", i); return; } }
	/* (keys that open something, not only ○) */
	for (int i = 0, k = 0; left > 0 && i < n && k < 4; i++) for (int d = 0; d < 6 && k < 4; d++) if (L->s[i].to[d] == -3) { k++; if (sw_go(L, i) != i) continue;
		sw_press(sw_dir[d]); if (sw_outcome(a, sizeof a) == L->base) continue; char p[64]; snprintf(p, sizeof p, "%s > %d %s", path, i, sw_dn[d]); sw_at[depth] = i; sw_by[depth] = sw_dir[d]; sw_level(depth + 1, left - 1, p); if (!sw_back(L)) { SW_LOG("  LOST after %s in state %d", sw_dn[d], i); return; } }
	if (left > 0) SW_LOG("CLICKS %s: as ○ %d, not %d", L->name, same, diff); }

static void __stdcall sw_main(void *unused) { (void)unused; char *q; const char *s = sw_spec; const uint64_t at = strtoull(s, &q, 10); s = *q == ':' ? q + 1 : q;
	while (display_frames() < at) sw_wait(1);
	vk3_sv_on = 1;
	while (*s) { const char k = *s++; const long v = strtol(s, &q, k == 'm' || k == 'k' ? 16 : 10); s = q;
		if (k == 'm') { sw_type = -1; for (int i = 0; i < 14 && sw_stack(); i++) { sw_outcome(0, 0); if (sw_stack()) sw_press(0x4000); }   /* (the one before, closed) */
			if (sw_stack()) { char o[160]; sw_open(o, sizeof o); SW_LOG("STUCK before menu 0x%lx: %s", v, o); fflush(NULL); _Exit(0); }
			sw_type = vk3_cm_req_type = v; vk3_cm_req = (long)display_frames(); SW_LOG("menu 0x%lx", v); sw_wait(300); }
		else if (k == 'n') sw_cap = v > 0 && v < SW_MAX ? (int)v : SW_MAX; else if (k == 'a') sw_dirs = v == 4 ? 4 : 6; else if (k == 'f') sw_from = v; else if (k == 't') sw_to = v;
		else if (k == 'w') sw_wait((int)v); else if (k == 'k') { sw_press((uint32_t)v); sw_settle(20); }
		else if (k == 's') { char p[16]; snprintf(p, sizeof p, "start"); sw_level(0, v > 6 ? 6 : (int)v, p); }
		else if (k == 'd' || k == 'u' || k == 'D' || k == 'U') {   /* the wheel, a notch at a time, the pointer on the lit row */
			for (int i = 0; i < v; i++) { if (vk3_lw.ok && vk3_lw.cur >= 0) { vk3_sv_px = (int)lrintf(k < 'a' ? vk3_lw.x[vk3_lw.cur] + vk3_lw.l + 14 : sw_lit_x()); vk3_sv_py = (int)lrintf(vk3_lw.y[vk3_lw.cur]); } sw_wait(4); vk3_sv_wheel = (k | 32) == 'd' ? -1 : 1; sw_wait(12); vk3_sv_px = vk3_sv_py = -1; sw_settle(8);
				int vi, ix, pg; sw_key(0, &vi, &ix, &pg); SW_LOG("WHEEL %c %ld: view %d index %d page %d at %.0f", k, (long)i + 1, vi, ix, pg, vk3_lw.ok && vk3_lw.cur >= 0 ? vk3_lw.y[vk3_lw.cur] : -1.f); } }
		else if (k == 'c' || k == 'o') {   /* one row of the list in front: clicked, or ○ pressed on it by the keys */
			char b[160]; int from = -1; if (k == 'c') { if (vk3_lw.ok && v < vk3_lw.n) { from = vk3_lw.cur; vk3_sv_px = (int)lrintf(vk3_lw.x[v]); vk3_sv_py = (int)lrintf(vk3_lw.y[v]); sw_wait(2); vk3_sv_press = 1; sw_wait(20); } }
			else { for (int i = 0; i < 40 && vk3_lw.ok && vk3_lw.cur != v; i++) { from = vk3_lw.cur; sw_press(0x40); sw_settle(4); } sw_press(0x2000); }
			sw_outcome(b, sizeof b); vk3_sv_px = vk3_sv_py = -1; SW_LOG("%s row %ld (from %d) -> %s", k == 'c' ? "CLICK" : "KEY ○", v, from, b); }
		else if (k == 'q') { SW_LOG("END"); fflush(NULL); _Exit(0); }
		while (*s == ',') s++; }
	vk3_sv_on = 0; SW_LOG("END"); for (;;) sw_wait(1000); }
static void vk3_sweep_tick(uint32_t m) {
	static int init; if (!init) { init = 1; sw_spec = getenv("RECOMP_VK3_SWEEP"); if (sw_spec && *sw_spec) { ConvertThreadToFiber(0); sw_fiber = CreateFiber(1 << 20, sw_main, 0); } }
	if (!sw_fiber) return;
	__asm__ volatile("movq %%gs:0x20, %0" : "=r"(sw_home));   /* (this thread's own fiber) */
	sw_m = m; SwitchToFiber(sw_fiber); }
#else
static uint32_t vk3_sw_bits; static uint64_t vk3_sw_until; static void vk3_sweep_tick(uint32_t m) { (void)m; }
#endif
