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
#define SMOOTH_S 4
/* one letter (w x h, 0..1) with a margin of SMOOTH_M of its pixels round it: SMOOTH_S times the size */
#define SMOOTH_M 3
typedef struct { unsigned code; int w, h; float *p; } SmoothGlyph;
static const SmoothGlyph *smooth_glyph(const OverlayGlyph *q, const unsigned char *page) {
	static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static SmoothGlyph *kept[256];   /* (Latin letters: each made once) */
	if (q->code >= 256 || q->w <= 0 || q->h <= 0) return NULL;
	pthread_mutex_lock(&m);
	SmoothGlyph *r = kept[q->code];
	if (!r && (r = calloc(1, sizeof *r))) {
		const int w = q->w + 2 * SMOOTH_M, h = q->h + 2 * SMOOTH_M, W = w * SMOOTH_S, H = h * SMOOTH_S;
		float *c = calloc((size_t)w * h, sizeof(float)), *o = malloc(sizeof(float) * (size_t)W * H), *t = malloc(sizeof(float) * (size_t)W * H);
		for (int y = 0; y < q->h; y++) for (int x = 0; x < q->w; x++) c[(size_t)(y + SMOOTH_M) * w + x + SMOOTH_M] = page[(size_t)(q->y + y) * 512 + q->x + x] / 255.0f;
		const float sg = 4.6f * SMOOTH_S / 8;
		up1(c, w, h, SMOOTH_S, o); gauss(o, W, H, sg, t); smooth_edges(o, 1, W, H, SMOOTH_S, 2.8f * sg, 4, 2.0f);
		for (size_t i = 0; i < (size_t)W * H; i++) { const float v = (o[i] - 0.44f) * 4 + 0.5f; o[i] = v < 0 ? 0 : v > 1 ? 1 : v; }
		free(c); free(t); r->code = q->code; r->w = W; r->h = H; r->p = o; kept[q->code] = r;
	}
	pthread_mutex_unlock(&m); return r;
}
