#!/bin/bash
# DEFAULT.XBE -> ncaa06/src/recomp/gen (after changing seed_functions.json or the lifter); then analysis/build.sh
set -e; cd "$(dirname "$0")/../xboxrecomp"; X=../game_files/DEFAULT.XBE; P="py -3"
S=""; [ -f ../analysis/seed_functions.json ] && S="--seed-functions ../analysis/seed_functions.json"
[ "$1" = nodis ] || $P -m tools.disasm $X --text-only --extra-sections "D3D,XGRPH,XNET,XONLINE,D3DX,DSOUND,XPP,DOLBY" $S > ../analysis/disasm.log 2>&1
$P -m tools.func_id $X > ../analysis/func_id.log 2>&1
$P -m tools.abi_analysis $X > ../analysis/abi.log 2>&1
(cd ..; $P analysis/apply_xdk_names.py)
$P -m tools.recomp $X --all --split 250 --gen-dir ../ncaa06/src/recomp/gen --exclude-manual ../ncaa06/src/hle.c > ../analysis/recomp.log 2>&1
