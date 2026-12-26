#!/bin/bash
# Generate a ppc/ with every register option OFF, for tools/find_local_register_hazards.py.
#
# WHY THIS EXISTS. The hazard check reasons about the `ctx.rN` spelling and about the
# mfmsr statements, so it cannot see a register the recompiler already emits as a C++
# local, or an mfmsr it no longer emits. With an option ON in config/CaseWest.toml the
# real ppc/ is blind to exactly what the gate is about. This writes a copy of the config
# with the options off (and without local_sync and caller_lr, which only matter when they
# are on) next to the real one, so every relative path in it still resolves, and
# recompiles into a separate directory.
#
# WHERE IT MAY WRITE. The recompiler overwrites and deletes ppc_recomp files in its output
# directory, and several checkouts of this repository can sit side by side with the ppc/
# of another build in each. So the output must be an ignored directory of THIS checkout,
# other than ppc/ itself, or a directory that belongs to no git checkout at all. Links are
# resolved first. Anything else is refused before a file is touched.
#
# usage: tools/gen_ppc_options_off.sh [OUT_DIR]     (default build-options-off/ here)
#        python3 tools/find_local_register_hazards.py --ppc OUT_DIR
#
# From Case Zero 5afe659; the output check is new here.
set -euo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd -P)"
OUT="$(python3 -c 'import os,sys; print(os.path.realpath(sys.argv[1]))' "${1:-$REPO/build-options-off}")"
RECOMP="${XENON_RECOMP:-$HOME/GithubRepo/XenonRecomp/build/XenonRecomp/XenonRecomp}"
CTX="${XENON_CONTEXT:-$HOME/GithubRepo/XenonRecomp/XenonUtils/ppc_context.h}"

refuse() { echo "refusing to write to $OUT: $1" >&2; exit 2; }
near="$OUT"
while [ ! -d "$near" ]; do near="$(dirname "$near")"; done
top="$(git -C "$near" rev-parse --show-toplevel 2>/dev/null || true)"
if [ -n "$top" ]; then
    top="$(cd "$top" && pwd -P)"
    [ "$top" = "$REPO" ] || refuse "it is inside another checkout, $top"
    # Compared in lower case: PPC/ is ppc/ on a Mac.
    case "$(printf '%s/' "${OUT#"$REPO"/}" | tr '[:upper:]' '[:lower:]')" in
        ppc/*) refuse "that is the ppc/ the build uses" ;;
        assets/*) refuse "that is the game data" ;;
    esac
    git -C "$REPO" check-ignore -q "$OUT/ppc_recomp.0.cpp" || refuse "git does not ignore it"
elif [ "$(git -C "$near" rev-parse --is-inside-git-dir 2>/dev/null || true)" = true ]; then
    refuse "it is inside a .git directory"
fi
# A generated file that is itself a link would send the write through it.
if [ -d "$OUT" ] && [ -n "$(find "$OUT" -maxdepth 1 -type l | head -1)" ]; then
    refuse "it contains links"
fi

mkdir -p "$OUT"
CFG="$REPO/config/.CaseWest_options_off.$$.toml"
trap 'rm -f "$CFG"' EXIT
sed -E \
    -e 's/^(skip_lr|skip_msr|[a-z_]+_as_local)[[:space:]]*=[[:space:]]*true/\1 = false/' \
    -e '/^(local_sync|caller_lr)_file_path/d' \
    -e "s#^out_directory_path[[:space:]]*=.*#out_directory_path = \"$OUT\"#" \
    "$REPO/config/CaseWest.toml" > "$CFG"
if grep -qE '^[[:space:]]*([a-z_]+_as_local|skip_msr|skip_lr)[[:space:]]*=[[:space:]]*true' "$CFG"; then
    echo "an option is still on in $CFG" >&2; exit 1
fi
grep -qxF "out_directory_path = \"$OUT\"" "$CFG" || { echo "output path not set in $CFG" >&2; exit 1; }
(cd "$REPO/config" && "$RECOMP" "$(basename "$CFG")" "$CTX" > "$OUT/recomp.log" 2>&1)
if grep -E 'ERROR|jump outside function' "$OUT/recomp.log" >&2; then
    echo "the recompiler reported the lines above ($OUT/recomp.log)" >&2; exit 1
fi
if grep -q PPC_CONFIG_SKIP "$OUT/ppc_config.h" || grep -q '^#define PPC_CONFIG_.*AS_LOCAL' "$OUT/ppc_config.h"; then
    echo "an option is still on in $OUT/ppc_config.h" >&2; exit 1
fi
echo "options-off ppc/ in $OUT ($(ls "$OUT"/ppc_recomp.*.cpp | wc -l | tr -d ' ') files)"
