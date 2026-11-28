#!/bin/bash
# SAN14_SeasonRules.dll exactly as the shipped builds are made (KERNEL32.dll / USER32.dll import names, linked as rel.dll)
# usage: build57.sh out.dll [-DSEASON_TEST]
set -e
D=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d)
clang --target=x86_64-pc-windows-msvc -O2 -c -ffreestanding -fno-stack-protector -mno-stack-arg-probe -fno-builtin -fno-math-errno $2 "$D/season_rules_v26.c" -o $T/sr.obj
sed 's/^LIBRARY .*/LIBRARY KERNEL32.dll/' "$D/k32r.def" > $T/k.def; sed 's/^LIBRARY .*/LIBRARY USER32.dll/' "$D/u32r.def" > $T/u.def
llvm-dlltool -m i386:x86-64 -d $T/k.def -l $T/k.lib; llvm-dlltool -m i386:x86-64 -d $T/u.def -l $T/u.lib
(cd $T && lld-link /nologo /dll /entry:DllMain /nodefaultlib sr.obj k.lib u.lib /out:rel.dll)
cp $T/rel.dll "$1"; rm -rf $T
