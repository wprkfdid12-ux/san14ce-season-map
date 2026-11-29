import numpy as np, sys
from PIL import Image
T = np.frombuffer(open('dds/season_forest.dds', 'rb').read()[148:], np.uint8).reshape(1024, 1024, 4)
flag = T[:220, :220, 2] > 127                      # [row, col]
CW, CH = 702.0, 468.0 * 1.7320508; C0 = np.array([37594.0, 13335.2998 + CH * 0.5])
x0, x1, z0, z1 = 37594 + 24 * 702, 37594 + 50 * 702, 13335.3 + 405.3 + 167 * 810.6, 13335.3 + 405.3 + 186 * 810.6
Wd, Hd = 300, 200
ii, jj = np.meshgrid(np.arange(Wd), np.arange(Hd))
wx = x0 + (x1 - x0) * (ii + 0.5) / Wd; wz = z0 + (z1 - z0) * (jj + 0.5) / Hd
best = np.full(wx.shape, 1e18); bc = np.zeros(wx.shape, int); br = np.zeros(wx.shape, int); d2 = np.full(wx.shape, 1e18)
c0 = np.floor((wx - C0[0]) / CW).astype(int)
for dc in range(-2, 4):
    col = c0 + dc
    for dr in range(-2, 3):
        row = np.round((wz - C0[1]) / CH + 0.5 * (col % 2)).astype(int) + dr
        cx = C0[0] + col * CW; cz = C0[1] + (row - 0.5 * (col % 2)) * CH
        dd = (wx - cx) ** 2 + (wz - cz) ** 2
        upd = dd < best - 1e-6
        d2 = np.where(upd, best, np.minimum(d2, dd)); best = np.where(upd, dd, best); bc = np.where(upd, col, bc); br = np.where(upd, row, br)
ref = flag[br, bc].astype(np.float32)
# distance to the cell edge ~ (second-nearest distance - nearest distance)/(2*spacing) * spacing: use bisector distance
edge = (np.sqrt(d2) - np.sqrt(best)) / 2 * (np.sqrt(d2) + np.sqrt(best)) / CH   # ~ distance to the nearest bisector
for nm in sys.argv[1:]:
    img = np.load(nm)
    far = edge > 30
    print(nm, 'pixels', img.size, 'far from edge', int(far.sum()), 'mismatch there', int((np.abs(img - ref) > 1e-6)[far].sum()),
          'near-edge values in (0,1)', int(((img > 0) & (img < 1)).sum()), 'swamp px', int((img > 0.5).sum()), 'ref', int((ref > 0.5).sum()))
# picture: ground purple where the old 1024 mask says swamp, faction colour (blue) on top with alpha 0.8 * (1 - 0.5 * value)
G = T[..., 1].astype(np.float32) / 255
def old_sk(wx, wz):
    p = np.stack([wx / 200 - 0.5, wz / 200 - 0.5], -1); i = np.floor(p).astype(int); f = p - i
    a = G[i[..., 1], i[..., 0]]; b = G[i[..., 1], i[..., 0] + 1]; c = G[i[..., 1] + 1, i[..., 0]]; d = G[i[..., 1] + 1, i[..., 0] + 1]
    return (a * (1 - f[..., 0]) + b * f[..., 0]) * (1 - f[..., 1]) + (c * (1 - f[..., 0]) + d * f[..., 0]) * f[..., 1]
def ss(e0, e1, x): t = np.clip((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t)
sk = old_sk(wx, wz)
ground = np.where(sk[..., None] > 0.3, np.array([150, 60, 170]), np.array([110, 130, 80])).astype(np.float32)
fac = np.array([40, 90, 220], np.float32)
def comp(alpha):
    out = ground * (1 - alpha[..., None]) + fac * alpha[..., None]
    # cell outlines (thin dark)
    out = np.where((edge < 12)[..., None], out * 0.55, out)
    return np.clip(out, 0, 255).astype(np.uint8)
oldA = 0.8 * (1 - 0.5 * ss(0.15, 0.75, sk))
newA = 0.8 * (1 - 0.5 * np.load(sys.argv[1]))
pic = np.concatenate([comp(oldA), np.full((Hd, 8, 3), 255, np.uint8), comp(newA)], 1)
Image.fromarray(pic).resize((pic.shape[1] * 3, Hd * 3), Image.NEAREST).save('swamp_old_new.png'); print('saved')
