# writes thunks.S: 160 pass-through methods for the wrappers ({vtable, real}: this = real, then the real object's own method)
out = [".intel_syntax noprefix", ".text"]
for i in range(160):
    out += [f".globl sgx_pass_{i}", ".p2align 4", f"sgx_pass_{i}:", "    mov rcx, qword ptr [rcx+8]", "    mov rax, qword ptr [rcx]", f"    jmp qword ptr [rax+{8*i}]"]
# v26k57b: 16-byte aligned - the C side copies this table with 16-byte SSE moves (an array of 1280 bytes is 16-aligned by the x64 ABI);
# k57a had .p2align 3 and the table landed on ...018 in the DLL: the copy in DllMain faulted and the game never started
out += [".data", ".globl sgx_pass_tab", ".p2align 4", "sgx_pass_tab:"] + [f"    .quad sgx_pass_{i}" for i in range(160)]
# __chkstk (Windows): touches each 4 KB page of a big stack frame in order so the guard page is never skipped (rax = size, all kept)
out += ["#if !defined(__ELF__)", ".text", ".globl __chkstk", ".p2align 4", "__chkstk:",
        "    mov r10, rsp", "    add r10, 8", "    mov r11, rax",
        "1:  cmp r11, 0x1000", "    jb 2f", "    sub r10, 0x1000", "    test qword ptr [r10], r10", "    sub r11, 0x1000", "    jmp 1b",
        "2:  sub r10, r11", "    test qword ptr [r10], r10", "    ret", "#endif"]
out += ["#if defined(__ELF__)", '.section .note.GNU-stack,"",@progbits', "#endif"]
open(__file__.replace("gen_thunks.py", "thunks.S"), "w").write("\n".join(out) + "\n")
