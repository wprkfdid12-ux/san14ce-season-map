# v26k57 (official 11-28; tests v26k57a/b): makes tools/Season.ps1 (from the k56 one) and SHA256SUMS.txt for the package in this folder.
# Files that changed are in this folder; everything else is taken from the desktop package as it is (staged copy).
import hashlib, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
DESK = sys.argv[1] if len(sys.argv) > 1 else '/mnt/user-data/uploads/맵 계절 적용과 신규재해'
def sha(p): return hashlib.sha256(open(p, 'rb').read()).hexdigest()
def pk(rel): return os.path.join(HERE, rel.replace('\\', '/'))

NEW_ENGINE = sha(pk('game/d3d11.dll')); OLD_ENGINE = sha(pk('support/engine_3dmigoto/d3d11.dll'))
assert OLD_ENGINE == 'a338374d1c1a335322d868a483369d8aa754ddbdc511ae48807662a7a9165f30'
# v26k57b (11-28): the low-spec choice was taken out. These files, left by the earlier v26k57 tests, are removed on install and uninstall.
LOW_SRC = ['ShaderFixes\\d3e1f71e809bac74-ps_replace_low.txt', 'ShaderFixes\\9addb6cb884c7a7c-ps_replace_low.txt', 'ShaderFixes\\SeasonRainDropsLow.hlsl', 'ShaderFixes\\SeasonRainDropsBLow.hlsl']
LOW_BIN = ['ShaderFixes\\d3e1f71e809bac74-ps_replace_low.bin', 'ShaderFixes\\9addb6cb884c7a7c-ps_replace_low.bin', 'ShaderFixes\\SeasonRainDropsLow.vs_5_0.8000.bin', 'ShaderFixes\\SeasonRainDropsBLow.vs_5_0.8000.bin']

raw = open(pk('tools/Season_k56.ps1'), 'rb').read()
assert raw[:3] == b'\xef\xbb\xbf'
s = raw[3:].decode('utf-8').replace('\r\n', '\n')
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:80], s.count(a))
    s = s.replace(a, b)

# 1. the engine choice from the installer window (INSTALL.cmd passes none: the pick recorded, else the new engine).
#    -Quality is still taken (an installer window built from the earlier test passes it) and not used.
rep("param([string]$Mode='Install',[string]$GameDir='')", "param([string]$Mode='Install',[string]$GameDir='',[string]$Quality='',[string]$Engine='')")
# 2. the file list: the new files' fingerprints
def setsha(rel, new):
    global s
    m = re.search(r"@\{Rel='" + re.escape(rel) + r"';Sha='([0-9a-f]{64})'\}", s); assert m, rel
    old = m.group(1); s = s.replace(m.group(0), "@{Rel='" + rel + "';Sha='" + new + "'}"); return old
olds = []
olds.append(setsha('d3d11.dll', NEW_ENGINE))
olds.append(setsha('SAN14_SeasonRules.dll', sha(pk('game/SAN14_SeasonRules.dll'))))
olds.append(setsha('SAN14Mods\\SeasonRules\\BUILD.txt', sha(pk('game/SAN14Mods/SeasonRules/BUILD.txt'))))
# 3. the fingerprints this package replaces stay known as ours (3DMigoto's is there already)
olds = [o for o in olds if o != OLD_ENGINE]
# v26k57b: the v26k57a test's engine and label (a PC with that test on it: its files are ours, taken back or replaced)
K57A = ['a453ed5cba921cdcc85df70172658d9711f585a15523fb727b69ffe10d771f8a', '431b31b8047b79bb227218ee08fd441b84f961f8ca28b90ee7a3342bb125705e',  # v26k57a engine, label
        '30c3a425de6204ee78f658d81d8b94192c496170cdb5d5effd227f33a77fdf47', '8576095c587dd219e475d07caac46cf36aad519a61bb645abebd3b9f9cd0d6ce', 'fa1d17efcb7a677b85abb784747f21376d3602181e081d6a7dea72c1e05a5e6d',  # v26k57b earlier builds (11-27 23:50), label
        'c345b2f61999b8d7e2bbb895be880b01c5c8e47f9b1cf83de96d8826e50491c3', 'addcafb62717155a9473f13bfe6939dbefc90f898e21f2f12e73bd9ed38f3df6',
        'bb4df15445a733efb2903635ce93b039093d303dc7f0aa03311bca71b4778fa9']  # v26k57b test label of 11-28 16:30 (its engine is this one)
olds += [o for o in K57A if o not in olds and o != NEW_ENGINE]
rep("$KnownOld=@(", "$KnownOld=@(" + ''.join("'" + o + "'," for o in olds) + "'" + NEW_ENGINE + "',")
# 4. the engine choice, the old low-spec files, the settings file
rep("$Marker='_SAN14_SeasonMap_installed.txt'\n", """$Marker='_SAN14_SeasonMap_installed.txt'
# v26k57: the graphics engine. New (default) = the season map's own engine (game\\d3d11.dll). Old = 3DMigoto 1.3.16 as before
# (support\\engine_3dmigoto\\d3d11.dll, kept for any trouble; it reads d3dx.ini). The installer window picks it; INSTALL.cmd (no -Engine) keeps the pick recorded in SeasonGfx.ini (Engine=Old), else New.
$OldEngineSha='""" + OLD_ENGINE + """'
function Use-Engine([string]$game){
  if($Engine -ne 'Old' -and $Engine -ne 'New'){ $script:Engine='New'; $gi0=Join-Path $game 'SAN14Mods\\SeasonGfx\\SeasonGfx.ini'
    if(Test-Path $gi0){ foreach($l in @(Get-Content -LiteralPath $gi0 -ErrorAction SilentlyContinue)){ if($l -match '^\\s*Engine\\s*=\\s*Old'){ $script:Engine='Old' } } } }
  if($script:Engine -eq 'Old'){ foreach($f in $Files){ if($f.Rel -eq 'd3d11.dll'){ $f.Sha=$OldEngineSha; $f['From']='support\\engine_3dmigoto\\d3d11.dll' } } }
}
$OldLowFiles=@(""" + ','.join("'" + b + "'" for b in LOW_BIN + LOW_SRC + ['ShaderFixes\\SeasonShaderPrep_low_log.txt']) + """)
function Remove-OldLow([string]$game){   # v26k57b (11-28): the low-spec choice is gone - the files the earlier tests left go (only these named ones)
  $n=0; foreach($b in $OldLowFiles){ foreach($p in @((Join-Path $game $b),((Join-Path $game $b)+'.tmp'))){ if(Test-Path -LiteralPath $p){ Remove-Item -Force -LiteralPath $p -ErrorAction SilentlyContinue; $n++ } } }
  $kf=Join-Path $game 'SAN14Mods\\SeasonGfx\\lowbins.key'; if(Test-Path -LiteralPath $kf){ Remove-Item -Force -LiteralPath $kf -ErrorAction SilentlyContinue; $n++ }
  if($n -gt 0){ Log ('지난 시험판의 저사양 파일 '+$n+'개 지움') }
}
$GfxDir='SAN14Mods\\SeasonGfx'
""")
# 5. (v26k57b 11-28) the shader cache clean-up is the k56 one again (no low-spec files to keep)
# 6. uninstall: the engine's settings and any old low-spec files go; its logs stay (v26k57b: what happened can still be read after [제거])
rep("   $sf=Join-Path $game 'ShaderFixes';if((Test-Path $sf) -and @(Get-ChildItem $sf -Force).Count -eq 0){Remove-Item -Force $sf}\n",
    "   Remove-OldLow $game\n   $sf=Join-Path $game 'ShaderFixes';if((Test-Path $sf) -and @(Get-ChildItem $sf -Force).Count -eq 0){Remove-Item -Force $sf}\n")
rep("   Remove-Loader; Remove-EmptyDirs\n", """   $gd=Join-Path $game $GfxDir; if(Test-Path $gd){ foreach($n in @('SeasonGfx.ini','SeasonGfx_state.ini')){ $p=Join-Path $gd $n; if(Test-Path $p){ Remove-Item -Force $p -ErrorAction SilentlyContinue } }; Log ('삭제: '+$GfxDir+' 의 설정 (기록 SeasonGfx_log.txt 는 남김)') }
   Remove-Loader; Remove-EmptyDirs
""")
# 7. copying: a file may come from elsewhere in the package (the old engine)
rep("Copy-Item -Force -LiteralPath (Join-Path $Src $f.Rel) -Destination $dst;",
    "$from=Join-Path $Src $f.Rel; if($f.ContainsKey('From')){ $from=Join-Path $PackageRoot $f.From }; Copy-Item -Force -LiteralPath $from -Destination $dst;")
# 8. the prep check: the low-spec sources never start the install-time prep (they are made in the background, below)
rep("     if(@('SeasonRainB.hlsl','SeasonRainDropsB.hlsl') -contains $src.Name){ continue }",
    "     if(@('SeasonRainB.hlsl','SeasonRainDropsB.hlsl','SeasonRainDropsLow.hlsl','SeasonRainDropsBLow.hlsl') -contains $src.Name){ continue }")
# 9b. the engine pick, as soon as the game folder is known (before any file is looked at)
rep("Set-LogGame $game;Log ('게임 폴더: '+$game)\n", "Set-LogGame $game;Log ('게임 폴더: '+$game)\n if($Mode -eq 'Install'){ Use-Engine $game }\n")
# 9c. the report takes the engine's log and settings
rep("'d3dx_user.ini',$Marker,", "'d3dx_user.ini','SAN14Mods\\SeasonGfx\\SeasonGfx_log.txt','SAN14Mods\\SeasonGfx\\SeasonGfx_log_prev.txt','SAN14Mods\\SeasonGfx\\SeasonGfx.ini',$Marker,")
# 9. after the files: the settings file; the old low-spec files go
rep(" Install-Loader\n # v26: leftovers of the city appearance test", """ # v26k57: the graphics engine's settings (SAN14Mods\\SeasonGfx\\SeasonGfx.ini, read at the game's start). v26k57b (11-28): no Quality any more.
 try{
   $gd=Join-Path $game $GfxDir; New-Item -ItemType Directory -Force -Path $gd|Out-Null
   $gi=Join-Path $gd 'SeasonGfx.ini'; $meas='0'
   if(Test-Path $gi){ foreach($l in @(Get-Content -LiteralPath $gi -ErrorAction SilentlyContinue)){ if($l -match '^\\s*Measure\\s*=\\s*1'){ $meas='1' } } }
   Set-Content -LiteralPath $gi -Encoding ASCII -Value @('[Gfx]',('Measure='+$meas),('Engine='+$(if($Engine -eq 'Old'){'Old'}else{'New'})))
   if($Engine -eq 'Old'){ Log '그래픽 엔진: 예전 엔진(3DMigoto) - 지금까지와 똑같이 돕니다' } else { Log '그래픽 엔진: 새 엔진 (계절 맵 전용)' }
   Remove-OldLow $game
 }catch{ Log ('그래픽 엔진 설정 쓰기 건너뜀: '+$_.Exception.Message) }
 Install-Loader
 # v26: leftovers of the city appearance test""")
s = s.replace('\n', '\r\n')
open(pk('tools/Season.ps1'), 'wb').write(b'\xef\xbb\xbf' + s.encode('utf-8'))

# SHA256SUMS: the desktop list with the changed files' new fingerprints and the new files added
sums = {}
order = []
for line in open(os.path.join(DESK, 'SHA256SUMS.txt'), encoding='utf-8-sig'):
    line = line.strip()
    if len(line) < 66: continue
    h, rel = line[:64], line[64:].strip().lstrip('*')
    sums[rel] = h; order.append(rel)
changed = []
for root, dirs, files in os.walk(HERE):
    for fn in files:
        p = os.path.join(root, fn); rel = os.path.relpath(p, HERE).replace(os.sep, '/')
        if rel in ('gen_pkg.py', 'gen_cs.py', 'SHA256SUMS.txt', 'tools/Season_k56.ps1'): continue   # the generators and the k56 script base are not shipped
        if rel not in sums: order.append(rel)
        if sums.get(rel) != sha(p): changed.append(rel)
        sums[rel] = sha(p)
order = sorted(set(order))   # as the desktop list and the installer's updater write it: ordinal order, LF
with open(pk('SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for r in order: f.write(sums[r] + '  ' + r + '\n')
print('Season.ps1 written; SHA256SUMS:', len(order), 'files, changed/new:', ', '.join(sorted(changed)))
