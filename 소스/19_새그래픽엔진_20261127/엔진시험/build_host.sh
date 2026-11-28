#!/bin/bash
set -e
D=$(cd "$(dirname "$0")" && pwd)
clang -O1 -g -fno-omit-frame-pointer -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -c "$D/../engine/thunks.S" -o /tmp/claude-0/sgx_thunks.o
clang -O1 -g -fno-omit-frame-pointer -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-incompatible-pointer-types -Wno-pointer-sign -I"$D" "$D/harness.c" /tmp/claude-0/sgx_thunks.o -o "$D/harness" 2>&1 | grep -v "^$" | head -40
gcc -O1 -g -w -I"$D" "$D/pe_run.c" /tmp/claude-0/sgx_thunks.o -o "$D/pe_run" 2>&1 | head -20
