/* The game's letters (one bit deep) made smooth, for what is drawn at run time: the way tools/vk3/pic.c smooths the running
 * text's font at install (its functions, the same names here), at four times the font's size. Part of keyicons.c. */
static float cub(float x) { x = fabsf(x); return x < 1 ? (1.5f * x - 2.5f) * x * x + 1 : x < 2 ? ((-0.5f * x + 2.5f) * x - 4) * x + 2 : 0; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
/* N planes of W x H (k of them, one after another): the edges made smooth along themselves and firm across.
 * The direction of an edge comes from all the planes together, averaged over its neighbourhood, so what a block texture leaves on
 * an outline (steps, lumps) is evened out and a hair stroke keeps its full length; nothing is stretched to black and white. */
static void gauss(float *p, int W, int H, float sg, float *t) {
	const int r = (int)ceilf(sg * 2.5f); float k[33], n = 0;
	for (int i = -r; i <= r; i++) n += k[i + r] = expf(-i * i / (2 * sg * sg));
	for (int i = 0; i <= 2 * r; i++) k[i] /= n;
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
		const float *q = p + (size_t)y * W; float v = 0;
		if (x >= r && x < W - r) for (int i = -r; i <= r; i++) v += k[i + r] * q[x + i];
		else for (int i = -r; i <= r; i++) v += k[i + r] * q[clampi(x + i, 0, W - 1)];
		t[(size_t)y * W + x] = v;
	}
	for (int y = 0; y < H; y++) {
		float *o = p + (size_t)y * W; memset(o, 0, sizeof(float) * W);
		for (int i = -r; i <= r; i++) { const float *q = t + (size_t)clampi(y + i, 0, H - 1) * W, f = k[i + r]; for (int x = 0; x < W; x++) o[x] += f * q[x]; }
	}
}
static float at(const float *p, int W, int H, float x, float y) {
	x = x < 0 ? 0 : x > W - 1.001f ? W - 1.001f : x; y = y < 0 ? 0 : y > H - 1.001f ? H - 1.001f : y;
	const int i = (int)x, j = (int)y; const float u = x - i, v = y - j, *q = p + (size_t)j * W + i;
	return (q[0] * (1 - u) + q[1] * u) * (1 - v) + (q[W] * (1 - u) + q[W + 1] * u) * v;
}
/* the edges' directions: the tangent (tx, ty), how much of one direction there is (co) and how strong the edge is (mg) */
static void field(const float *p, int k, int W, int H, float sg, float *tx, float *ty, float *co, float *mg, float *t) {
	const size_t N = (size_t)W * H; float *E = calloc(N, sizeof(float)), *F = calloc(N, sizeof(float)), *G = calloc(N, sizeof(float));
	for (int c = 0; c < k; c++) for (int y = 0; y < H; y++) {
		const float *q = p + N * c, *a = q + (size_t)clampi(y - 1, 0, H - 1) * W, *m = q + (size_t)y * W, *b = q + (size_t)clampi(y + 1, 0, H - 1) * W;
		for (int x = 0; x < W; x++) {
			const int l = x ? x - 1 : 0, r = x < W - 1 ? x + 1 : x; const size_t i = (size_t)y * W + x;
			const float gx = (a[r] - a[l] + 2 * (m[r] - m[l]) + b[r] - b[l]) / 8, gy = (b[l] - a[l] + 2 * (b[x] - a[x]) + b[r] - a[r]) / 8;
			E[i] += gx * gx; F[i] += gx * gy; G[i] += gy * gy;
		}
	}
	gauss(E, W, H, sg, t); gauss(F, W, H, sg, t); gauss(G, W, H, sg, t);
	for (size_t i = 0; i < N; i++) {
		const float d = sqrtf((E[i] - G[i]) * (E[i] - G[i]) + 4 * F[i] * F[i]), l1 = (E[i] + G[i] + d) / 2, an = 0.5f * atan2f(2 * F[i], E[i] - G[i]);
		tx[i] = -sinf(an); ty[i] = cosf(an); co[i] = d / (E[i] + G[i] + 1e-9f); mg[i] = sqrtf(l1);
	}
	free(E); free(F); free(G);
}
static void smooth_edges(float *p, int k, int W, int H, int S, float along, int turns, float firm) {
	const size_t N = (size_t)W * H; float *q = malloc(sizeof(float) * N * k), *t = malloc(sizeof(float) * N);
	float *tx = malloc(sizeof(float) * N), *ty = malloc(sizeof(float) * N), *co = malloc(sizeof(float) * N), *mg = malloc(sizeof(float) * N);
	const int R = (int)ceilf(2 * along);
	for (int n = 0; n < turns; n++) {
		field(p, k, W, H, 0.6f * S, tx, ty, co, mg, t); memcpy(q, p, sizeof(float) * N * k);
		for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
			const size_t i = (size_t)y * W + x; if (mg[i] < 0.002f) continue;
			const float sg = along * co[i] * co[i] + 0.3f; float v[4], w = 1; for (int c = 0; c < k; c++) v[c] = p[N * c + i];
			for (int s = -1; s <= 1; s += 2) {   /* the way followed, not a straight line: a curve stays where it is */
				float X = (float)x, Y = (float)y, dx = s * tx[i], dy = s * ty[i];
				for (int j = 1; j <= R; j++) {
					const float f = expf(-j * j / (2 * sg * sg)); if (f < 0.02f) break;
					X += dx; Y += dy; if (X < 0 || Y < 0 || X > W - 1 || Y > H - 1) break;
					const size_t m = (size_t)(Y + 0.5f) * W + (int)(X + 0.5f); const float g = tx[m] * dx + ty[m] * dy < 0 ? -1.0f : 1.0f;
					dx = g * tx[m]; dy = g * ty[m];
					for (int c = 0; c < k; c++) v[c] += f * at(p + N * c, W, H, X, Y);
					w += f;
				}
			}
			for (int c = 0; c < k; c++) q[N * c + i] = v[c] / w;
		}
		memcpy(p, q, sizeof(float) * N * k);
	}
	field(p, k, W, H, 0.4f * S, tx, ty, co, mg, t); memcpy(q, p, sizeof(float) * N * k);
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {   /* across the edge: away from the mean, never past what is beside it */
		const size_t i = (size_t)y * W + x; float a = (mg[i] - 0.006f) / 0.03f; if (a <= 0) continue; if (a > 1) a = 1;
		for (int c = 0; c < k; c++) {
			const float *z = p + N * c, v = z[i]; float lo = v, hi = v, m = v, w = 1;
			for (int j = -S; j <= S; j++) if (j) {
				const float u = at(z, W, H, x - j * ty[i], y + j * tx[i]), f = expf(-j * j / (0.5f * S * S)); m += f * u; w += f;
				if (abs(j) <= S * 3 / 4) { if (u < lo) lo = u; if (u > hi) hi = u; }
			}
			const float o = v + a * firm * (v - m / w); q[N * c + i] = o < lo ? lo : o > hi ? hi : o;
		}
	}
	memcpy(p, q, sizeof(float) * N * k);
	free(q); free(t); free(tx); free(ty); free(co); free(mg);
}
static void up1(const float *s, int w, int h, int S, float *o) {   /* one plane enlarged S times: Catmull-Rom */
	const int W = w * S, H = h * S; float *t = malloc(sizeof(float) * (size_t)W * h);
	for (int x = 0; x < W; x++) {
		const float c = (x + 0.5f) / S - 0.5f; const int i0 = (int)floorf(c); float k[4]; for (int j = 0; j < 4; j++) k[j] = cub(c - (i0 - 1 + j));
		for (int y = 0; y < h; y++) { float v = 0; for (int j = 0; j < 4; j++) v += k[j] * s[(size_t)y * w + clampi(i0 - 1 + j, 0, w - 1)]; t[(size_t)y * W + x] = v; }
	}
	for (int y = 0; y < H; y++) {
		const float c = (y + 0.5f) / S - 0.5f; const int i0 = (int)floorf(c);
		float k[4]; const float *r[4]; for (int j = 0; j < 4; j++) { k[j] = cub(c - (i0 - 1 + j)); r[j] = t + (size_t)clampi(i0 - 1 + j, 0, h - 1) * W; }
		for (int x = 0; x < W; x++) { const float v = k[0] * r[0][x] + k[1] * r[1][x] + k[2] * r[2][x] + k[3] * r[3][x]; o[(size_t)y * W + x] = v < 0 ? 0 : v > 1 ? 1 : v; }
	}
	free(t);
}
#ifndef VK3_SMOOTH_ART   /* (wheels.c takes only what is above, for its pictures) */
/* A Japanese letter from its one-bit picture (b, w x h, 1 = ink) as coverage of W x H (o, 0..1): its outline is the tautest line that stays
 * within half a pixel of the original's edge, so a slant's steps become one straight or evenly bent line and nothing grows or closes. Where an
 * edge is truly flat, or a stroke or a gap is one pixel wide, it moves less. (Blurring the steps away, as the Latin letters have it, left lumps.) */
static void taut(const unsigned char *b, int w, int h, float *o, int W, int H) {
	static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
	const int vw = w + 1; const size_t nv = (size_t)vw * (h + 1); unsigned char *ed = calloc(nv, 1); size_t ne = 0;
	float *acc = calloc((size_t)(W + 2) * H, sizeof(float));
	#define INK(x, y) ((x) >= 0 && (y) >= 0 && (x) < w && (y) < h && b[(size_t)(y) * w + (x)])
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (INK(x, y)) {   /* the edges, each with the ink on the same hand */
		if (!INK(x, y - 1)) ed[(size_t)y * vw + x + 1] |= 4, ne++;
		if (!INK(x, y + 1)) ed[(size_t)(y + 1) * vw + x] |= 1, ne++;
		if (!INK(x - 1, y)) ed[(size_t)y * vw + x] |= 2, ne++;
		if (!INK(x + 1, y)) ed[(size_t)(y + 1) * vw + x + 1] |= 8, ne++;
	}
	int *vx = malloc(sizeof(int) * (ne + 1) * 4), *vy = vx + ne + 1, *dr = vy + ne + 1, *st = dr + ne + 1; float *f = malloc(sizeof(float) * (ne + 1) * 7);
	float *px = f, *py = px + ne + 1, *qx = py + ne + 1, *qy = qx + ne + 1, *ox = qy + ne + 1, *oy = ox + ne + 1, *R = oy + ne + 1;
	for (size_t v0 = 0; v0 < nv; v0++) while (ed[v0]) {
		int x = (int)(v0 % vw), y = (int)(v0 / vw), d = 0, n = 0; while (!(ed[v0] >> d & 1)) d++;
		do {   /* one closed way; where two meet at a corner, the ink stays joined */
			ed[(size_t)y * vw + x] &= ~(1 << d); vx[n] = x; vy[n] = y; dr[n++] = d; x += DX[d]; y += DY[d];
			const int e = ed[(size_t)y * vw + x]; if (!e) break;
			d = e >> ((d + 1) & 3) & 1 ? (d + 1) & 3 : e >> d & 1 ? d : (d + 3) & 3;
		} while ((size_t)n < ne && ((size_t)y * vw + x) != v0);
		if (n < 4) continue;
		if (n == 4) { int l = vx[0], u = vy[0]; for (int i = 1; i < 4; i++) { if (vx[i] < l) l = vx[i]; if (vy[i] < u) u = vy[i]; } if (!INK(l, u)) continue; }   /* (a gap of one pixel is a speck between strokes that touch: closed) */
		int m = 0; for (int i = 0; i < n; i++) if (dr[i] != dr[(i + n - 1) % n]) st[m++] = i;
		for (int k = 0; k < m; k++) {   /* each straight run: how far it may move */
			const int i = st[k], L = ((st[(k + 1) % m] - i) % n + n) % n, t = dr[i], lb = ((i - st[(k + m - 1) % m]) % n + n) % n, la = ((st[(k + 2) % m] - st[(k + 1) % m]) % n + n) % n;
			const int slant = L <= 2 || (dr[(i + n - 1) % n] == dr[(i + L) % n] && lb <= 2 && la <= 2);
			for (int q = 0; q < L; q++) {
				const int c = (i + q) % n; float far = 0.12f;
				if (lb == 1 && dr[(i + 2 * n - 2) % n] == t && 0.5f - 0.45f * q / L > far) far = 0.5f - 0.45f * q / L;   /* (a lone step: spread along the edges it joins) */
				if (la == 1 && dr[(i + L + 1) % n] == t && 0.5f - 0.45f * (L - 1 - q) / L > far) far = 0.5f - 0.45f * (L - 1 - q) / L;
				R[c] = slant ? 0.5f : far; if (n <= 12 && R[c] > 0.12f) R[c] = 0.12f;   /* (a gap or a dot of a pixel or two must stay) */
				if (L < 4) continue;
				const float mx = vx[c] + DX[t] * 0.5f, my = vy[c] + DY[t] * 0.5f, nx = (float)DY[t], ny = (float)-DX[t]; int s[4]; static const float at4[4] = {-1.5f, -0.5f, 0.5f, 1.5f};
				for (int j = 0; j < 4; j++) s[j] = INK((int)floorf(mx + nx * at4[j]), (int)floorf(my + ny * at4[j])) != 0;
				if ((s[0] != s[1] || s[2] != s[3]) && R[c] > 0.2f) R[c] = 0.2f;
			}
		}
		for (int i = 0; i < n; i++) { ox[i] = px[i] = vx[i] + DX[dr[i]] * 0.5f; oy[i] = py[i] = vy[i] + DY[dr[i]] * 0.5f; }
		for (int turn = 0; turn < 301; turn++) {   /* drawn tight; the last turn, free, eases its bends */
			for (int i = 0; i < n; i++) {
				const int a = i ? i - 1 : n - 1, c = i + 1 < n ? i + 1 : 0, aa = a ? a - 1 : n - 1, cc = c + 1 < n ? c + 1 : 0;
				float X, Y;
				if (turn >= 300) { X = 0.1f * (px[a] + px[c]) + 0.8f * px[i]; Y = 0.1f * (py[a] + py[c]) + 0.8f * py[i]; }
				else {
					const float sx = px[a] + px[c], sy = py[a] + py[c];
					X = px[i] + 0.8f * (sx / 4 + (4 * sx - px[aa] - px[cc]) / 12 - px[i]) - ox[i]; Y = py[i] + 0.8f * (sy / 4 + (4 * sy - py[aa] - py[cc]) / 12 - py[i]) - oy[i];
					const float g = fabsf(X) > fabsf(Y) ? fabsf(X) : fabsf(Y), k = g > R[i] ? R[i] / g : 1; X = ox[i] + X * k; Y = oy[i] + Y * k;
				}
				qx[i] = X; qy[i] = Y;
			}
			memcpy(px, qx, sizeof(float) * n); memcpy(py, qy, sizeof(float) * n);
		}
		for (int i = 0; i < n; i++) {   /* the area to the right of each side, row by row: summed along the row, the coverage */
			const int c = i + 1 < n ? i + 1 : 0; float x0 = px[i] * W / w, y0 = py[i] * H / h, x1 = px[c] * W / w, y1 = py[c] * H / h, dir = 1;
			if (y0 == y1) continue;
			if (y0 > y1) { float z = x0; x0 = x1; x1 = z; z = y0; y0 = y1; y1 = z; dir = -1; }
			const float g = (x1 - x0) / (y1 - y0);
			for (int r = (int)floorf(y0) < 0 ? 0 : (int)floorf(y0); r < H && r < y1; r++) {
				const float ya = r > y0 ? (float)r : y0, yb = r + 1 < y1 ? (float)(r + 1) : y1, dy = yb - ya; if (dy <= 0) continue;
				float xa = x0 + (ya - y0) * g, xb = x0 + (yb - y0) * g; if (xa > xb) { const float z = xa; xa = xb; xb = z; }
				if (xa < 0) xa = 0; if (xb < xa) xb = xa; if (xb > W) xb = (float)W; if (xa > xb) xa = xb;
				float *z = acc + (size_t)r * (W + 2); const int i0 = (int)xa, i1 = (int)xb; const float D = dir * dy;
				if (i0 == i1) { const float mid = (xa + xb) / 2 - i0; z[i0] += D * (1 - mid); z[i0 + 1] += D * mid; continue; }
				float done = 0; const float per = 1 / (xb - xa);
				for (int j = i0; j <= i1; j++) {   /* the part of the side that lies in this pixel's column */
					const float ua = xa > j ? xa : (float)j, ub = xb < j + 1 ? xb : (float)(j + 1), part = (ub - ua) * per, mid = (ua + ub) / 2 - j;
					z[j] += D * part * (1 - mid); z[j + 1] += D * part * mid; done += part;
				}
				(void)done;
			}
		}
	}
	for (int r = 0; r < H; r++) { float s = 0; for (int x = 0; x < W; x++) { s += acc[(size_t)r * (W + 2) + x]; const float v = fabsf(s); o[(size_t)r * W + x] = v > 1 ? 1 : v; } }
	#undef INK
	free(ed); free(acc); free(vx); free(f);
}
#define SMOOTH_S 4
/* one letter (w x h, 0..1) with a margin of SMOOTH_M of its pixels round it: SMOOTH_S times the size */
#define SMOOTH_M 3
typedef struct { unsigned code; int w, h; float *p; } SmoothGlyph;
static const SmoothGlyph *smooth_glyph(const OverlayGlyph *q, const unsigned char *page) {
	static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static SmoothGlyph *kept[65536];   /* (each made once) */
	if (q->code >= 65536 || q->w <= 0 || q->h <= 0) return NULL;
	pthread_mutex_lock(&m);
	SmoothGlyph *r = kept[q->code];
	if (!r && (r = calloc(1, sizeof *r))) {
		const int w = q->w + 2 * SMOOTH_M, h = q->h + 2 * SMOOTH_M, W = w * SMOOTH_S, H = h * SMOOTH_S;
		float *c = calloc((size_t)w * h, sizeof(float)), *o = malloc(sizeof(float) * (size_t)W * H), *t = malloc(sizeof(float) * (size_t)W * H);
		for (int y = 0; y < q->h; y++) for (int x = 0; x < q->w; x++) c[(size_t)(y + SMOOTH_M) * w + x + SMOOTH_M] = page[(size_t)(q->y + y) * 512 + q->x + x] / 255.0f;
		if (q->code >= 0x3000 && q->code < 0xff00) {   /* Japanese */
			unsigned char *b = malloc((size_t)w * h); for (size_t i = 0; i < (size_t)w * h; i++) b[i] = c[i] > 0.4f;
			taut(b, w, h, o, W, H); free(b);
		} else {
			const float sg = 4.6f * SMOOTH_S / 8;
			up1(c, w, h, SMOOTH_S, o); gauss(o, W, H, sg, t); smooth_edges(o, 1, W, H, SMOOTH_S, 2.8f * sg, 4, 2.0f);
			for (size_t i = 0; i < (size_t)W * H; i++) { const float v = (o[i] - 0.44f) * 4 + 0.5f; o[i] = v < 0 ? 0 : v > 1 ? 1 : v; }
		}
		free(c); free(t); r->code = q->code; r->w = W; r->h = H; r->p = o; kept[q->code] = r;
	}
	pthread_mutex_unlock(&m); return r;
}
#endif
