import sys, time, numpy as np
sys.path.insert(0, sys.argv[1])
from dxemu_cnt import Emu, f2b, b2f, F
old, new = sys.argv[2], sys.argv[3]; N = int(sys.argv[4]); WX, WZ, SX = [float(v) for v in (sys.argv[6] if len(sys.argv) > 6 else "40000,60000,30000").split(",")]
A, B = Emu(old), Emu(new)
for E in (A, B): E.ip = {3420: (37594.0, 13335.2998, 702.0, 468.0)}
rng = np.random.default_rng(int(sys.argv[5]) if len(sys.argv) > 5 else 11); W = rng.normal(size=(200, 4, 4)).astype(F)
calls = [0]
def mk(gb, own):
    def tex(slot, c, extra):
        if slot == 119: calls[0] += 1; return np.array([0.0, gb, gb, 0.0], F)
        if slot == 15: return np.array([own] * 4, F)
        if slot == 1: return np.array([0.3, 0, 0, 0], F)
        c = np.nan_to_num(np.asarray(c, F))
        return (F(0.5) + F(0.5) * np.sin(W[slot % 200] @ c * F(3.1) + F(extra) + F(slot))).astype(F)
    return tex
st = dict(disc=0, same0=0, diff0=0, same1=0, diff1=0, reached=0, changed=0); t0 = time.time()
for it in range(N):
    a = rng.uniform(-1, 2, size=(411, 4)).astype(F)
    if rng.random() < 0.5: a = np.round(a * 4) / 4
    a[4] = (SX, 0, 0, 0); a[5] = (0, 0, SX, 0); a[6] = (0, 0, 0, 0); a[7] = (WX, 500, WZ, 1)
    a[12] = (37594 - 468 * rng.uniform(0, 1), 13335.3, -1e9, a[12][3]); a[279] = (220, 220, 468, a[279][3])
    a[282][0] = rng.choice([0.0, 0.25, 0.5, 1.0]); a[141:205, 3] = rng.uniform(0.2, 1.0, 64)
    a[270:279, 0] = rng.uniform(0, 300, 9)
    cb = {0: f2b(a).reshape(411, 4)}; cb[0][282][1] = np.uint32(rng.integers(0, 2 ** 32, dtype=np.uint64))
    own = float(rng.integers(0, 8))
    inp = {0: f2b(np.array([rng.uniform(0, 1920), rng.uniform(0, 1080), 0.3, 1], F)), 1: f2b(rng.uniform(-1, 1, 4).astype(F))}
    res = {}
    for gb in (0.0, 1.0):
        calls[0] = 0
        oa = A.run(inp, cb, mk(gb, own)); ca = calls[0]; da = A.disc; calls[0] = 0; ob = B.run(inp, cb, mk(gb, own)); db = B.disc; cbn = calls[0]
        if da or db: st['disc'] += 1; break
        ok = all(np.array_equal(oa.get(k, np.zeros(4, np.uint32)), ob.get(k, np.zeros(4, np.uint32))) for k in set(oa) | set(ob))
        st[('same' if ok else 'diff') + str(int(gb))] += 1
        if gb == 1.0 and cbn: st['reached'] += 1
        if not ok: print('  run', it, 'gb', gb, 'old', {k: b2f(v) for k, v in oa.items()}, 'new', {k: b2f(v) for k, v in ob.items()})
        res[gb] = ob
    if len(res) == 2 and any(not np.array_equal(res[0.0][k], res[1.0][k]) for k in res[0.0]): st['changed'] += 1
print(st, '%.0fs' % (time.time() - t0))
