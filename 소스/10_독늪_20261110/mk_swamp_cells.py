# v26k58: which cells are 독늪 (습지 in the tile window) -> blue channel of season_forest.dds at texel (column, row), 255 = yes.
# The territory (faction colour) shader 48bed74946919969 halves the faction colour on those whole cells, so the edge is the
# cell's own edge (before: the 1024-texel ground mask in green, which gave stair-step edges that did not match the cells).
# Cells: the terrain table of SeasonRules.dat (byte 24.., one byte a cell, index = row * 220 + column; terrain code 7 = 독늪)
# with the cell edits of TileEdits.dat applied. Green (the ground mask the ground shaders use) and red are not touched.
import numpy as np, struct, sys
rules, edits, dds = sys.argv[1], sys.argv[2], sys.argv[3]      # SeasonRules.dat, TileEdits.dat, season_forest.dds (changed in place)
d = open(rules, 'rb').read(); assert d[:8] in (b'S14SEAS1', b'S14SEAS2')
t = np.frombuffer(d[24:24 + 48400], np.uint8).copy()
e = open(edits, 'rb').read(); assert e[:8] == b'S14TILE1'
for k in range(struct.unpack_from('<I', e, 8)[0]):
    c, old, new = struct.unpack_from('<HBB', e, 12 + 4 * k)
    if t[c] == old: t[c] = new
t = t.reshape(220, 220)                                          # [row, column]
x = bytearray(open(dds, 'rb').read()); assert len(x) == 148 + 1024 * 1024 * 4
a = np.frombuffer(bytes(x[148:]), np.uint8).reshape(1024, 1024, 4).copy()
a[..., 2] = 0; a[:220, :220, 2] = np.where(t == 7, 255, 0)      # texel (x = column, y = row)
x[148:] = a.tobytes(); open(dds, 'wb').write(x)
print('swamp cells', int((t == 7).sum()))
