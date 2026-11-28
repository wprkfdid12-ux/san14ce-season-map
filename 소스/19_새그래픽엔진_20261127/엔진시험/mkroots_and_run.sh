#!/bin/bash
# v26k57 engine host test: makes the test game folders and runs every scenario (Linux, gcc/clang; no Windows, no GPU).
#   $1 = a package's game\ShaderFixes folder (the shipped .bin / .dds), $2 = (optional) a d3d call record for 'replay'
#   $3 = (optional) the built d3d11.dll for pe_run (default ../engine/out/d3d11.dll): the shipped file itself run on this CPU
#        (the map expansion helper's SAN14CE_MapExpand_d3d.txt from a game folder)
set -e
D=$(cd "$(dirname "$0")" && pwd); cd "$D"; SF=$(cd "$1" && pwd); REC=$2; DLL=${3:-$D/../engine/out/d3d11.dll}
./build_host.sh
rm -rf root; mkdir -p root; cp -r "$SF" root/ShaderFixes
mk() { rm -rf $1; mkdir -p $1; ln -s "$D/root/ShaderFixes" $1/ShaderFixes; }
# low (v26k57b 11-28: the choice was taken out): an old ini with Quality=1 and old low files left over - they must change nothing
rm -rf root_low; mkdir -p root_low/SAN14Mods/SeasonGfx; cp -r root/ShaderFixes root_low/
for h in d3e1f71e809bac74 9addb6cb884c7a7c; do (cat root/ShaderFixes/$h-ps_replace.bin; printf 'LOW') > root_low/ShaderFixes/$h-ps_replace_low.bin; done
printf '[Gfx]\r\nQuality=1\r\n' > root_low/SAN14Mods/SeasonGfx/SeasonGfx.ini
mk root_dis; mkdir -p root_dis/SAN14Mods/SeasonGfx; printf '[Gfx]\r\nEnabled=0\r\n' > root_dis/SAN14Mods/SeasonGfx/SeasonGfx.ini
mk root_p; mk root_mig; printf '; AUTOMATICALLY GENERATED FILE - DO NOT EDIT\n[Constants]\n$month = 4\n$xun = 2\n' > root_mig/d3dx_user.ini
rm -rf root_broken; mkdir -p root_broken
mk root_m1; mk root_m2; mk root_rp; mk root_ns; mk root_k; mk root_dm; mk root_ov
run() { echo "== $*"; ./harness "$@" 2>&1 | grep -E "FAIL|checks|TRAP|replay:|notice" || true; }
run root basic; run root_low low; run root_ov overlay; run root_m1 mods ai-last; run root_m2 mods ai-first
[ -n "$REC" ] && run root_rp replay "$REC"
run root_k keys; run root_ns nosync; run root_dis disabled; run root_p persist1; run root_p persist2; run root_mig migoto; run root_broken broken; run root_dm dummy
for m in basic dummy; do echo "== pe_run $m"; rm -rf root_pe; mkdir -p root_pe; ln -s "$D/root/ShaderFixes" root_pe/ShaderFixes; ./pe_run "$DLL" root_pe $m 2>&1 | grep -E "FAIL|checks|FAULT|no stand-in" || true; done
