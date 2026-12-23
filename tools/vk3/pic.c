/* Pictures for signs.py: the game's block textures read, enlarged 4x with firm edges, painted on, written as BC3.
 * Built by signs.py itself with the project's clang into work/pic.dll. A canvas is premultiplied float RGBA. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define API __declspec(dllexport)
typedef uint8_t u8;
static unsigned mor(unsigned x, unsigned y) { unsigned r = 0; for (int b = 0; b < 12; b++) r |= ((x >> b) & 1) << (2 * b) | ((y >> b) & 1) << (2 * b + 1); return r; }

static void block(const u8 *p, int fmt, u8 o[16][4]) {   /* fmt 0 BC1, 1 BC2, 2 BC3 */
	const u8 *c = fmt ? p + 8 : p;
	const unsigned c0 = c[0] | c[1] << 8, c1 = c[2] | c[3] << 8, ix = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
	const unsigned q[2] = {c0, c1}; int pal[4][4];
	for (int i = 0; i < 2; i++) { pal[i][0] = (q[i] >> 11 & 31) * 255 / 31; pal[i][1] = (q[i] >> 5 & 63) * 255 / 63; pal[i][2] = (q[i] & 31) * 255 / 31; pal[i][3] = 255; }
	const int three = !fmt && c0 <= c1;
	for (int i = 0; i < 3; i++) {
		pal[2][i] = three ? (pal[0][i] + pal[1][i]) / 2 : (2 * pal[0][i] + pal[1][i]) / 3;
		pal[3][i] = three ? 0 : (pal[0][i] + 2 * pal[1][i]) / 3;
	}
	pal[2][3] = 255; pal[3][3] = three ? 0 : 255;
	int al[8]; uint64_t ab = 0;
	if (fmt == 2) {
		al[0] = p[0]; al[1] = p[1];
		if (al[0] > al[1]) for (int i = 1; i < 7; i++) al[i + 1] = ((7 - i) * al[0] + i * al[1]) / 7;
		else { for (int i = 1; i < 5; i++) al[i + 1] = ((5 - i) * al[0] + i * al[1]) / 5; al[6] = 0; al[7] = 255; }
		memcpy(&ab, p + 2, 6);
	} else if (fmt == 1) memcpy(&ab, p, 8);
	for (int i = 0; i < 16; i++) {
		const int *s = pal[ix >> (2 * i) & 3];
		o[i][0] = (u8)s[0]; o[i][1] = (u8)s[1]; o[i][2] = (u8)s[2];
		o[i][3] = (u8)(fmt == 2 ? al[ab >> (3 * i) & 7] : fmt == 1 ? (int)(ab >> (4 * i) & 15) * 17 : s[3]);
	}
}
/* w, h: the picture; its data lie in the power-of-two sides around it, blocks in Morton order over squares */
API int pic_dec(const u8 *d, int len, int w, int h, int fmt, u8 *out) {
	int W = 4, H = 4; while (W < w) W *= 2; while (H < h) H *= 2;
	const int bw = W / 4, bh = H / 4, s = bw < bh ? bw : bh, bs = fmt ? 16 : 8;
	if (len < bw * bh * bs) return 0;
	for (int by = 0; by < (h + 3) / 4; by++) for (int bx = 0; bx < (w + 3) / 4; bx++) {
		u8 o[16][4]; block(d + (size_t)((bx / s + by / s * (bw / s)) * s * s + mor(by % s, bx % s)) * bs, fmt, o);
		for (int i = 0; i < 16; i++) { const int x = bx * 4 + i % 4, y = by * 4 + i / 4; if (x < w && y < h) memcpy(out + 4 * ((size_t)y * w + x), o[i], 4); }
	}
	return 1;
}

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
API void pic_up(const u8 *src, int w, int h, int S, float *dst) {
	const size_t n = (size_t)w * h, N = n * S * S; float *c = malloc(sizeof(float) * n), *o = malloc(sizeof(float) * N * 4);
	for (int k = 0; k < 4; k++) {
		for (size_t i = 0; i < n; i++) c[i] = src[4 * i + 3] / 255.0f * (k < 3 ? src[4 * i + k] / 255.0f : 1);
		up1(c, w, h, S, o + N * k);
	}
	smooth_edges(o, 4, w * S, h * S, S, 0.9f * S, 3, 2.0f);
	for (size_t i = 0; i < N; i++) for (int k = 0; k < 4; k++) dst[4 * i + k] = k < 3 && o[N * k + i] > o[N * 3 + i] ? o[N * 3 + i] : o[N * k + i];
	free(c); free(o);
}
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
/* a line of Japanese letters (w x h, one bit deep) as coverage of W x H */
API void pic_taut(const u8 *s, int w, int h, u8 *d, int W, int H) {
	const size_t n = (size_t)w * h, N = (size_t)W * H; u8 *b = malloc(n); float *o = malloc(sizeof(float) * N);
	for (size_t i = 0; i < n; i++) b[i] = s[i] > 100;
	taut(b, w, h, o, W, H); for (size_t i = 0; i < N; i++) d[i] = (u8)(255 * o[i] + 0.5f);
	free(b); free(o);
}
/* a font's line (w x h) as coverage of W x H, its outline smooth; sg: how much is rounded off first, in eighths of the font's pixel */
API void pic_line(const u8 *s, int w, int h, u8 *d, int W, int H, float sg, float mid) {
	const size_t n = (size_t)w * h, M = n * 64, N = (size_t)W * H; float *c = malloc(sizeof(float) * n), *o = malloc(sizeof(float) * M), *t = malloc(sizeof(float) * M);
	for (size_t i = 0; i < n; i++) c[i] = s[i] / 255.0f;
	up1(c, w, h, 8, o); gauss(o, w * 8, h * 8, sg, t); smooth_edges(o, 1, w * 8, h * 8, 8, 2.8f * sg, 4, 2.0f);
	for (size_t i = 0; i < M; i++) { float v = (o[i] - mid) * 4 + 0.5f; o[i] = v < 0 ? 0 : v > 1 ? 1 : v; }
	const float fx = w * 8.0f / W, fy = h * 8.0f / H;
	for (size_t i = 0; i < N; i++) {   /* the mean of the area under the pixel */
		const float x = (i % W) * fx, y = (i / W) * fy; float v = 0;
		for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) v += at(o, w * 8, h * 8, x + (a + 0.5f) * fx / 4 - 0.5f, y + (b + 0.5f) * fy / 4 - 0.5f);
		d[i] = (u8)(255 * v / 16 + 0.5f);
	}
	free(c); free(o); free(t);
}

/* coverage (bytes): grown r px each way (round), then blurred by 3 box passes of radius b */
API void pic_soft(u8 *c, int w, int h, int r, int b) {
	const size_t n = (size_t)w * h; u8 *t = malloc(n);
	if (r > 0) {
		memset(t, 0, n);
		for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
			const u8 v = c[(size_t)y * w + x]; if (!v) continue;
			for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
				if (i * i + j * j > r * r + r || x + i < 0 || x + i >= w || y + j < 0 || y + j >= h) continue;
				u8 *q = t + (size_t)(y + j) * w + x + i; if (v > *q) *q = v;
			}
		}
		memcpy(c, t, n);
	}
	for (int p = 0; b > 0 && p < 6; p++) {
		const int hz = !(p & 1), len = hz ? w : h, lines = hz ? h : w, st = hz ? 1 : w;
		for (int l = 0; l < lines; l++) {
			u8 *q = c + (hz ? (size_t)l * w : (size_t)l); int acc = 0;
			for (int i = 0; i < len; i++) t[i] = q[(size_t)i * st];
			for (int i = 0; i <= b && i < len; i++) acc += t[i];
			for (int i = 0; i < len; i++) { q[(size_t)i * st] = (u8)(acc / (2 * b + 1)); if (i + b + 1 < len) acc += t[i + b + 1]; if (i - b >= 0) acc -= t[i - b]; }
		}
	}
	free(t);
}
/* of a letter only the rim turned to (-dx, -dy) is left: the light, or with the signs turned the shade, on a raised edge */
API void pic_rim(u8 *c, int w, int h, int dx, int dy, int b) {
	const size_t n = (size_t)w * h; u8 *t = malloc(n); memcpy(t, c, n); pic_soft(t, w, h, 0, b);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		const int X = x - dx, Y = y - dy; const int v = X < 0 || Y < 0 || X >= w || Y >= h ? 0 : t[(size_t)Y * w + X];
		u8 *q = c + (size_t)y * w + x; *q = (u8)(*q * (255 - v) / 255);
	}
	free(t);
}
/* coverage over the canvas, its colour running from top (row y0) to bottom (row y1) */
API void pic_paint(float *d, int W, int H, const u8 *c, int w, int h, int x0, int y0, const float *top, const float *bot, int g0, int g1, float a) {
	for (int y = 0; y < h; y++) {
		if (y0 + y < 0 || y0 + y >= H) continue;
		float f = g1 > g0 ? (float)(y - g0) / (g1 - g0) : 0; f = f < 0 ? 0 : f > 1 ? 1 : f;
		for (int x = 0; x < w; x++) {
			const float k = c[(size_t)y * w + x] / 255.0f * a; if (k <= 0 || x0 + x < 0 || x0 + x >= W) continue;
			float *q = d + 4 * ((size_t)(y0 + y) * W + x0 + x);
			for (int i = 0; i < 3; i++) q[i] = (top[i] + (bot[i] - top[i]) * f) * k + q[i] * (1 - k);
			q[3] = k + q[3] * (1 - k);
		}
	}
}
/* coverage turned by an angle about its point (px, py), laid with that point at (cx, cy) of a w x h plane (max) */
API void pic_turn(const u8 *s, int sw, int sh, float px, float py, float ang, u8 *d, int w, int h, float cx, float cy) {
	const float co = cosf(ang), si = sinf(ang);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		const float X = x + 0.5f - cx, Y = y + 0.5f - cy, u = co * X + si * Y + px - 0.5f, v = -si * X + co * Y + py - 0.5f;
		const int i = (int)floorf(u), j = (int)floorf(v); if (i < 0 || j < 0 || i + 1 >= sw || j + 1 >= sh) continue;
		const float fu = u - i, fv = v - j; const u8 *q = s + (size_t)j * sw + i;
		const float r = (q[0] * (1 - fu) + q[1] * fu) * (1 - fv) + (q[sw] * (1 - fu) + q[sw + 1] * fu) * fv;
		u8 *o = d + (size_t)y * w + x; if (r > *o) *o = (u8)r;
	}
}

/* ---- BC3 with mip levels ---- */
static unsigned p565(const float *c) {
	const int r = (int)(c[0] * 31 / 255 + 0.5f), g = (int)(c[1] * 63 / 255 + 0.5f), b = (int)(c[2] * 31 / 255 + 0.5f);
	return (unsigned)(clampi(r, 0, 31) << 11 | clampi(g, 0, 63) << 5 | clampi(b, 0, 31));
}
static void enc_block(u8 px[16][4], u8 *o) {
	int a0 = 0, a1 = 255; for (int i = 0; i < 16; i++) { if (px[i][3] > a0) a0 = px[i][3]; if (px[i][3] < a1) a1 = px[i][3]; }
	o[0] = (u8)a0; o[1] = (u8)a1; uint64_t ab = 0;
	if (a0 > a1) for (int i = 0; i < 16; i++) { const int t = ((a0 - px[i][3]) * 7 + (a0 - a1) / 2) / (a0 - a1); ab |= (uint64_t)(t == 0 ? 0 : t == 7 ? 1 : t + 1) << (3 * i); }
	memcpy(o + 2, &ab, 6);
	float m[3] = {0}, wt = 0, cv[6] = {0}, ax[3] = {1, 1, 1};   /* colours weighed by their alpha: what is clear does not count */
	for (int i = 0; i < 16; i++) { const float k = px[i][3] + 0.01f; wt += k; for (int c = 0; c < 3; c++) m[c] += k * px[i][c]; }
	for (int c = 0; c < 3; c++) m[c] /= wt;
	for (int i = 0; i < 16; i++) { const float k = px[i][3] + 0.01f, r = px[i][0] - m[0], g = px[i][1] - m[1], b = px[i][2] - m[2]; cv[0] += k * r * r; cv[1] += k * r * g; cv[2] += k * r * b; cv[3] += k * g * g; cv[4] += k * g * b; cv[5] += k * b * b; }
	for (int n = 0; n < 8; n++) {
		const float x = cv[0] * ax[0] + cv[1] * ax[1] + cv[2] * ax[2], y = cv[1] * ax[0] + cv[3] * ax[1] + cv[4] * ax[2], z = cv[2] * ax[0] + cv[4] * ax[1] + cv[5] * ax[2];
		const float l = fmaxf(fabsf(x), fmaxf(fabsf(y), fabsf(z))); if (l < 1e-6f) break; ax[0] = x / l; ax[1] = y / l; ax[2] = z / l;
	}
	const float q = ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]; float lo = 0, hi = 0;
	for (int i = 0; i < 16; i++) if (px[i][3]) { const float t = ((px[i][0] - m[0]) * ax[0] + (px[i][1] - m[1]) * ax[1] + (px[i][2] - m[2]) * ax[2]) / q; if (t < lo) lo = t; if (t > hi) hi = t; }
	float e[2][3]; for (int c = 0; c < 3; c++) { e[0][c] = m[c] + hi * ax[c]; e[1][c] = m[c] + lo * ax[c]; }
	unsigned c0 = p565(e[0]), c1 = p565(e[1]), ix = 0; if (c0 < c1) { const unsigned t = c0; c0 = c1; c1 = t; }
	u8 pr[16] = {0}, out[16][4]; pr[8] = (u8)c0; pr[9] = (u8)(c0 >> 8); pr[10] = (u8)c1; pr[11] = (u8)(c1 >> 8); pr[12] = 0xE4; block(pr, 2, out);
	if (c0 != c1) for (int i = 0; i < 16; i++) {
		int bd = 1 << 30, bi = 0;
		for (int k = 0; k < 4; k++) { int d = 0; for (int c = 0; c < 3; c++) { const int v = out[k][c] - px[i][c]; d += v * v; } if (d < bd) { bd = d; bi = k; } }
		ix |= (unsigned)bi << (2 * i);
	}
	memcpy(o + 8, pr + 8, 4); memcpy(o + 12, &ix, 4);
}
/* canvas -> all levels down to 4 px; returns the bytes written, *levels their number */
API int pic_bc3(const float *cv, int W, int H, u8 *out, int *levels) {
	float *a = malloc(sizeof(float) * 4 * (size_t)W * H); memcpy(a, cv, sizeof(float) * 4 * (size_t)W * H); u8 *o = out; int n = 0;
	for (;;) {
		for (int by = 0; by < H; by += 4) for (int bx = 0; bx < W; bx += 4, o += 16) {
			u8 px[16][4];
			for (int i = 0; i < 16; i++) {
				const float *q = a + 4 * ((size_t)clampi(by + i / 4, 0, H - 1) * W + clampi(bx + i % 4, 0, W - 1)), al = q[3];
				for (int c = 0; c < 3; c++) { const float v = al > 0.002f ? q[c] / al : 0; px[i][c] = (u8)(v < 0 ? 0 : v > 1 ? 255 : v * 255 + 0.5f); }
				px[i][3] = (u8)(al < 0 ? 0 : al > 1 ? 255 : al * 255 + 0.5f);
			}
			enc_block(px, o);
		}
		n++; if (W <= 4 || H <= 4) break;
		const int w = W / 2, h = H / 2;
		for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 4; c++)
			a[4 * ((size_t)y * w + x) + c] = (a[4 * ((size_t)2 * y * W + 2 * x) + c] + a[4 * ((size_t)2 * y * W + 2 * x + 1) + c] + a[4 * ((size_t)(2 * y + 1) * W + 2 * x) + c] + a[4 * ((size_t)(2 * y + 1) * W + 2 * x + 1) + c]) / 4;
		W = w; H = h;
	}
	free(a); *levels = n; return (int)(o - out);
}
