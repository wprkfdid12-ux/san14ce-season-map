# v26k57: SeasonSetup.cs from the k56 one: the 그래픽 엔진 card (v26k57b 11-28: the 그림 품질 choice taken out), the engine in the status, the engine's log in 게임 적용 확인.
# C# 5 only (the PC's .NET Framework csc): no $"..", no ?., no => members, no nameof.
import os
HERE = os.path.dirname(os.path.abspath(__file__))
raw = open(os.path.join(HERE, 'support/installer/SeasonSetup_k56.cs'), 'rb').read()
assert raw[:3] == b'\xef\xbb\xbf'
s = raw[3:].decode('utf-8')
assert '\r\n' not in s
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:90], s.count(a))
    s = s.replace(a, b)

# --- Snapshot: what the game folder has now ---
rep(""" public string LastRun = "";
 public int Overall;""", """ public string LastRun = "";
 public bool EngineOld;       // v26k57: 게임 폴더 d3d11.dll 이 예전 엔진(3DMigoto)
 public int Overall;""")
# --- Checker: the old engine's d3d11.dll counts as this version too; the engine pick read ---
rep("""static class Checker {
 static bool InRules(string rel)""", """static class Checker {
 static string OldEngineSha() { string v; return Pkg.Sums.TryGetValue("support/engine_3dmigoto/d3d11.dll", out v) ? v : "?"; }
 static bool InRules(string rel)""")
rep("""  // 1·3: 패키지 game\\ 아래 파일이 게임 폴더에 지문 그대로 있는가""", """  // v26k57: 그래픽 엔진 (설치 때 SAN14Mods\\SeasonGfx\\SeasonGfx.ini 에 적은 것)
  bool iniOld = false;
  try {
   string gi = Path.Combine(game, "SAN14Mods\\\\SeasonGfx\\\\SeasonGfx.ini");
   if (File.Exists(gi)) foreach (string l in File.ReadAllLines(gi)) {
    if (Regex.IsMatch(l, @"^\\s*Engine\\s*=\\s*Old", RegexOptions.IgnoreCase)) iniOld = true;
   }
  } catch (Exception) { }
  // 1·3: 패키지 game\\ 아래 파일이 게임 폴더에 지문 그대로 있는가""")
rep("""   try { if (!File.Exists(path)) why = "없음"; else if (Sha.HashFile(path) != kv.Value) why = "다른 파일"; } catch (Exception e) { why = "읽기 실패(" + e.Message + ")"; }""",
    """   try {
    if (!File.Exists(path)) why = "없음";
    else { string hh = Sha.HashFile(path); if (hh != kv.Value && !(rel.Equals("d3d11.dll", StringComparison.OrdinalIgnoreCase) && iniOld && hh == OldEngineSha())) why = "다른 파일"; }
   } catch (Exception e) { why = "읽기 실패(" + e.Message + ")"; }""")
rep("""  CheckTerrain(game, s.Parts[1]);
  ReadLastRun(game, s);""", """  // v26k57: 예전 엔진 = 고른 기록(Engine=Old)이 있고 d3d11.dll 이 그 파일 (예전 판의 3DMigoto 는 고른 것이 아님 → 새 엔진이 처음 값)
  try { string dl = Path.Combine(game, "d3d11.dll"); if (iniOld && File.Exists(dl) && Sha.HashFile(dl) == OldEngineSha()) s.EngineOld = true; } catch (Exception) { }
  if (s.Parts[0].Kind == 1) s.Parts[0].StatusSub = s.EngineOld ? "예전 엔진" : "새 엔진";
  CheckTerrain(game, s.Parts[1]);
  ReadLastRun(game, s);""")
# --- ReadLastRun: the new engine's own log ---
rep("""  g.Detail += "\\r\\n마지막 실행(" + when + ") 기록:\\r\\n" + tailText;
  r.Detail += "\\r\\n마지막 실행(" + when + ") 기록:\\r\\n" + tailText;
 }""", """  g.Detail += "\\r\\n마지막 실행(" + when + ") 기록:\\r\\n" + tailText;
  r.Detail += "\\r\\n마지막 실행(" + when + ") 기록:\\r\\n" + tailText;
  ReadEngineLog(game, s);
 }
 // v26k57: 새 그래픽 엔진 기록(SAN14Mods\\SeasonGfx\\SeasonGfx_log.txt, 게임을 켤 때마다 새로 씀)
 static void ReadEngineLog(string game, Snapshot s) {
  var g = s.Parts[0];
  string gl = Path.Combine(game, "SAN14Mods\\\\SeasonGfx\\\\SeasonGfx_log.txt");
  if (s.EngineOld || !File.Exists(gl)) return;
  string t; try { t = Tail(gl, 65536); } catch (Exception) { return; }
  string[] lines = t.Replace("\\r\\n", "\\n").Split('\\n');
  bool trouble = t.Contains("TROUBLE"), mapOk = t.Contains("map check (300 frames after the map showed): replaced shaders 8/8");
  if (g.AppliedColor == Theme.Ok) g.AppliedSub = trouble ? "새 엔진: 일부 빠짐 — 설명 칸 확인" : mapOk ? "새 엔진 · 지도 자가진단 정상" : "새 엔진";
  var b = new StringBuilder();
  foreach (string line in lines) { string k = EngineKorean(line); if (k != null) b.AppendLine(k); }
  if (b.Length > 0) g.Detail += "\\r\\n새 그래픽 엔진 기록 (" + File.GetLastWriteTime(gl).ToString("MM-dd HH:mm") + "):\\r\\n" + b.ToString();
 }
 static string EngineKorean(string line) {
  string t = line; var m = Regex.Match(line, @"^\\[(\\d\\d:\\d\\d:\\d\\d)\\]\\s*(.*)$"); string tm = "";
  if (m.Success) { tm = m.Groups[1].Value + "  "; t = m.Groups[2].Value; }
  if (t.StartsWith("SeasonGfx ")) return tm + "새 그래픽 엔진 켜짐";
  if (t.StartsWith("resources:")) { var r = Regex.Match(t, @"season textures (\\d+)/17"); return tm + "계절 그림 자료 " + (r.Success ? r.Groups[1].Value : "?") + "/17 읽음"; }
  if (t.StartsWith("map check")) { var r = Regex.Match(t, @"replaced shaders (\\d+)/(\\d+)"); return tm + "지도 자가진단: 바꾼 셰이더 " + (r.Success ? r.Groups[1].Value + "/" + r.Groups[2].Value : "?"); }
  if (t.StartsWith("factory: the game's screen is in hand")) return tm + "화면 연결 자리를 원래대로 돌려놓음 (Steam 등 오버레이가 걸 수 있게)";
  if (t.StartsWith("exception ")) return tm + "튕김 직전 기록: " + t;
  if (t.StartsWith("code SGX")) return tm + "자가진단: 정상 (" + t.Substring(5) + ")";
  if (t.StartsWith("TROUBLE")) return tm + "자가진단: 문제 — " + t.Substring(t.IndexOf("code") >= 0 ? t.IndexOf("code") : 0);
  if (t.StartsWith("swap chain wrapped")) return tm + "화면 연결됨";
  if (t.StartsWith("Present slot")) return tm + "다른 모드가 화면 넘기기에 함께 걸림 (정상): " + t;
  if (t.StartsWith("replacement missing") || t.StartsWith("DDS missing") || t.StartsWith("custom ")) return tm + "빠진 파일: " + t;
  return null;
 }""")
# --- the part description ---
rep("""게임 폴더의 ShaderFixes·d3d11.dll(그래픽 도구)·d3dx.ini 로 들어갑니다. 2D 부대 그림 모드와 같이 쓸 수 있습니다.\"""",
    """게임 폴더의 ShaderFixes·d3d11.dll(계절 맵 전용 그래픽 엔진)로 들어갑니다. 2D 부대 그림 모드와 같이 쓸 수 있습니다.\\r\\n\\r\\n그래픽 엔진은 오른쪽 위 칸에서 고르고 [설치 / 다시 맞추기]를 누릅니다. 예전 엔진(3DMigoto)은 새 엔진에 문제가 있을 때만 고르세요.\"""")
# --- MainForm: the card's controls ---
rep(""" readonly Panel coexist = new Panel();
 readonly System.Windows.Forms.Timer gameTimer""", """ readonly Panel coexist = new Panel();
 readonly RadioButton eNew = new RadioButton(), eOld = new RadioButton();   // v26k57
 readonly Label optNote = new Label();
 bool optLoaded;
 readonly System.Windows.Forms.Timer gameTimer""")
# right column: the card on top
rep("""  var right = new TableLayoutPanel(); right.Dock = DockStyle.Fill; right.ColumnCount = 1; right.RowCount = 5; right.Margin = Padding.Empty;
  right.RowStyles.Add(new RowStyle(SizeType.Absolute, 30));""", """  var right = new TableLayoutPanel(); right.Dock = DockStyle.Fill; right.ColumnCount = 1; right.RowCount = 6; right.Margin = Padding.Empty;
  right.RowStyles.Add(new RowStyle(SizeType.Absolute, 92));    // v26k57: 그래픽 엔진
  right.RowStyles.Add(new RowStyle(SizeType.Absolute, 30));""")
rep("""  right.Controls.Add(descTitle, 0, 0); right.Controls.Add(desc, 0, 1); right.Controls.Add(detailTitle, 0, 2); right.Controls.Add(detail, 0, 3); right.Controls.Add(btns, 0, 4);""",
    """  right.Controls.Add(BuildOptions(), 0, 0);
  right.Controls.Add(descTitle, 0, 1); right.Controls.Add(desc, 0, 2); right.Controls.Add(detailTitle, 0, 3); right.Controls.Add(detail, 0, 4); right.Controls.Add(btns, 0, 5);""")
rep(""" void PaintCell(object sender, DataGridViewCellPaintingEventArgs e) {""", """ // v26k57: 그래픽 엔진 (고른 뒤 [설치 / 다시 맞추기])
 Control BuildOptions() {
  var card = new TableLayoutPanel(); card.Dock = DockStyle.Fill; card.ColumnCount = 1; card.RowCount = 2; card.Margin = new Padding(0, 0, 0, 10); card.Padding = new Padding(12, 8, 12, 4); card.BackColor = Theme.Card;
  card.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
  card.RowStyles.Add(new RowStyle(SizeType.Absolute, 32)); card.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
  card.Controls.Add(OptRow("그래픽 엔진", eNew, "새 엔진", eOld, "예전 엔진 (문제 있을 때만)"), 0, 0);
  optNote.Dock = DockStyle.Fill; optNote.ForeColor = Theme.Mute; optNote.BackColor = Theme.Card; optNote.Font = Theme.Ui(9f); optNote.AutoEllipsis = true; optNote.TextAlign = ContentAlignment.TopLeft; optNote.Margin = new Padding(0, 2, 0, 0);
  card.Controls.Add(optNote, 0, 1);
  card.Paint += delegate(object s, PaintEventArgs e) { using (var pen = new Pen(Theme.Line)) e.Graphics.DrawRectangle(pen, 0, 0, card.Width - 1, card.Height - 1); };
  eNew.Checked = true;
  foreach (var rb in new[] { eNew, eOld }) rb.CheckedChanged += delegate { ShowOptNote(); };
  ShowOptNote();
  return card;
 }
 FlowLayoutPanel OptRow(string title, RadioButton a, string at, RadioButton b, string bt) {
  var row = new FlowLayoutPanel(); row.Dock = DockStyle.Fill; row.WrapContents = false; row.Margin = Padding.Empty; row.Padding = Padding.Empty; row.BackColor = Theme.Card;
  var l = new Label(); l.Text = title; l.AutoSize = false; l.Width = 104; l.Height = 28; l.TextAlign = ContentAlignment.MiddleLeft; l.Font = Theme.UiB(10f); l.ForeColor = Theme.Ink; l.BackColor = Theme.Card; l.Margin = new Padding(0, 0, 4, 0);
  row.Controls.Add(l);
  a.Text = at; b.Text = bt;
  foreach (var rb in new[] { a, b }) { rb.AutoSize = true; rb.Font = Theme.Ui(10f); rb.ForeColor = Theme.Ink; rb.BackColor = Theme.Card; rb.Margin = new Padding(0, 4, 16, 0); row.Controls.Add(rb); }
  return row;
 }
 void ShowOptNote() {
  if (eOld.Checked) optNote.Text = "예전 엔진 = 지금까지 쓰던 3DMigoto. 새 엔진에 문제가 있을 때만 고르세요. 그림은 같습니다.";
  else optNote.Text = "고른 뒤 [설치 / 다시 맞추기] · 몇 초면 바뀝니다 (게임은 끈 상태).";
 }
 void PaintCell(object sender, DataGridViewCellPaintingEventArgs e) {""")
# after a check: the card shows what is installed (once; the player's own pick is kept after that)
rep("""   try { BeginInvoke(new Action(delegate { snap = s; checking = false; grid.Invalidate(); coexist.Invalidate(); ShowPartDetail(); ShowStatus(); })); } catch (Exception) { }""",
    """   try { BeginInvoke(new Action(delegate { snap = s; checking = false; LoadOptions(); grid.Invalidate(); coexist.Invalidate(); ShowPartDetail(); ShowStatus(); })); } catch (Exception) { }""")
rep(""" void ShowPartDetail() {""", """ void LoadOptions() {
  if (optLoaded || snap == null || snap.Overall == 4) return;
  optLoaded = true;
  if (snap.EngineOld) eOld.Checked = true; else eNew.Checked = true;
  ShowOptNote();
 }
 void ShowPartDetail() {""")
# status line: the engine after the version
rep("""  else if (snap.Overall == 1) { add("설치됨 ", Theme.Ink, false); add(Pkg.Version, Theme.Ink, true); add(" (3/3)", Theme.Ink, false); }""",
    """  else if (snap.Overall == 1) { add("설치됨 ", Theme.Ink, false); add(Pkg.Version, Theme.Ink, true); add(" (3/3)", Theme.Ink, false); add("  ·  엔진: ", Theme.Ink, false); add(snap.EngineOld ? "예전(3DMigoto)" : "새 엔진", Theme.Ink, true); }""")
# install: pass the engine pick
rep("""  string g = game; string tools = Path.Combine(Pkg.Root, "tools");
  Say((remove ? "제거" : "설치") + " 시작 — 계절 맵 " + Pkg.Version + " / 게임 폴더: " + g);""", """  string g = game; string tools = Path.Combine(Pkg.Root, "tools");
  string picks = optLoaded ? " -Engine " + (eOld.Checked ? "Old" : "New") : "";   // v26k57 (확인 전이면 지난번 고른 그대로)
  string pickText = !optLoaded ? "엔진: 지난번 그대로" : "엔진: " + (eOld.Checked ? "예전(3DMigoto)" : "새 엔진");
  Say((remove ? "제거" : "설치") + " 시작 — 계절 맵 " + Pkg.Version + " / 게임 폴더: " + g + (remove ? "" : " / " + pickText));""")
rep("""     int s = RunPs(Path.Combine(tools, "Season.ps1"), "-Mode Install -GameDir " + Q(g));""",
    """     int s = RunPs(Path.Combine(tools, "Season.ps1"), "-Mode Install -GameDir " + Q(g) + picks);""")
rep("""  installBtn.Enabled = idle && GameDir.Valid(game); removeBtn.Enabled""", """  foreach (var rb in new[] { eNew, eOld }) if (rb.Parent != null) rb.Parent.Enabled = idle;
  installBtn.Enabled = idle && GameDir.Valid(game); removeBtn.Enabled""")
rep("""// 삼국지14 CE 계절 맵 설치기 (2026-11-11 첫 판)""", """// 삼국지14 CE 계절 맵 설치기 (2026-11-11 첫 판, v26k57: 그래픽 엔진 칸)""")
open(os.path.join(HERE, 'support/installer/SeasonSetup.cs'), 'wb').write(b'\xef\xbb\xbf' + s.encode('utf-8'))
print('SeasonSetup.cs written')
