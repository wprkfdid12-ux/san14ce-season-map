# v26k57: the low-spec ground (SEASON_LOW) and the low-spec drops.
#   ground: the season part of the two replaced ground shaders gets #if SEASON_LOW blocks; the low file = '#define SEASON_LOW 1' + that.
#           With SEASON_LOW 0 the text compiles to exactly the shipped shader (checked: the preprocessed text is identical).
#   drops:  SeasonRainDrops(B)Low.hlsl = the shipped file with NC = 1 (one candidate per ground cell, 124,416 vertices).
#   What is NOT touched in low: season colours (grass / fields / autumn / snow cover / wet ground, regional climate), river ice,
#   weather (cloud shadow, wet ground, rain curtain, clouds), every disaster picture, poison swamp, relief height, the vertex shaders,
#   water / territory / tree shaders, the reuse cache.
# usage: mk_low.py <ShaderFixes dir> <out dir>
import sys, os
SRC, OUT = sys.argv[1], sys.argv[2]

def wrap_out(t, start, end_incl, tag):
    """the text from start up to and including end_incl is drawn only when not SEASON_LOW"""
    a = t.index(start); b = t.index(end_incl, a) + len(end_incl)
    assert t.count(start) == 1, tag
    return t[:a] + '#if !SEASON_LOW   // v26k57 low-spec: ' + tag + ' off\n' + t[a:b] + '#endif\n' + t[b:]

def alt(t, old, new, tag):
    assert t.count(old) == 1, (tag, t.count(old))
    ind = old[:len(old) - len(old.lstrip())]
    return t.replace(old, '#if SEASON_LOW   // v26k57 low-spec: ' + tag + '\n' + new + '\n#else\n' + old + '\n#endif')

def ground_low(t):
    # 1. plain soil photos: one scale instead of two (the photos, their weights by region and the grass photos (season) as they are)
    t = alt(t, '            float3 t = TexGround.SampleLevel(sWrap, float3(g1, si), lodG).rgb * 0.6 + TexGround.SampleLevel(sWrap, float3(g2, si), lodG2).rgb * 0.4;',
               '            float3 t = TexGround.SampleLevel(sWrap, float3(g1, si), lodG).rgb;', 'soil photo, one scale')
    t = alt(t, '            float3 loess = lin(TexGround.SampleLevel(sWrap, float3(g1 * 1.1, 11), lodG).rgb) * 0.6 + lin(TexGround.SampleLevel(sWrap, float3(g2, 11), lodG2).rgb) * 0.4;',
               '            float3 loess = lin(TexGround.SampleLevel(sWrap, float3(g1 * 1.1, 11), lodG).rgb);', 'loess photo, one scale')
    # 2. the lone pine on low hill tops
    t = wrap_out(t, '        [branch] if (pineF > 0.02) {', '            M *= 1 - shade; A *= 1 - shade;\n        }\n', 'lone pine')
    # 3. spring flowers up close: the meadow colour of the far range is used up close too (species, opening time, region as they are)
    t = wrap_out(t, '    [branch] if (foot < c1 * 1.1 && swT > 1e-4)', '            k1 = inside > d1 ? pc : k1; d1 = max(d1, inside);\n        }\n    }\n', 'single flowers up close')
    t = alt(t, '    float l12 = smoothstep(c1 * 0.30, c1 * 1.1, foot);', '    float l12 = 1.0;', 'flower meadows at every range')
    # 4. northwest winter: the frozen grey ground stays; frost grain, gully ice, furrow specks, wind streaks, gorge ice streaks off
    t = wrap_out(t, '        // frost: a fine silver-grey grain on the ground and dry grass\n', '        M *= 1 - a; A = A * (1 - a) + float3(0.74, 0.78, 0.83) * a;\n', 'northwest winter fine marks')
    # 5. named mountains: the regional rock photo; the site's own hue stays
    t = alt(t, '            float4 r2 = TRIROCK(TexRock2, wp3, triW, dp3x, dp3y, 1900.0), r3 = TRIROCK(TexRock3, wp3, triW, dp3x, dp3y, 1900.0);',
               '', 'named mountain rock photos not read')
    t = alt(t, '            float rl2 = (dot(r2, w2) + dot(r3, w3)) * 2.0;\n            rl2 = 1.0 + (rl2 - 1.0) * 1.6;                                                  // v26b: the site photo shows clearly',
               '', 'named mountain rock photo')
    t = alt(t, '            rl = lerp(rl, rl2, tw); tagHue = lerp(1.0.xxx, tagHue, tw);', '            tagHue = lerp(1.0.xxx, tagHue, tw);', 'named mountain hue only')
    # 6. rock relief grain on the mountain flanks
    t = wrap_out(t, '    {\n        float lvl = TexTags.Load(int3(clamp(int2(uv * 512.0), 0, 511), 0)).b;', '            A *= fR; M *= fR;\n        }\n    }\n', 'rock relief grain')
    return t

def write(path, text):
    with open(path, 'w', encoding='utf-8', newline='') as f: f.write(text)

for h in ('d3e1f71e809bac74', '9addb6cb884c7a7c'):
    src = open(os.path.join(SRC, h + '-ps_replace.txt'), encoding='utf-8', newline='').read()
    t = ground_low(src)
    write(os.path.join(OUT, h + '-ps_replace_low.txt'), '#define SEASON_LOW 1   // v26k57: the low-spec ground (made by mk_low.py from ' + h + '-ps_replace.txt)\n' + t)
    write(os.path.join(OUT, h + '-ps_replace_sw.txt'), '#define SEASON_LOW 0\n' + t)     # check copy: must preprocess to the shipped text
for nm in ('SeasonTerrainNear', 'SeasonTerrainFar'):                                     # the source with the switch (for the sources folder)
    src = open(os.path.join(SRC, nm + '.hlsl'), encoding='utf-8', newline='').read()
    write(os.path.join(OUT, nm + '_switch.hlsl'), '#ifndef SEASON_LOW\n#define SEASON_LOW 0   // v26k57: 1 = the low-spec ground (mk_low.py)\n#endif\n' + ground_low(src))
for nm in ('SeasonRainDrops', 'SeasonRainDropsB'):
    src = open(os.path.join(SRC, nm + '.hlsl'), encoding='utf-8', newline='').read()
    old = 'static const uint NX = 192, NY = 108, NC = 2;   // screen tiles, candidates per ground cell (d3dx.ini: draw = 192*108*2*6 = 248832)'
    assert src.count(old) == 1
    t = src.replace(old, 'static const uint NX = 192, NY = 108, NC = 1;   // v26k57 low-spec: one candidate per ground cell (draw = 192*108*1*6 = 124416); the strengths keep their density factors')
    write(os.path.join(OUT, nm + 'Low.hlsl'), '// v26k57: the low-spec drops - ' + nm + '.hlsl with NC = 1 (made by mk_low.py)\n' + t)
print('ok')
