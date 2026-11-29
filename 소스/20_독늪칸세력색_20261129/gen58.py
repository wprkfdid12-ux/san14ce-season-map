# v26k58 (official 11-29): the full package = the v26k57 one (rel57/pkg) with the territory shader (48bed74946919969, .txt + .bin),
# season_forest.dds (blue = 독늪 cells), BUILD.txt, README_KO.txt, tools/Season.ps1 and SHA256SUMS.txt changed.
import hashlib, os, re, shutil, sys
K57 = '/home/claude/sgx/rel57/pkg'; OUT = '/home/claude/sgx/rel58/pkg'
SRC = '/home/claude/sgx/src57/소스/3_셰이더/48bed74946919969-ps_replace.txt'
BIN = sys.argv[1]; DDS = sys.argv[2]; STAMP = sys.argv[3]
def sha(p): return hashlib.sha256(open(p, 'rb').read()).hexdigest()
if os.path.exists(OUT): shutil.rmtree(OUT)
shutil.copytree(K57, OUT)
P = lambda r: os.path.join(OUT, r)
changed = {}
for rel, src in (('game/ShaderFixes/48bed74946919969-ps_replace.txt', SRC), ('game/ShaderFixes/48bed74946919969-ps_replace.bin', BIN),
                 ('game/ShaderFixes/season_forest.dds', DDS)):
    old = sha(P(rel)); shutil.copyfile(src, P(rel)); os.chmod(P(rel), 0o644); changed[rel] = (old, sha(P(rel)))
# BUILD.txt (BOM, no line end)
rel = 'game/SAN14Mods/SeasonRules/BUILD.txt'; old = sha(P(rel))
open(P(rel), 'wb').write(b'\xef\xbb\xbf' + ('v26k58 정식판 (세력색 지도의 독늪을 칸 모양대로) ' + STAMP).encode('utf-8')); changed[rel] = (old, sha(P(rel)))
# README_KO.txt: the new entry on top of the contents list
rel = 'README_KO.txt'; old = sha(P(rel))
r = open(P(rel), 'rb').read(); assert r[:3] == b'\xef\xbb\xbf'; t = r[3:].decode('utf-8')
anchor = '* 이 판의 내용\r\n'; assert t.count(anchor) == 1
entry = ('  - (v26k58, 2026-11-29 · 모든 분) 세력색 지도에서 독늪을 칸 모양대로\r\n'
         '    · 세력색을 켜면 남만 독늪(습지) 칸 위에서는 세력색을 반쯤 옅게 칠해 땅이 비쳐 보이게 합니다. 전에는 땅 그림을 기준으로 칠해서\r\n'
         '      옅은 자리의 가장자리가 칸과 맞지 않고 계단처럼 보였음 → 이제 칸 단위로 칠해서 가장자리가 칸 테두리를 따라감\r\n'
         '    · 그림·날씨·재해·길 규칙은 그대로, 프레임 영향 없음\r\n')
t = t.replace(anchor, anchor + entry)
open(P(rel), 'wb').write(b'\xef\xbb\xbf' + t.encode('utf-8')); changed[rel] = (old, sha(P(rel)))
# tools/Season.ps1: the file list's fingerprints, the replaced ones stay known as ours
rel = 'tools/Season.ps1'
r = open(P(rel), 'rb').read(); assert r[:3] == b'\xef\xbb\xbf'; s = r[3:].decode('utf-8')
olds = []
for grel, ps in (('game/ShaderFixes/48bed74946919969-ps_replace.txt', 'ShaderFixes\\48bed74946919969-ps_replace.txt'),
                 ('game/ShaderFixes/48bed74946919969-ps_replace.bin', 'ShaderFixes\\48bed74946919969-ps_replace.bin'),
                 ('game/ShaderFixes/season_forest.dds', 'ShaderFixes\\season_forest.dds'),
                 ('game/SAN14Mods/SeasonRules/BUILD.txt', 'SAN14Mods\\SeasonRules\\BUILD.txt')):
    o, n = changed[grel]; a = "@{Rel='" + ps + "';Sha='" + o + "'}"; assert s.count(a) == 1, ps
    s = s.replace(a, "@{Rel='" + ps + "';Sha='" + n + "'}"); olds.append(o)
k = '$KnownOld=@('; assert s.count(k) == 1
s = s.replace(k, k + ''.join("'" + o + "'," for o in olds))
open(P(rel), 'wb').write(b'\xef\xbb\xbf' + s.encode('utf-8'))
# SHA256SUMS.txt: every file of the package (as the k57 list: ordinal order, LF)
rels = []
for root, dirs, files in os.walk(OUT):
    for fn in files:
        rr = os.path.relpath(os.path.join(root, fn), OUT).replace(os.sep, '/')
        if rr != 'SHA256SUMS.txt': rels.append(rr)
old_rels = [l[66:].strip() for l in open(os.path.join(K57, 'SHA256SUMS.txt'), encoding='utf-8') if len(l) > 66]
assert sorted(rels) == sorted(old_rels), set(rels) ^ set(old_rels)
with open(P('SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rr in sorted(rels): f.write(sha(P(rr)) + '  ' + rr + '\n')
diff = [l for l in open(P('SHA256SUMS.txt'), encoding='utf-8') if l not in set(open(os.path.join(K57, 'SHA256SUMS.txt'), encoding='utf-8'))]
print('changed in SUMS:', [l[66:].strip() for l in diff])
