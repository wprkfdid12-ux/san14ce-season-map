#!/bin/bash
# SeasonGfx (the game folder's d3d11.dll): build.sh out.dll
set -e
D=$(cd "$(dirname "$0")" && pwd); O=${1:-$D/d3d11.dll}; T=$(mktemp -d)
F="--target=x86_64-pc-windows-msvc -O2 -ffreestanding -fno-stack-protector -fno-builtin -fno-math-errno -Wall -Wno-unused-function"
clang $F -c "$D/sgx.c" -o $T/sgx.obj
clang --target=x86_64-pc-windows-msvc -c "$D/thunks.S" -o $T/thunks.obj
llvm-dlltool -m i386:x86-64 -d "$D/k32g.def" -l $T/k32g.lib
llvm-dlltool -m i386:x86-64 -d "$D/u32g.def" -l $T/u32g.lib
lld-link /nologo /dll /entry:DllMain /nodefaultlib /def:"$D/sgx.def" /map:"${O%.dll}.map" /out:"$O" $T/sgx.obj $T/thunks.obj $T/k32g.lib $T/u32g.lib
rm -rf $T
python3 "$D/check_pe.py" "$O" "${O%.dll}.map"
