import sys, time, numpy as np
sys.path.insert(0, sys.argv[1])
from dxemu_cnt import Emu, f2b, b2f, F
E = Emu(sys.argv[2]); shx, shz = float(sys.argv[3]), float(sys.argv[4]); outp = sys.argv[5]
E.ip = {3420: (37594.0 + shx, 13335.2998 + shz, 702.0, 468.0)}
T = np.frombuffer(open(sys.argv[6], 'rb').read()[148:], np.uint8).reshape(1024, 1024, 4)
def tex(slot, c, extra):
    assert slot == 119
    x, y = int(c[0]), int(c[1])
    if 0 <= x < 1024 and 0 <= y < 1024: return T[y, x].astype(F) / F(255)
    return np.zeros(4, F)
# old-land window: columns 24..50, rows 167..186 (Nanzhong swamp)
x0, x1, z0, z1 = 37594 + 24 * 702, 37594 + 50 * 702, 13335.3 + 405.3 + 167 * 810.6, 13335.3 + 405.3 + 186 * 810.6
Wd, Hd = 300, 200
img = np.zeros((Hd, Wd), F); t0 = time.time()
for j in range(Hd):
    for i in range(Wd):
        wx = x0 + (x1 - x0) * (i + 0.5) / Wd; wz = z0 + (z1 - z0) * (j + 0.5) / Hd
        o = E.run({0: f2b(np.array([i, j, 0, 1], F)), 1: f2b(np.array([wx + shx, wz + shz, 0, 0], F))}, {}, tex)
        img[j, i] = b2f(o[0])[0]
np.save(outp, img); print('done %.0fs' % (time.time() - t0))
