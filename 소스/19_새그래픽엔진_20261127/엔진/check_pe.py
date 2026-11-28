# v26k57b: after every build - things the Linux host test cannot see (they only show on Windows):
#   1. SSE moves that need 16-byte alignment (movaps / movdqa / legacy SSE ops with a memory operand) on a static address that is not 16-aligned
#      (k57a: the thunk table from thunks.S sat on ...018, the copy in DllMain faulted and the game never started)
#   2. the data symbols of thunks.S are 16-aligned (from the linker map)
#   3. no stack frame of 4 KB or more without the __chkstk probe
# exit 1 = the build is refused
import re, subprocess, sys
dll = sys.argv[1]; mp = sys.argv[2] if len(sys.argv) > 2 else None
bad = []
asm = subprocess.run(['llvm-objdump', '-d', '--no-show-raw-insn', dll], capture_output=True, text=True).stdout.splitlines()
# aligned-memory SSE forms (legacy encoding): moves that need alignment, and packed ops whose memory source must be aligned
ALIGNED_MOV = {'movaps', 'movapd', 'movdqa', 'movntdq', 'movntps', 'movntpd', 'movntdqa'}
UNALIGNED_OK = re.compile(r'^(movups|movupd|movdqu|lddqu|movq|movd|movss|movsd|movlps|movhps|movlpd|movhpd|movntss|movntsd|cvt\w+|ucomis[sd]|comis[sd]|'
                          r'\w+ss|\w+sd|pinsr\w|pextr\w|pmovzx\w+|pmovsx\w+|insertps|extractps|movmsk\w+|pmovmskb|v\w+)$')
PACKED = re.compile(r'^(p[a-z]+|(add|sub|mul|div|min|max|and|andn|or|xor|sqrt|rcp|rsqrt|cmp\w*|unpck\w+|shuf|hadd|hsub|addsub|blend\w*|dp|round)p[sd])$')
lea = {}; func = '?'; n_checked = 0
mem = re.compile(r'(-?0x[0-9a-f]+|-?\d+)?\((%r\w+|%rip)?(?:,(%r\w+),(\d))?\)')
for line in asm:
    m = re.match(r'^([0-9a-f]+) <(.+)>:', line)
    if m: func = m.group(2); lea = {}; continue
    m = re.match(r'^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$', line)
    if not m: continue
    addr, op, rest = int(m.group(1), 16), m.group(2), m.group(3)
    ops = rest.split('#')[0].strip(); comment = rest.split('#')[1].strip() if '#' in rest else ''
    if op == 'leaq' and '(%rip)' in ops and comment.startswith('0x'):
        dst = ops.split(',')[-1].strip(); lea[dst] = int(comment.split()[0], 16); continue
    dst = ops.split(',')[-1].strip() if ops else ''
    if op in ('jmp', 'jmpq', 'retq', 'ret', 'int3', 'ud2'): lea = {}; continue          # straight-line only: another path follows
    if op in ('callq', 'call'):                                                         # a call keeps only the non-volatile registers
        for r_ in ('%rax', '%rcx', '%rdx', '%r8', '%r9', '%r10', '%r11'): lea.pop(r_, None)
        continue
    needs = op in ALIGNED_MOV or (PACKED.match(op) and not UNALIGNED_OK.match(op))
    mm = mem.search(ops)
    if needs and mm:
        disp = int(mm.group(1), 0) if mm.group(1) else 0; base = mm.group(2)
        tgt = None
        if base == '%rip' and comment.startswith('0x'): tgt = int(comment.split()[0], 16)
        elif base in lea: tgt = lea[base] + disp
        if tgt is not None:
            n_checked += 1
            if tgt % 16: bad.append(f'{func}: {op} at 0x{addr:x} uses 0x{tgt:x} (not 16-aligned)')
    if dst.startswith('%r') and dst in lea and op != 'leaq': lea.pop(dst, None)
    if op == 'subq' and dst == '%rsp':
        v = re.match(r'\$(0x[0-9a-f]+|\d+)', ops)
        if v and int(v.group(1), 0) >= 0x1000: bad.append(f'{func}: stack frame 0x{int(v.group(1), 0):x} without __chkstk')
chk_addr = None
if mp:
    txt = open(mp, encoding='utf-8', errors='replace').read()
    def sym_addr(sym):     # lld-link /map (MSVC style): ' 0003:00000020       sgx_pass_tab               0000000180013020     thunks.obj'
        m = re.search(r'^\s*[0-9a-f]{4}:[0-9a-f]+\s+' + re.escape(sym) + r'\s+([0-9a-f]{16})\s', txt, re.M)
        return int(m.group(1), 16) if m else None
    for sym in ('sgx_pass_tab',):
        a_ = sym_addr(sym)
        if a_ is None: bad.append(f'map: {sym} not found')
        elif a_ % 16: bad.append(f'map: {sym} at 0x{a_:x} is not 16-aligned')
    chk_addr = sym_addr('__chkstk')
chk = sum(1 for l in asm if chk_addr and re.search(r'callq\s+0x%x\b' % chk_addr, l))
# every big frame goes through __chkstk: 'movl $SIZE, %eax' (SIZE >= 4 KB) right before the call
for i, l in enumerate(asm):
    m = re.search(r'movl\s+\$(0x[0-9a-f]+), %eax', l)
    if m and int(m.group(1), 16) >= 0x1000 and i + 1 < len(asm) and chk_addr and not re.search(r'callq\s+0x%x\b' % chk_addr, asm[i + 1]) and re.search(r'subq\s+%rax, %rsp', ' '.join(asm[i + 1:i + 3])):
        bad.append('a big stack frame without __chkstk near: ' + l.strip())
print(f'check_pe: {n_checked} aligned SSE accesses on known addresses checked, {chk} __chkstk calls, problems: {len(bad)}')
for b in bad: print('  ' + b)
sys.exit(1 if bad else 0)
