/*
 * Which of the game's words count frames instead of time (research for the 60+ fps modes; RECOMP_VK3_FRAMESCAN=<frame>[,<frame>...],
 * test runs only). At each given frame the game runs a while at 30 fps, then at 60, at normal speed; every word of the game's
 * memory is looked at over 4 and over 12 frames of each: one that goes by the same step a FRAME at both rates counts frames
 * (what runs on the clock goes by half as much a frame at 60). Log, a line each: "vk3 fscan: <addr> int|half|float <step> = <value>; object <start>+<offset>
 * class <vtable>" (the object: the nearest word before it that points at a table of the program's functions).
 */
int guest_mem_ranges(uint32_t *lo, uint32_t *hi, int max);
void display_force_frame_rate(int fr);
static uint8_t *vk3_fs_snap[6]; static uint32_t vk3_fs_lo[65], vk3_fs_hi[65]; static int vk3_fs_n; static size_t vk3_fs_bytes;
static void vk3_fs_take(int k) {
	if (k == 0) {
		vk3_fs_n = guest_mem_ranges(vk3_fs_lo, vk3_fs_hi, 65); vk3_fs_bytes = 0;
		for (int i = 0; i < vk3_fs_n; i++) vk3_fs_bytes += vk3_fs_hi[i] - vk3_fs_lo[i];
		for (int i = 0; i < 6; i++) { free(vk3_fs_snap[i]); vk3_fs_snap[i] = malloc(vk3_fs_bytes); }
	}
	size_t o = 0;
	for (int i = 0; i < vk3_fs_n; i++) { memcpy(vk3_fs_snap[k] + o, G(vk3_fs_lo[i]), vk3_fs_hi[i] - vk3_fs_lo[i]); o += vk3_fs_hi[i] - vk3_fs_lo[i]; }
}
static int vk3_fs_code(uint32_t v) { return (v & 1) && v >= 0x81000000u && v < 0x81456000u; }
static int vk3_fs_table(uint32_t v) { return !(v & 3) && v >= 0x81456000u && v < 0x81622000u && vk3_fs_code(RD32(v)) && vk3_fs_code(RD32(v + 4)); }
static void vk3_fs_report(void) {
	size_t o = 0; int shown = 0;
	for (int i = 0; i < vk3_fs_n; i++) {
		for (uint32_t a = vk3_fs_lo[i]; a + 4 <= vk3_fs_hi[i]; a += 4) {
			const size_t p = o + (a - vk3_fs_lo[i]); uint32_t w[6]; for (int k = 0; k < 6; k++) memcpy(&w[k], vk3_fs_snap[k] + p, 4);
			if (w[0] == w[2] || w[3] == w[5]) continue;
			const char *kind = 0; float step = 0;
			const int32_t d = (int32_t)(w[2] - w[0]);
			if (d % 12 == 0 && abs(d) <= 12 * 8 && w[1] - w[0] == (uint32_t)(d / 3) && w[4] - w[3] == (uint32_t)(d / 3) && w[5] - w[3] == (uint32_t)d) { kind = "int"; step = (float)(d / 12); }
			if (!kind) {
				float f[6]; memcpy(f, w, sizeof f); int ok = 1; for (int k = 0; k < 6; k++) if (!isfinite(f[k]) || fabsf(f[k]) > 1e6f) ok = 0;
				if (ok) { const float s = (f[2] - f[0]) / 12, e = fabsf(s) * 0.02f + fabsf(f[0]) * 1e-6f;
					if (fabsf(s) > 1e-6f && fabsf(s) > 4 * fabsf(f[0]) * 1e-6f && fabsf((f[1] - f[0]) / 4 - s) < e && fabsf((f[4] - f[3]) / 4 - s) < e && fabsf((f[5] - f[3]) / 12 - s) < e) { kind = "float"; step = s; } }
			}
			for (int h = 0; !kind && h < 2; h++) {
				int16_t q[6]; for (int k = 0; k < 6; k++) q[k] = (int16_t)(w[k] >> 16 * h);
				const int e = q[2] - q[0]; if ((e == 12 || e == -12) && q[1] - q[0] == e / 3 && q[4] - q[3] == e / 3 && q[5] - q[3] == e) { kind = h ? "half+2" : "half"; step = (float)(e / 12); } }
			if (!kind || ++shown > 600) continue;
			uint32_t ob = 0, vt = 0;
			if (a >= 0x82000000u) for (uint32_t b = a; b > a - 0x4000 && b >= vk3_fs_lo[i]; b -= 4) if (vk3_fs_table(RD32(b))) { ob = b; vt = RD32(b); break; }
			float fv; memcpy(&fv, &w[5], 4);
			fprintf(stderr, "vk3 fscan: %08x %s step %g = %d / %g; object %08x+%x class %08x\n", a, kind, step, (int)w[5], fv, ob, ob ? a - ob : 0, vt);
		}
		o += vk3_fs_hi[i] - vk3_fs_lo[i];
	}
	fprintf(stderr, "vk3 fscan: %d words count frames\n", shown);
}
/* RECOMP_VK3_RATES=<frame>:<rate>[,<rate>..] (test runs): from there normal speed and each rate in turn, 5 seconds each; at its
 * end the log says what it was like: "vk3 rates: ..." -- frames a second and the slowest 1 %, the game's time against the
 * wall's, how far the hero walked a second, how many sounds the game asked for (a held arrow: one a row), 1/30 s steps a second. */
int display_frame_rate(void); void display_force_frame_rate(int rate); uint64_t plat_now_us(void);
static int vk3_snd_n; static float vk3_cam_hx, vk3_cam_hz; static int vk3_tk; static int vk3_rates_cur(void);
static int vk3_rates_cmp(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? 1 : x > y ? -1 : 0; }
static void vk3_rates_tick(Cpu *g) {
	static int init, rate; static const char *e; static uint64_t at, t0, tl; static float ms[8000]; static int n, rows, cur, ticks, acts, men; static double game, path; static float px, pz;
	if (!init) { init = 1; e = getenv("RECOMP_VK3_RATES"); if (e) at = strtoull(e, (char **)&e, 10); }
	if (!at || display_frames() < at) return;
	const uint64_t now = plat_now_us(); const uint32_t sys = RD32(0x8162fa0c);
	const float x = vk3_cam_hx, z = vk3_cam_hz;   /* (the place the camera follows: the hero) */
	const int c = vk3_rates_cur();
	if (t0 && now > t0) {   /* (the first second of a rate is not counted) */
		if (n < 8000) ms[n++] = (now - tl) / 1000.0f;
		game += sys ? rdf(sys + 0xac) : 0; ticks += vk3_tk; rows += c - cur;
		const double d = hypot(x - px, z - pz); if (d < 50) path += d;
	}
	{ static uint32_t st[0x40]; static int tr = -1; if (tr < 0) tr = getenv("RECOMP_VK3_RATES_STATES") != 0; const uint32_t all = guest_call(g, 0x8103c89d, 0, 0);   /* every fighter's state (+0x7c, +0x80): how often they change */
	  for (uint32_t i = 0; all && i < 0x40; i++) { const uint32_t ch = guest_call(g, 0x8120eead, all, i), v = ch >= 0x81000000u ? RD32(ch + 0x7c) << 8 ^ RD32(ch + 0x80) : 0; if (ch) men = i + 1; if (v != st[i] && t0 && now > t0) acts++;
		  static uint64_t since[0x40]; if (v != st[i]) { if (tr && since[i]) fprintf(stderr, "vk3 state: %d fps, fighter %u class %x: %x/%x for %.3f s\n", rate, i, ch >= 0x81000000u ? RD32(ch) : 0, st[i] >> 8, st[i] & 0xff, (now - since[i]) / 1e6); since[i] = now; }
		  st[i] = v; } }
	cur = c; px = x; pz = z; tl = now;
	if (t0 && (now < t0 || now - t0 < 5000000)) return;
	if (t0 && n > 10) {
		const double s = (now - t0) / 1e6; double worst = 0; qsort(ms, (size_t)n, sizeof *ms, vk3_rates_cmp); const int k = n / 100 + 1; for (int i = 0; i < k; i++) worst += ms[i];
		fprintf(stderr, "vk3 rates: %d x%d: %.1f fps, slowest 1%% %.1f ms, median %.2f ms, longest %.1f ms; game time %.3f, walked %.3f a second, %.2f sounds a second, %.1f steps a second, %.2f changes of state a second (fighters: %d); %.2f frames in 1/30 s\n", rate, display_speed(), n / s, worst / k, ms[n / 2], ms[0], game / s, path / s, rows / s, ticks / s, acts / s, men, (double)vk3_per30);
	}
	if (*e != ':' && *e != ',') { at = 0; t0 = 0; fprintf(stderr, "vk3 rates: done\n"); return; }
	rate = (int)strtol(e + 1, (char **)&e, 10); { int k = 1; if (*e == 'x') k = (int)strtol(e + 1, (char **)&e, 10); display_set_speed(k); }   /* (100x2: fast-forward) */ display_force_frame_rate(rate);
	t0 = now + 1000000; n = rows = ticks = acts = 0; game = path = 0;
}
static void vk3_framescan_tick(Cpu *g) {   /* once a frame */
	vk3_rates_tick(g);
	{ static long at1 = -2; if (at1 == -2) { const char *v = getenv("RECOMP_VK3_SPEED1_AT"); at1 = v ? atol(v) : -1; }   /* RECOMP_VK3_SPEED1_AT=<frame>: normal speed from there (after a fast-forwarded start) */
	  if (at1 >= 0 && display_frames() >= (uint64_t)at1) { at1 = -1; display_set_speed(1); } }
	static const char *e; static int init; static uint64_t at;
	if (!init) { init = 1; e = getenv("RECOMP_VK3_FRAMESCAN"); if (e) at = strtoull(e, (char **)&e, 10); }
	if (!at || display_frames() < at) return;
	const uint64_t f = display_frames() - at;
	static int step = -1; static const int when[] = {0, 30, 34, 42, 43, 75, 79, 87};   /* start, 30 fps: 3 looks; to 60; 3 looks */
	if (step + 1 < 8 && f >= (uint64_t)when[step + 1]) {
		switch (++step) {
		case 0: display_set_speed(1); display_force_frame_rate(30); break;
		case 1: case 2: case 3: vk3_fs_take(step - 1); break;
		case 4: display_force_frame_rate(60); break;
		default: vk3_fs_take(step - 2);
		}
		const uint32_t sys = RD32(0x8162fa0c), ren = RD32(0x8162fa00);
		fprintf(stderr, "vk3 fscan: frame %llu: look %d, dt %.4f, measured %.1f fps, mode %u, menus %08x\n", (unsigned long long)display_frames(), step, sys ? rdf(sys + 0xac) : 0, ren ? rdf(ren + 0xa0) : 0, ren ? RD32(ren + 0x84) : 0, 0u);
	} else if (step == 7) {
		vk3_fs_report(); display_force_frame_rate(-1); step = -1;
		const char *s = getenv("RECOMP_SPEED"); if (s) display_set_speed(atoi(s));
		at = *e == ',' ? strtoull(e + 1, (char **)&e, 10) : 0;
	}
}
