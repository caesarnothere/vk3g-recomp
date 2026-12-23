#!/bin/sh
# patches/nativ-runtime, in order, on an untouched Nativ: is the result what we build from? Before a release.
#   sh tools/check-patches.sh <Nativ's Windows .zip> <empty temp folder>
ROOT=$(cd "$(dirname "$0")/.." && pwd); OURS="$ROOT/external/nativ-win/ProjectNativ"; bad=0
"$ROOT/external/7zip/7z.exe" x -bso0 -bsp0 -o"$2" "$1" '-x!*/toolchain' '-x!*/python' || exit 2
cd "$2/ProjectNativ" || exit 2
git init -q . && git config core.autocrlf false
for f in "$ROOT"/patches/nativ-runtime/*.patch; do
	# (the runtime's tests are not in the Windows version)
	git apply --ignore-whitespace --whitespace=nowarn '--exclude=runtime/tests/*' "$f" || { echo "DOES NOT APPLY: ${f##*/}"; bad=1; }
done
for d in runtime recompiler pipeline decrypt; do
	diff -rq --strip-trailing-cr -x __pycache__ -x seeds "$d" "$OURS/$d" && continue; bad=1
done
[ $bad = 0 ] && echo "all patches apply, the result is ours"; exit $bad
