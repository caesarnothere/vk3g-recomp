/* Every shader program of the game (gxp_all.py's folder) through Nativ's translator, without the game: which ones it does not
 * cover -- those are drawn on the CPU (a few frames a second).  gxp_check <folder> [-v <hash>: its instructions with operands]
 * Built by tools\vk3\gxp_check.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include "rt.h"
#include "usse.h"
#include "usse_internal.h"
#include "usse_spirv.h"
#include "usse.c"   /* (the decoder itself: its program structure is private) */
uint32_t recomp_watch_lo, recomp_watch_hi; void recomp_watch_write(uint32_t a, uint32_t v, int w) {}
uint8_t *recomp_mem;
static void opnd(const char *n, const UOperand *o) { static const char *const bk[] = {"r","pa","sa","o","i","c","#","idx","ix1","ix2","g","sp","-"}; if (o->bank != BK_NONE) printf(" %s=%s%d.t%d%s", n, bk[o->bank], o->num, o->type, o->negabs ? "~" : ""); }
int main(int c, char **v) {
	recomp_mem = calloc(1, 64u << 20); const uint32_t at = 0x100000; const char *show = c > 3 ? v[3] : 0;
	usse_spirv_set_canonical_varyings(1); usse_spirv_set_fetch_mode(1);
	DIR *d = opendir(v[1]); struct dirent *e; int n = 0, bad = 0, unsup = 0;
	while ((e = readdir(d))) {
		char p[1024]; if (!strstr(e->d_name, ".gxp") || (show && strncmp(e->d_name, show, strlen(show)))) continue;
		snprintf(p, sizeof p, "%s/%s", v[1], e->d_name); FILE *f = fopen(p, "rb"); memset(G(at), 0, 2u << 20); const uint32_t sz = (uint32_t)fread(G(at), 1, 1u << 20, f); fclose(f);
		if (!usse_gxp_sane(G(at), sz)) { printf("%s\tnot a program\n", e->d_name); continue; }
		UsseProgram *q = usse_decode_uncached(at); const int fr = usse_is_fragment(q); n++;
		const UsseFragLayout *fl = fr ? usse_fragment_layout(q) : 0; const UsseVertexLayout *vl = fr ? 0 : usse_vertex_layout(q);
		static UsseDraw u; memset(&u, 0, sizeof u); usse_setup_registers(q, &u, 0, 0);
		uint32_t sa[256]; for (int i = 0; i < 256; i++) sa[i] = u.sa_unit[i] ? u.sa_unit[i] - 1u : u.sa[i].u;
		int su[16], ns = 0; const uint32_t cube = fr ? usse_spirv_predict_cube(q, fl, sa) : 0;
		if (!usse_supported(q)) unsup++;
		SpirvModule m = usse_spirv_translate(q, vl, fl, sa, 16, su, &ns, 0, cube, 0, 0);
		if (!m.ok) { bad++; printf("%s\t%s\t%s\n", e->d_name, fr ? "fragment" : "vertex", m.err); }
		if (show) { printf("%s\n", fr ? "fragment" : "vertex"); const UOp *o = q->prim; for (int i = 0; i < q->nprim; i++, o++) { printf("%3d %016llx op%d sub%d/%d p%d m%x rep%d a%d,%d,%d,%d", i, (unsigned long long)o->raw, o->op, o->sub, o->sub2, o->pred_kind * 10 + o->pred_reg, o->mask, o->reps, o->args[0], o->args[1], o->args[2], o->args[3]); opnd("d", &o->dst); opnd("s0", &o->s0); opnd("s1", &o->s1); opnd("s2", &o->s2); printf("\n"); } }
		usse_spirv_free(&m); usse_program_free(q);
	}
	printf("%d programs, %d not translated, %d with an instruction even the CPU path does not know\n", n, bad, unsup); return 0;
}
