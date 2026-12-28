# builds work/gxpchk/gxp_check.exe (from the project folder): bash tools/vk3/gxp_check.sh
P=external/nativ-win/ProjectNativ; R=$P/runtime
I=""; for d in core gfx audio media input net ui platform debug; do I="$I -I$R/$d"; done
"$P/toolchain/llvm-mingw/bin/clang.exe" -O1 -std=gnu11 -w $I -I$P/recompiler -I$P -o work/gxpchk/gxp_check.exe tools/vk3/gxp_check.c $R/gfx/usse_spirv.c "$@"
