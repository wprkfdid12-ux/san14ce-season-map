/* SeasonGfx host test: the engine (sgx.c, unchanged) built for Linux with Windows calling conventions, run against fake D3D11 / DXGI
   objects that keep real state (bindings with reference counts, private data, maps), plus stand-ins for the other mods that touch
   the same objects (map expansion table copies, AI mod Present hook, integrated patch context-state swap).
   usage: harness <root dir> <scenario> */
#include "../engine/sgx.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <stdarg.h>

static char ROOT[512];
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ======================= Win32 stand-ins ======================= */
#define H_SELF ((HMODULE)0x1000)
#define H_SS   ((HMODULE)0x2000)
#define H_DXGI ((HMODULE)0x3000)
#define H_SYS  ((HMODULE)0x4000)
#define H_EXE  ((HMODULE)0x5000)
#define H_AIMOD ((HMODULE)0x6000)
static int g_no_seasonsync;
static void w2a(const u16 *w, char *a, int n) { int i = 0; for (; w[i] && i < n - 1; i++) a[i] = (char)w[i]; a[i] = 0; }
static void path_of(const u16 *w, char *out)        /* C:\G\x\y -> ROOT/x/y */
{
    char a[700]; w2a(w, a, 700);
    if (!strncmp(a, "C:\\G\\", 5)) { sprintf(out, "%s/%s", ROOT, a + 5); } else strcpy(out, a);
    for (char *p = out; *p; p++) if (*p == '\\') *p = '/';
}
HMODULE WINAPI LoadLibraryW(const u16 *p)
{
    char a[700]; w2a(p, a, 700);
    if (!strcmp(a, "C:\\G\\SeasonSync.dll")) return g_no_seasonsync ? 0 : H_SS;
    if (!strcmp(a, "C:\\W\\dxgi.dll")) return H_DXGI;
    if (!strcmp(a, "C:\\W\\d3d11.dll")) return H_SYS;
    printf("  LoadLibraryW(%s) unexpected\n", a); return 0;
}
static HRESULT CC fake_create(void *, int, void *, u32, const u32 *, u32, u32, void **, u32 *, void **);
static HRESULT CC fake_cf1(const GUID *, void **);
void *WINAPI GetProcAddress(HMODULE m, const char *n)
{
    if ((m == H_SS || m == H_SYS) && !strcmp(n, "D3D11CreateDevice")) return (void *)fake_create;
    if (m == H_DXGI && !strcmp(n, "CreateDXGIFactory1")) return (void *)fake_cf1;
    printf("  GetProcAddress(%p, %s) unexpected\n", m, n); return 0;
}
HMODULE WINAPI GetModuleHandleW(const u16 *n) { (void)n; return 0; }
static HMODULE g_self_alias;           /* pe_run: the loaded d3d11.dll file */
DWORD WINAPI GetModuleFileNameW(HMODULE h, u16 *b, DWORD n)
{
    const char *s = (h == H_SELF || (h && h == g_self_alias)) ? "C:\\G\\d3d11.dll" : h == H_AIMOD ? "C:\\G\\SAN14_Layout.dll" : h == H_DXGI ? "C:\\W\\dxgi.dll" : "C:\\G\\SAN14CE_KO.exe";
    DWORD i = 0; for (; s[i] && i < n - 1; i++) b[i] = (u8)s[i]; b[i] = 0; return i;
}
UINT WINAPI GetSystemDirectoryW(u16 *b, UINT n) { const char *s = "C:\\W"; UINT i = 0; for (; s[i] && i < n - 1; i++) b[i] = (u8)s[i]; b[i] = 0; return i; }
BOOL WINAPI VirtualProtect(void *a, SIZE_T n, DWORD f, DWORD *o) { (void)a; (void)n; (void)f; *o = 4; return 1; }
void *WINAPI VirtualAlloc(void *a, SIZE_T n, DWORD t, DWORD p) { (void)a; (void)t; (void)p; void *m = 0; if (posix_memalign(&m, 4096, n)) return 0; memset(m, 0, n); return m; }
HANDLE WINAPI CreateFileW(const u16 *p, DWORD acc, DWORD sh, void *sa, DWORD disp, DWORD fl, HANDLE t)
{
    (void)sh; (void)sa; (void)fl; (void)t; char a[1024]; path_of(p, a);
    FILE *f = 0;
    if (acc == 0x80000000) f = fopen(a, "rb");
    else if (acc == 4) f = fopen(a, "ab");
    else if (disp == 2) f = fopen(a, "wb");
    else f = fopen(a, "r+b");
    return f ? (HANDLE)f : (HANDLE)(i64)-1;
}
BOOL WINAPI ReadFile(HANDLE h, void *b, DWORD n, DWORD *r, void *o) { (void)o; *r = (DWORD)fread(b, 1, n, (FILE *)h); return 1; }
BOOL WINAPI WriteFile(HANDLE h, const void *b, DWORD n, DWORD *w, void *o) { (void)o; *w = (DWORD)fwrite(b, 1, n, (FILE *)h); return 1; }
BOOL WINAPI CloseHandle(HANDLE h) { if (h && h != (HANDLE)(i64)-1) fclose((FILE *)h); return 1; }
DWORD WINAPI GetFileSize(HANDLE h, DWORD *hi) { (void)hi; FILE *f = (FILE *)h; long c = ftell(f); fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, c, SEEK_SET); return (DWORD)n; }
static int ini_get(const char *path, const char *sec, const char *key, char *val)
{
    FILE *f = fopen(path, "rb"); if (!f) return 0; char line[512], cur[128] = ""; int found = 0;
    while (fgets(line, sizeof line, f)) {
        char *s = line; while (*s == ' ') s++; s[strcspn(s, "\r\n")] = 0;
        if (*s == '[') { char *e = strchr(s, ']'); if (e) { *e = 0; strcpy(cur, s + 1); } continue; }
        char *eq = strchr(s, '='); if (!eq || strcasecmp(cur, sec)) continue;
        char k[128]; int kl = (int)(eq - s); while (kl && s[kl - 1] == ' ') kl--; memcpy(k, s, kl); k[kl] = 0;
        if (!strcasecmp(k, key)) { char *v = eq + 1; while (*v == ' ') v++; strcpy(val, v); found = 1; }
    }
    fclose(f); return found;
}
UINT WINAPI GetPrivateProfileIntW(const u16 *sec, const u16 *key, int def, const u16 *path)
{
    char p[1024], s[128], k[128], v[256]; path_of(path, p); w2a(sec, s, 128); w2a(key, k, 128);
    if (!ini_get(p, s, k, v)) return (UINT)def;
    return (UINT)atoi(v);
}
BOOL WINAPI WritePrivateProfileStringW(const u16 *sec, const u16 *key, const u16 *val, const u16 *path)
{
    char p[1024], s[128], k[128], v[256]; path_of(path, p); w2a(sec, s, 128); w2a(key, k, 128); w2a(val, v, 256);
    /* small: keep other keys, replace this one */
    char buf[8192] = ""; FILE *f = fopen(p, "rb"); char lines[64][256]; int nl = 0;
    if (f) { while (nl < 64 && fgets(lines[nl], 256, f)) { lines[nl][strcspn(lines[nl], "\r\n")] = 0; nl++; } fclose(f); }
    int insec = 0, done = 0, secat = -1;
    for (int i = 0; i < nl; i++) {
        if (lines[i][0] == '[') { insec = !strncasecmp(lines[i] + 1, s, strlen(s)) && lines[i][1 + strlen(s)] == ']'; if (insec) secat = i; }
        else if (insec && !strncasecmp(lines[i], k, strlen(k)) && lines[i][strlen(k)] == '=') { sprintf(lines[i], "%s=%s", k, v); done = 1; }
    }
    for (int i = 0; i < nl; i++) { strcat(buf, lines[i]); strcat(buf, "\r\n"); if (!done && i == secat) { char t[300]; sprintf(t, "%s=%s\r\n", k, v); strcat(buf, t); done = 1; } }
    if (!done) { char t[300]; sprintf(t, "[%s]\r\n%s=%s\r\n", s, k, v); strcat(buf, t); }
    f = fopen(p, "wb"); if (!f) return 0; fputs(buf, f); fclose(f); return 1;
}
BOOL WINAPI QueryPerformanceCounter(i64 *t) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); *t = ts.tv_sec * 1000000000LL + ts.tv_nsec; return 1; }
BOOL WINAPI QueryPerformanceFrequency(i64 *f) { *f = 1000000000LL; return 1; }
static DWORD g_fake_tick = 100000;
DWORD WINAPI GetTickCount(void) { return g_fake_tick; }
DWORD WINAPI GetCurrentThreadId(void) { return 50580; }
static int g_threads;
HANDLE WINAPI CreateThread(void *sa, SIZE_T st, DWORD (WINAPI *fn)(void *), void *arg, DWORD fl, DWORD *id) { (void)sa; (void)st; (void)fl; (void)id; g_threads++; fn(arg); return (HANDLE)1; }
void WINAPI Sleep(DWORD ms) { (void)ms; }
BOOL WINAPI CreateDirectoryW(const u16 *p, void *sa) { (void)sa; char a[1024]; path_of(p, a); mkdir(a, 0755); return 1; }
static struct { void *lo, *hi; HMODULE h; } g_ranges[16]; static int g_nranges;
static void add_range(void *lo, u64 n, HMODULE h) { g_ranges[g_nranges].lo = lo; g_ranges[g_nranges].hi = (u8 *)lo + n; g_ranges[g_nranges].h = h; g_nranges++; }
BOOL WINAPI GetModuleHandleExW(DWORD fl, const void *a, HMODULE *h)
{
    (void)fl; for (int i = 0; i < g_nranges; i++) if (a >= g_ranges[i].lo && a < g_ranges[i].hi) { *h = g_ranges[i].h; return 1; }
    *h = H_EXE; return 1;
}
static char g_last_box[600]; static int g_boxes;
int WINAPI MessageBoxW(void *w, const u16 *t, const u16 *c, u32 f) { (void)w; (void)c; (void)f; { int i = 0; for (; t[i] && i < 599; i++) g_last_box[i] = t[i] < 128 ? (char)t[i] : (char)0x7e; g_last_box[i] = 0; } g_boxes++; printf("  [notice] %s\n", g_last_box); return 1; }
void WINAPI GetLocalTime(u16 *t) { for (int i = 0; i < 8; i++) t[i] = 0; }
BOOL WINAPI MoveFileExW(const u16 *a, const u16 *b, DWORD f) { (void)f; char x[1024], y[1024]; path_of(a, x); path_of(b, y); return rename(x, y) == 0; }
static long (WINAPI *g_veh)(void *);
void *WINAPI AddVectoredExceptionHandler(u32 first, long (WINAPI *h)(void *)) { (void)first; g_veh = h; return (void *)1; }
static u8 g_keys[256]; static int g_fg = 1, g_keypolls;
short WINAPI GetAsyncKeyState(int vk) { g_keypolls++; return g_keys[vk & 255] ? (short)0x8000 : 0; }
void *WINAPI GetForegroundWindow(void) { return (void *)1; }
DWORD WINAPI GetWindowThreadProcessId(void *w, DWORD *pid) { (void)w; *pid = g_fg ? 7 : 8; return 1; }
DWORD WINAPI GetCurrentProcessId(void) { return 7; }

/* ======================= fake D3D11 / DXGI ======================= */
enum { K_DEV = 1, K_CTX, K_SC, K_FAC, K_ADP, K_XDEV, K_TEX1, K_TEX2, K_BUF, K_SRV, K_UAV, K_RTV, K_DSV, K_SH, K_BLEND, K_DSS, K_RS, K_CSTATE, K_CL };
static const char *KN[] = { "?", "device", "context", "swapchain", "factory", "adapter", "dxgidevice", "tex1d", "tex2d", "buffer", "srv", "uav", "rtv", "dsv", "shader", "blend", "dss", "rs", "ctxstate", "cmdlist" };
typedef struct PD { GUID g; u32 n; u8 d[32]; struct PD *next; } PD;
typedef struct FO FO;
typedef struct CS { FO *sh[6]; FO *srv[6][128]; FO *cb[6][14]; FO *rtv[8]; FO *dsv; FO *uav[8]; FO *blend; float bf[4]; u32 smask; FO *dss; u32 sref; FO *rs; u32 topo; VIEWPORT vp[16]; u32 nvp; } CS;
struct FO {
    void **vt; int kind; long ref; PD *pd; FO *dev, *imm; int id, stage;
    TEX2D_DESC t2; TEX1D_DESC t1; u8 *mem; u32 memsz; int uploads; int mapped;
    FO *res; u32 vdim, vfmt;
    u8 *code; u64 len;
    u8 desc[400];
    CS *cs, *cs_saved; int deferred;
    u32 w, h; int presents;
    FO *scdev; FO *bb;
};
static int g_nobj; static FO *g_objs[200000];
static void *vt_of[32][160];
static void trap(FO *o, int slot) { printf("  TRAP: %s slot %d not in the fake\n", o && o->kind < 20 ? KN[o->kind] : "?", slot); fails++; fflush(stdout); exit(3); }
#include "traps.inc"
static FO *mk(int kind) { FO *o = calloc(1, sizeof(FO)); o->vt = vt_of[kind]; o->kind = kind; o->ref = 1; o->id = ++g_nobj; if (g_nobj < 200000) g_objs[g_nobj] = o; return o; }
static long ref_of(void *o) { return o ? ((FO *)o)->ref : -1; }
#define AR(o) do { if (o) ((FO *)(o))->ref++; } while (0)
#define RL(o) do { if (o) ((FO *)(o))->ref--; } while (0)
static u32 CC f_AddRef(FO *o) { return (u32)++o->ref; }
static u32 CC f_Release(FO *o) { if (o->ref <= 0) { printf("  over-release of %s #%d\n", KN[o->kind], o->id); fails++; } return (u32)--o->ref; }
static HRESULT CC f_GetPD(FO *o, const GUID *g, u32 *n, void *d)
{
    for (PD *p = o->pd; p; p = p->next) if (heq(&p->g, g)) { if (!d) { *n = p->n; return 0; } if (*n < p->n) return 0x887a0003; *n = p->n; memcpy(d, p->d, p->n); return 0; }
    *n = 0; return 0x887a0002;   /* DXGI_ERROR_NOT_FOUND */
}
static HRESULT CC f_SetPD(FO *o, const GUID *g, u32 n, const void *d)
{
    for (PD *p = o->pd; p; p = p->next) if (heq(&p->g, g)) { p->n = n; memcpy(p->d, d, n); return 0; }
    PD *p = calloc(1, sizeof(PD)); p->g = *g; p->n = n; memcpy(p->d, d, n); p->next = o->pd; o->pd = p; return 0;
}
static void CC f_GetDevice(FO *o, void **out) { *out = o->dev; AR(o->dev); }
static HRESULT CC f_QI_child(FO *o, const GUID *g, void **out) { (void)g; *out = o; o->ref++; return 0; }

/* ---- device ---- */
static FO *g_rdev, *g_rctx, *g_xdev, *g_adp, *g_fac; static int g_creates, g_probe_calls;
static FO *g_csc_dev_seen;     /* the device the real CreateSwapChain received */
static HRESULT CC dv_QI(FO *o, const GUID *g, void **out)
{
    if (heq(g, &IID_IUnknown)) { *out = o; o->ref++; return 0; }
    for (int i = 0; i < 6; i++) if (heq(g, &IID_Dev[i])) { *out = o; o->ref++; return 0; }
    if (heq(g, &IID_DXGIDevice)) { *out = g_xdev; g_xdev->ref++; return 0; }
    *out = 0; return 0x80004002;
}
static FO *mk_ctx(FO *dev, int deferred) { FO *c = mk(K_CTX); c->dev = dev; c->cs = calloc(1, sizeof(CS)); c->deferred = deferred; return c; }
static HRESULT CC dv_CreateTex1D(FO *d, const TEX1D_DESC *ds, const SUBRES *init, void **out)
{ FO *t = mk(K_TEX1); t->dev = d; t->t1 = *ds; t->memsz = ds->Width * 16; t->mem = calloc(1, t->memsz); if (init && init->pSysMem) memcpy(t->mem, init->pSysMem, t->memsz); *out = t; return 0; }
static int g_tex2d_made;
static HRESULT CC dv_CreateTex2D(FO *d, const TEX2D_DESC *ds, const SUBRES *init, void **out)
{ (void)init; FO *t = mk(K_TEX2); t->dev = d; t->t2 = *ds; g_tex2d_made++; if (out) *out = t; return 0; }
static HRESULT CC dv_CreateBuffer(FO *d, const void *ds, const SUBRES *init, void **out) { (void)ds; (void)init; FO *t = mk(K_BUF); t->dev = d; *out = t; return 0; }
static HRESULT mkview(FO *d, int kind, FO *res, const u32 *ds, void **out)
{
    FO *v = mk(kind); v->dev = d; v->res = res; AR(res);
    if (ds) { v->vfmt = ds[0]; v->vdim = ds[1]; memcpy(v->desc, ds, kind == K_SRV ? 24 : 20); }
    else if (res && res->kind == K_TEX2) { v->vfmt = res->t2.Format; v->vdim = res->t2.SCount > 1 ? 6 : res->t2.ArraySize > 1 ? 5 : 4; }
    *out = v; return 0;
}
static HRESULT CC dv_CreateSRV(FO *d, FO *r, const u32 *ds, void **o) { return mkview(d, K_SRV, r, ds, o); }
static HRESULT CC dv_CreateUAV(FO *d, FO *r, const u32 *ds, void **o) { return mkview(d, K_UAV, r, ds, o); }
static HRESULT CC dv_CreateRTV(FO *d, FO *r, const u32 *ds, void **o) { return mkview(d, K_RTV, r, ds, o); }
static HRESULT mksh(FO *d, int st, const void *c, SIZE_T n, void **o) { FO *s = mk(K_SH); s->dev = d; s->stage = st; s->code = malloc(n); memcpy(s->code, c, n); s->len = n; if (o) *o = s; return 0; }
static HRESULT CC dv_CreateVS(FO *d, const void *c, SIZE_T n, void *l, void **o) { (void)l; return mksh(d, 0, c, n, o); }
static HRESULT CC dv_CreateGS(FO *d, const void *c, SIZE_T n, void *l, void **o) { (void)l; return mksh(d, 3, c, n, o); }
static HRESULT CC dv_CreateGSSO(FO *d, const void *c, SIZE_T n, void *so, u32 ne, void *st, u32 ns, u32 rs, void *l, void **o) { (void)so; (void)ne; (void)st; (void)ns; (void)rs; (void)l; return mksh(d, 3, c, n, o); }
static HRESULT CC dv_CreatePS(FO *d, const void *c, SIZE_T n, void *l, void **o) { (void)l; if (n >= 4 && !memcmp(c, "BAD!", 4)) return (HRESULT)0x80070057; return mksh(d, 4, c, n, o); }
static HRESULT CC dv_CreateHS(FO *d, const void *c, SIZE_T n, void *l, void **o) { (void)l; return mksh(d, 1, c, n, o); }
static HRESULT CC dv_CreateDS(FO *d, const void *c, SIZE_T n, void *l, void **o) { (void)l; return mksh(d, 2, c, n, o); }
static HRESULT CC dv_CreateBlend(FO *d, const BLEND_DESC *ds, void **o) { FO *s = mk(K_BLEND); s->dev = d; memcpy(s->desc, ds, sizeof(*ds)); *o = s; return 0; }
static HRESULT CC dv_CreateDSS(FO *d, const DS_DESC *ds, void **o) { FO *s = mk(K_DSS); s->dev = d; memcpy(s->desc, ds, sizeof(*ds)); *o = s; return 0; }
static HRESULT CC dv_CreateRS(FO *d, const RS_DESC *ds, void **o) { FO *s = mk(K_RS); s->dev = d; memcpy(s->desc, ds, sizeof(*ds)); *o = s; return 0; }
static HRESULT CC dv_CreateDeferred(FO *d, u32 f, void **o) { (void)f; *o = mk_ctx(d, 1); return 0; }
static void CC dv_GetImm(FO *d, void **o) { FO *c = d->imm ? d->imm : g_rctx; *o = c; c->ref++; }
static HRESULT CC dv_GetPD(FO *o, const GUID *g, u32 *n, void *dd) { return f_GetPD(o, g, n, dd); }
static HRESULT CC dv_SetPD(FO *o, const GUID *g, u32 n, const void *dd) { return f_SetPD(o, g, n, dd); }
static HRESULT CC dv_CreateCtxState(FO *d, u32 f, const u32 *fl, u32 n, u32 sdk, const GUID *g, u32 *ch, void **o) { (void)d; (void)f; (void)fl; (void)n; (void)sdk; (void)g; if (ch) *ch = 0xb000; FO *s = mk(K_CSTATE); s->cs = calloc(1, sizeof(CS)); *o = s; return 0; }
/* ---- dxgi device / adapter / factory ---- */
static HRESULT CC xd_QI(FO *o, const GUID *g, void **out) { (void)o; return dv_QI(g_rdev, g, out); }
static u32 CC xd_AddRef(FO *o) { (void)o; return (u32)++g_rdev->ref; }
static u32 CC xd_Release(FO *o) { (void)o; return (u32)--g_rdev->ref; }
static HRESULT CC xd_GetParent(FO *o, const GUID *g, void **out) { (void)o; (void)g; *out = g_adp; g_adp->ref++; return 0; }
static HRESULT CC xd_GetAdapter(FO *o, void **out) { (void)o; *out = g_adp; g_adp->ref++; return 0; }
static HRESULT CC ad_GetParent(FO *o, const GUID *g, void **out) { (void)o; (void)g; *out = g_fac; g_fac->ref++; return 0; }
static HRESULT CC fa_QI(FO *o, const GUID *g, void **out) { *out = o; o->ref++; (void)g; return 0; }
static FO *mk_sc(FO *dev, u32 w, u32 h) { FO *s = mk(K_SC); s->scdev = dev; dev->ref++; s->w = w; s->h = h; s->bb = mk(K_TEX2); s->bb->t2.Width = w; s->bb->t2.Height = h; s->bb->t2.Format = 28; s->bb->t2.SCount = 1; s->bb->t2.ArraySize = 1; s->bb->t2.MipLevels = 1; return s; }
static int g_real_csc;
static HRESULT CC fa_CreateSwapChain(FO *f, FO *dev, u32 *desc, void **out) { (void)f; g_real_csc++; g_csc_dev_seen = dev; *out = mk_sc(dev, desc[0], desc[1]); return 0; }
static HRESULT CC fa_CreateSwapChainForHwnd(FO *f, FO *dev, void *hwnd, const u32 *d1, const void *fs, void *o, void **out) { (void)f; (void)hwnd; (void)fs; (void)o; g_real_csc++; g_csc_dev_seen = dev; *out = mk_sc(dev, d1[0], d1[1]); return 0; }
static HRESULT CC fake_cf1(const GUID *g, void **out) { (void)g; FO *f = mk(K_FAC); f->vt = vt_of[K_FAC]; *out = f; return 0; }
/* ---- swap chain ---- */
static HRESULT CC sc_fQI(FO *o, const GUID *g, void **out)
{
    if (heq(g, &IID_IUnknown)) { *out = o; o->ref++; return 0; }
    for (int i = 0; i < 7; i++) if (heq(g, &IID_Sc[i])) { *out = o; o->ref++; return 0; }
    *out = 0; return 0x80004002;
}
static HRESULT CC sc_fGetDevice(FO *o, const GUID *g, void **out) { return dv_QI(o->scdev, g, out); }
static int g_real_presents;
static HRESULT CC sc_fPresent(FO *o, u32 a, u32 f) { (void)a; (void)f; o->presents++; g_real_presents++; return 0; }
static HRESULT CC sc_fPresent1(FO *o, u32 a, u32 f, const void *p) { (void)a; (void)f; (void)p; o->presents++; g_real_presents++; return 0; }
static HRESULT CC sc_fGetBuffer(FO *o, u32 i, const GUID *g, void **out) { (void)i; (void)g; *out = o->bb; o->bb->ref++; return 0; }
static HRESULT CC sc_fGetDesc(FO *o, u32 *d) { memset(d, 0, 60); d[0] = o->w; d[1] = o->h; return 0; }
static HRESULT CC sc_fResize(FO *o, u32 n, u32 w, u32 h, u32 f, u32 fl) { (void)n; (void)f; (void)fl; if (w) o->w = w; if (h) o->h = h; return 0; }
/* ---- views / resources ---- */
static void CC vw_GetResource(FO *v, void **out) { *out = v->res; AR(v->res); }
static void CC vw_GetDesc(FO *v, u32 *d) { memset(d, 0, 20); d[0] = v->vfmt; d[1] = v->vdim; }
static void CC t2_GetDesc(FO *t, TEX2D_DESC *d) { *d = t->t2; }
static HRESULT CC qi_self(FO *o, const GUID *g, void **out) { (void)g; *out = o; o->ref++; return 0; }

/* ---- context: real state with references ---- */
typedef struct { int kind; u32 a, b; CS st; FO *ctx; } DR;
static DR *g_draws; static int g_ndraws, g_record = 1, g_draw_total;
static int g_copies; static FO *g_copy_dst, *g_copy_src; static int g_ini_uploads; static float g_ini_seen[NPARAM * 4];
static void bindset(FO **slot, FO *v) { if (*slot == v) return; AR(v); RL(*slot); *slot = v; }
static CS *cs_of(FO *c) { return c->cs; }
static HRESULT CC cx_QI(FO *o, const GUID *g, void **out)
{
    if (heq(g, &IID_IUnknown)) { *out = o; o->ref++; return 0; }
    for (int i = 0; i < 5; i++) if (heq(g, &IID_Ctx[i])) { *out = o; o->ref++; return 0; }
    *out = 0; return 0x80004002;
}
static void record(FO *c, int kind, u32 a, u32 b)
{
    g_draw_total++;
    if (!g_record) return;
    DR *d = &g_draws[g_ndraws++]; d->kind = kind; d->a = a; d->b = b; d->st = *cs_of(c); d->ctx = c;
}
static void CC cx_Draw(FO *c, u32 a, u32 b) { record(c, 13, a, b); }
static void CC cx_DrawIndexed(FO *c, u32 a, u32 b, i32 d) { (void)d; record(c, 12, a, b); }
static void CC cx_DrawIndexedInstanced(FO *c, u32 a, u32 b, u32 x, i32 d, u32 e) { (void)x; (void)d; (void)e; record(c, 20, a, b); }
static void CC cx_DrawInstanced(FO *c, u32 a, u32 b, u32 x, u32 d) { (void)x; (void)d; record(c, 21, a, b); }
static void CC cx_DrawAuto(FO *c) { record(c, 38, 0, 0); }
static void CC cx_DrawIII(FO *c, void *b, u32 o) { (void)b; record(c, 39, o, 0); }
static void CC cx_DrawII(FO *c, void *b, u32 o) { (void)b; record(c, 40, o, 0); }
#define SETSRV(name, st) static void CC name(FO *c, u32 s, u32 n, FO *const *v) { for (u32 i = 0; i < n; i++) bindset(&cs_of(c)->srv[st][s + i], v ? v[i] : 0); }
SETSRV(cx_VSSetSRV, 0) SETSRV(cx_HSSetSRV, 1) SETSRV(cx_DSSetSRV, 2) SETSRV(cx_GSSetSRV, 3) SETSRV(cx_PSSetSRV, 4) SETSRV(cx_CSSetSRV, 5)
#define GETSRV(name, st) static void CC name(FO *c, u32 s, u32 n, FO **v) { for (u32 i = 0; i < n; i++) { v[i] = cs_of(c)->srv[st][s + i]; AR(v[i]); } }
GETSRV(cx_VSGetSRV, 0) GETSRV(cx_PSGetSRV, 4)
#define SETSH(name, st) static void CC name(FO *c, FO *s, void *const *ci, u32 n) { (void)ci; (void)n; bindset(&cs_of(c)->sh[st], s); }
SETSH(cx_VSSetShader, 0) SETSH(cx_HSSetShader, 1) SETSH(cx_DSSetShader, 2) SETSH(cx_GSSetShader, 3) SETSH(cx_PSSetShader, 4)
#define GETSH(name, st) static void CC name(FO *c, FO **s, void **ci, u32 *n) { *s = cs_of(c)->sh[st]; AR(*s); if (n) *n = 0; (void)ci; }
GETSH(cx_VSGetShader, 0) GETSH(cx_HSGetShader, 1) GETSH(cx_DSGetShader, 2) GETSH(cx_GSGetShader, 3) GETSH(cx_PSGetShader, 4)
#define SETCB(name, st) static void CC name(FO *c, u32 s, u32 n, FO *const *v) { for (u32 i = 0; i < n; i++) bindset(&cs_of(c)->cb[st][s + i], v ? v[i] : 0); }
SETCB(cx_VSSetCB, 0) SETCB(cx_PSSetCB, 4)
#define GETCB(name, st) static void CC name(FO *c, u32 s, u32 n, FO **v) { for (u32 i = 0; i < n; i++) { v[i] = cs_of(c)->cb[st][s + i]; AR(v[i]); } }
GETCB(cx_VSGetCB, 0) GETCB(cx_PSGetCB, 4)
static void CC cx_OMSetRT(FO *c, u32 n, FO *const *r, FO *d) { CS *s = cs_of(c); for (u32 i = 0; i < 8; i++) bindset(&s->rtv[i], i < n && r ? r[i] : 0); bindset(&s->dsv, d); }
static void CC cx_OMSetRTUAV(FO *c, u32 nr, FO *const *r, FO *d, u32 us, u32 nu, FO *const *u, const u32 *cnt)
{
    (void)cnt; CS *s = cs_of(c);
    if (nr != 0xffffffffu) { for (u32 i = 0; i < 8; i++) bindset(&s->rtv[i], i < nr && r ? r[i] : 0); bindset(&s->dsv, d); }
    if (nu != 0xffffffffu) { for (u32 i = 0; i < 8; i++) bindset(&s->uav[i], (i >= us && i < us + nu && u) ? u[i - us] : 0); }
}
static void CC cx_OMGetRT(FO *c, u32 n, FO **r, FO **d) { CS *s = cs_of(c); for (u32 i = 0; i < n; i++) { r[i] = s->rtv[i]; AR(r[i]); } if (d) { *d = s->dsv; AR(*d); } }
static void CC cx_OMGetRTUAV(FO *c, u32 nr, FO **r, FO **d, u32 us, u32 nu, FO **u) { CS *s = cs_of(c); if (r) for (u32 i = 0; i < nr; i++) { r[i] = s->rtv[i]; AR(r[i]); } if (d) { *d = s->dsv; AR(*d); } if (u) for (u32 i = 0; i < nu; i++) { u[i] = s->uav[us + i]; AR(u[i]); } }
static void CC cx_OMSetBlend(FO *c, FO *b, const float *f, u32 m) { CS *s = cs_of(c); bindset(&s->blend, b); if (f) memcpy(s->bf, f, 16); s->smask = m; }
static void CC cx_OMGetBlend(FO *c, FO **b, float *f, u32 *m) { CS *s = cs_of(c); *b = s->blend; AR(*b); if (f) memcpy(f, s->bf, 16); if (m) *m = s->smask; }
static void CC cx_OMSetDS(FO *c, FO *d, u32 r) { CS *s = cs_of(c); bindset(&s->dss, d); s->sref = r; }
static void CC cx_OMGetDS(FO *c, FO **d, u32 *r) { CS *s = cs_of(c); *d = s->dss; AR(*d); if (r) *r = s->sref; }
static void CC cx_RSSetState(FO *c, FO *r) { bindset(&cs_of(c)->rs, r); }
static void CC cx_RSGetState(FO *c, FO **r) { *r = cs_of(c)->rs; AR(*r); }
static void CC cx_RSSetVP(FO *c, u32 n, const VIEWPORT *v) { CS *s = cs_of(c); s->nvp = n; memcpy(s->vp, v, n * sizeof(VIEWPORT)); }
static void CC cx_RSGetVP(FO *c, u32 *n, VIEWPORT *v) { CS *s = cs_of(c); if (v) memcpy(v, s->vp, s->nvp * sizeof(VIEWPORT)); *n = s->nvp; }
static void CC cx_IASetTopo(FO *c, u32 t) { cs_of(c)->topo = t; }
static void CC cx_IAGetTopo(FO *c, u32 *t) { *t = cs_of(c)->topo; }
static void CC cx_CopyResource(FO *c, FO *d, FO *s) { (void)c; g_copies++; g_copy_dst = d; g_copy_src = s; }
static HRESULT CC cx_Map(FO *c, FO *r, u32 sub, u32 t, u32 f, MAPPED *m) { (void)c; (void)sub; (void)f; if (t != 4 || r->kind != K_TEX1) { printf("  Map: unexpected\n"); fails++; } r->mapped = 1; m->pData = r->mem; m->RowPitch = r->memsz; return 0; }
static void CC cx_Unmap(FO *c, FO *r, u32 s) { (void)c; (void)s; r->mapped = 0; r->uploads++; g_ini_uploads++; memcpy(g_ini_seen, r->mem, sizeof(g_ini_seen)); }
static void cs_clear(CS *s)
{
    for (int st = 0; st < 6; st++) { bindset(&s->sh[st], 0); for (int i = 0; i < 128; i++) bindset(&s->srv[st][i], 0); for (int i = 0; i < 14; i++) bindset(&s->cb[st][i], 0); }
    for (int i = 0; i < 8; i++) { bindset(&s->rtv[i], 0); bindset(&s->uav[i], 0); }
    bindset(&s->dsv, 0); bindset(&s->blend, 0); bindset(&s->dss, 0); bindset(&s->rs, 0); s->topo = 0; s->nvp = 0; s->sref = 0; s->smask = 0;
}
static void CC cx_ClearState(FO *c) { cs_clear(cs_of(c)); }
static u32 CC cx_GetType(FO *c) { return (u32)c->deferred; }
static int g_execs;
static void CC cx_ExecuteCommandList(FO *c, FO *cl, BOOL restore) { (void)cl; g_execs++; if (!restore) cs_clear(cs_of(c)); }
static HRESULT CC cx_FinishCommandList(FO *c, BOOL restore, void **out) { *out = mk(K_CL); if (!restore) cs_clear(cs_of(c)); return 0; }
static void CC cx_SwapState(FO *c, FO *st, void **prev) { if (prev) { FO *p = mk(K_CSTATE); p->cs = c->cs; *prev = p; } c->cs = st->cs; }
static int g_clearviews;
static void CC cx_ClearView(FO *c, void *v, const float *col, const void *r, u32 n) { (void)c; (void)v; (void)col; (void)r; (void)n; g_clearviews++; }
static void CC cx_noop(FO *c) { (void)c; }
static int g_misc_calls;
static void CC cx_Scissor(FO *c, u32 n, const void *r) { (void)c; (void)n; (void)r; g_misc_calls++; }
static void CC cx_ClearRTV(FO *c, FO *v, const float *col) { (void)c; (void)v; (void)col; g_misc_calls++; }
static void CC cx_ClearDSV(FO *c, FO *v, u32 f, float d, u8 s) { (void)c; (void)v; (void)f; (void)d; (void)s; g_misc_calls++; }

static void fake_tables(void)
{
    for (int k = 0; k < 32; k++) for (int i = 0; i < 160; i++) vt_of[k][i] = trap_tab[i];
    for (int k = 1; k < 20; k++) { vt_of[k][0] = (void *)qi_self; vt_of[k][1] = (void *)f_AddRef; vt_of[k][2] = (void *)f_Release; }
    for (int k = K_CTX; k < 20; k++) if (k != K_SC && k != K_FAC && k != K_ADP && k != K_XDEV) { vt_of[k][3] = (void *)f_GetDevice; vt_of[k][4] = (void *)f_GetPD; vt_of[k][5] = (void *)f_SetPD; }
    void **d = vt_of[K_DEV];
    d[0] = (void *)dv_QI; d[3] = (void *)dv_CreateBuffer; d[4] = (void *)dv_CreateTex1D; d[5] = (void *)dv_CreateTex2D; d[7] = (void *)dv_CreateSRV; d[8] = (void *)dv_CreateUAV; d[9] = (void *)dv_CreateRTV;
    d[12] = (void *)dv_CreateVS; d[13] = (void *)dv_CreateGS; d[14] = (void *)dv_CreateGSSO; d[15] = (void *)dv_CreatePS; d[16] = (void *)dv_CreateHS; d[17] = (void *)dv_CreateDS;
    d[20] = (void *)dv_CreateBlend; d[21] = (void *)dv_CreateDSS; d[22] = (void *)dv_CreateRS; d[27] = (void *)dv_CreateDeferred; d[34] = (void *)dv_GetPD; d[35] = (void *)dv_SetPD;
    d[40] = (void *)dv_GetImm; d[43] = (void *)dv_GetImm; d[44] = (void *)dv_CreateDeferred; d[47] = (void *)dv_CreateCtxState;
    void **x = vt_of[K_XDEV]; x[0] = (void *)xd_QI; x[1] = (void *)xd_AddRef; x[2] = (void *)xd_Release; x[6] = (void *)xd_GetParent; x[7] = (void *)xd_GetAdapter;
    vt_of[K_ADP][6] = (void *)ad_GetParent;
    void **f = vt_of[K_FAC]; f[0] = (void *)fa_QI; f[10] = (void *)fa_CreateSwapChain; f[15] = (void *)fa_CreateSwapChainForHwnd;
    void **s = vt_of[K_SC]; s[0] = (void *)sc_fQI; s[7] = (void *)sc_fGetDevice; s[8] = (void *)sc_fPresent; s[9] = (void *)sc_fGetBuffer; s[12] = (void *)sc_fGetDesc; s[13] = (void *)sc_fResize; s[22] = (void *)sc_fPresent1;
    for (int k = K_SRV; k <= K_DSV; k++) { vt_of[k][7] = (void *)vw_GetResource; vt_of[k][8] = (void *)vw_GetDesc; }
    vt_of[K_TEX2][10] = (void *)t2_GetDesc;
    void **c = vt_of[K_CTX];
    c[0] = (void *)cx_QI; c[7] = (void *)cx_VSSetCB; c[8] = (void *)cx_PSSetSRV; c[9] = (void *)cx_PSSetShader; c[11] = (void *)cx_VSSetShader; c[12] = (void *)cx_DrawIndexed; c[13] = (void *)cx_Draw;
    c[14] = (void *)cx_Map; c[15] = (void *)cx_Unmap; c[16] = (void *)cx_PSSetCB; c[20] = (void *)cx_DrawIndexedInstanced; c[21] = (void *)cx_DrawInstanced; c[23] = (void *)cx_GSSetShader;
    c[24] = (void *)cx_IASetTopo; c[25] = (void *)cx_VSSetSRV; c[31] = (void *)cx_GSSetSRV; c[33] = (void *)cx_OMSetRT; c[34] = (void *)cx_OMSetRTUAV; c[35] = (void *)cx_OMSetBlend; c[36] = (void *)cx_OMSetDS;
    c[38] = (void *)cx_DrawAuto; c[39] = (void *)cx_DrawIII; c[40] = (void *)cx_DrawII; c[43] = (void *)cx_RSSetState; c[44] = (void *)cx_RSSetVP; c[47] = (void *)cx_CopyResource;
    c[58] = (void *)cx_ExecuteCommandList; c[59] = (void *)cx_HSSetSRV; c[60] = (void *)cx_HSSetShader; c[63] = (void *)cx_DSSetSRV; c[64] = (void *)cx_DSSetShader; c[67] = (void *)cx_CSSetSRV;
    c[72] = (void *)cx_VSGetCB; c[73] = (void *)cx_PSGetSRV; c[74] = (void *)cx_PSGetShader; c[76] = (void *)cx_VSGetShader; c[77] = (void *)cx_PSGetCB; c[82] = (void *)cx_GSGetShader;
    c[83] = (void *)cx_IAGetTopo; c[84] = (void *)cx_VSGetSRV; c[89] = (void *)cx_OMGetRT; c[90] = (void *)cx_OMGetRTUAV; c[91] = (void *)cx_OMGetBlend; c[92] = (void *)cx_OMGetDS;
    c[94] = (void *)cx_RSGetState; c[95] = (void *)cx_RSGetVP; c[98] = (void *)cx_HSGetShader; c[102] = (void *)cx_DSGetShader; c[110] = (void *)cx_ClearState; c[111] = (void *)cx_noop;
    c[45] = (void *)cx_Scissor; c[50] = (void *)cx_ClearRTV; c[53] = (void *)cx_ClearDSV; c[112] = (void *)cx_GetType; c[114] = (void *)cx_FinishCommandList; c[131] = (void *)cx_SwapState; c[132] = (void *)cx_ClearView;
    add_range(vt_of[K_FAC], sizeof(vt_of[K_FAC]), H_DXGI);
    add_range((void *)fa_CreateSwapChain, 1, H_DXGI); add_range((void *)fa_CreateSwapChainForHwnd, 1, H_DXGI);
}
static HRESULT CC fake_create(void *ad, int ty, void *sw, u32 fl, const u32 *lv, u32 nl, u32 sdk, void **dev, u32 *got, void **ctx)
{
    (void)ad; (void)ty; (void)sw; (void)fl; (void)lv; (void)nl; (void)sdk;
    if (got) *got = 0xb000;
    if (!dev && !ctx) { g_probe_calls++; return 0; }
    g_creates++;
    if (!g_rdev) { g_rdev = mk(K_DEV); g_rctx = mk_ctx(g_rdev, 0); g_xdev = mk(K_XDEV); g_adp = mk(K_ADP); g_fac = mk(K_FAC); }
    else { FO *d2 = mk(K_DEV); FO *c2 = mk_ctx(d2, 0); d2->imm = c2; if (dev) *dev = d2; else RL(d2); if (ctx) *ctx = c2; else RL(c2); return 0; }
    if (dev) { *dev = g_rdev; } else RL(g_rdev);
    if (ctx) { *ctx = g_rctx; } else RL(g_rctx);
    return 0;
}

/* ======================= helpers for scenarios ======================= */
static u64 test_hash(const u8 *c, u64 n) { if (n >= 12 && !memcmp(c, "TEST", 4)) { u64 h; memcpy(&h, c + 4, 8); return h; } return fnv64(c, n); }
static void *shader(void *dev, int st, u64 hash)
{
    u8 code[16]; memcpy(code, "TEST", 4); memcpy(code + 4, &hash, 8); memset(code + 12, 0xab, 4);
    void *o = 0; int slot = st == 0 ? 12 : st == 1 ? 16 : st == 2 ? 17 : st == 3 ? 13 : 15;
    HRESULT r = ((HRESULT (CC *)(void *, const void *, SIZE_T, void *, void **))VT(dev)[slot])(dev, code, 16, 0, &o);
    CHECK(r >= 0 && o, "shader create");
    return o;
}
static u8 *file_bytes(const char *rel, u32 *n) { char p[1024]; sprintf(p, "%s/%s", ROOT, rel); FILE *f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET); u8 *b = malloc(l); if (fread(b, 1, l, f) != (size_t)l) { fclose(f); return 0; } fclose(f); *n = (u32)l; return b; }
#define CALL(o, slot, T, ...) ((T)VT(o)[slot])(o, __VA_ARGS__)
typedef void (CC *t_set3)(void *, u32, u32, void *const *);
typedef void (CC *t_setsh)(void *, void *, void *const *, u32);
static void vs_set(void *c, void *s) { CALL(c, 11, t_setsh, s, 0, 0); }
static void ps_set(void *c, void *s) { CALL(c, 9, t_setsh, s, 0, 0); }
static void ps_srv(void *c, u32 slot, void *v) { CALL(c, 8, t_set3, slot, 1, &v); }
static void vs_srv(void *c, u32 slot, void *v) { CALL(c, 25, t_set3, slot, 1, &v); }
static void vs_cb(void *c, u32 slot, void *b) { CALL(c, 7, t_set3, slot, 1, &b); }
static void ps_cb(void *c, u32 slot, void *b) { CALL(c, 16, t_set3, slot, 1, &b); }
static void draw(void *c, u32 n) { CALL(c, 13, void (CC *)(void *, u32, u32), n, 0); }
static void drawi(void *c, u32 n) { CALL(c, 12, void (CC *)(void *, u32, u32, i32), n, 0, 0); }
static void present(void *sc) { CALL(sc, 8, HRESULT (CC *)(void *, u32, u32), 0, 0); }
static FO *tex2(void *dev, u32 w, u32 h, u32 fmt, const void *data, u32 pitch)
{
    TEX2D_DESC d = { w, h, 1, 1, fmt, 1, 0, 0, 8, 0, 0 }; SUBRES s = { data, pitch, pitch * h }; void *t = 0;
    CALL(dev, 5, HRESULT (CC *)(void *, const TEX2D_DESC *, const SUBRES *, void **), &d, data ? &s : 0, &t); return (FO *)t;
}
static FO *srv_of(void *dev, FO *t) { void *v = 0; CALL(dev, 7, HRESULT (CC *)(void *, void *, const void *, void **), t, 0, &v); return (FO *)v; }
/* forge a texture whose 3DMigoto hash is the given one: 16x16 RGBA, the last four bytes of the hashed data chosen (CRC is linear) */
static u32 crc_ref(u32 seed, const u8 *p, u64 n) { u32 c = ~seed; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0x82F63B78u : c >> 1; } return ~c; }
static u32 hash_ref_rgba16(const u8 *data, u32 rw, u32 rh)   /* 3DMigoto: v1.2.1 length W*H*A = 256 <= pitch*H = 1024 -> crc32c(0, data, 256); then the desc */
{
    TEX2D_DESC d = { 16, 16, 1, 1, 28, 1, 0, 0, 8, 0, 0 };
    if ((16 == rw && 16 == rh)) { d.Width = d.Height = 0x53524553u; }
    return crc_ref(crc_ref(0, data, 256), (const u8 *)&d, 44);
}
static void forge(u8 *data, u32 target)
{
    /* solve data[252..255] so that hash_ref(data) == target */
    memset(data + 252, 0, 4); u32 base = hash_ref_rgba16(data, 0, 0); u32 col[32];
    for (int b = 0; b < 32; b++) { memset(data + 252, 0, 4); data[252 + b / 8] = (u8)(1 << (b % 8)); col[b] = hash_ref_rgba16(data, 0, 0) ^ base; }
    u32 want = target ^ base, rows[32]; int piv[32]; u32 comb[32];
    for (int b = 0; b < 32; b++) { rows[b] = col[b]; comb[b] = 1u << b; }
    int rank = 0; for (int bit = 31; bit >= 0; bit--) { int r = -1; for (int i = rank; i < 32; i++) if (rows[i] >> bit & 1) { r = i; break; } if (r < 0) continue;
        u32 t = rows[r]; rows[r] = rows[rank]; rows[rank] = t; t = comb[r]; comb[r] = comb[rank]; comb[rank] = t;
        for (int i = 0; i < 32; i++) if (i != rank && (rows[i] >> bit & 1)) { rows[i] ^= rows[rank]; comb[i] ^= comb[rank]; } piv[rank++] = bit; }
    u32 sel = 0, acc = 0; for (int i = 0; i < rank; i++) if (want >> piv[i] & 1) { sel ^= comb[i]; acc ^= rows[i]; }
    memset(data + 252, 0, 4); for (int b = 0; b < 32; b++) if (sel >> b & 1) data[252 + b / 8] |= (u8)(1 << (b % 8));
    (void)acc;
}
static FO *last_draw_ps(void) { return g_ndraws ? g_draws[g_ndraws - 1].st.sh[4] : 0; }
static FO *unwrap(void *w) { return (FO *)((void **)w)[1]; }   /* our wrapper: { vtable, real } */

#include "scenarios.inc"

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: harness root scenario\n"); return 2; }
    strcpy(ROOT, argv[1]); g_draws = calloc(4096, sizeof(DR));
    fake_tables();
    sgx_test_shader_hash = test_hash;
    sgx_host_init(H_SELF);
    int r = run_scenario(argv[2], argc > 3 ? argv[3] : "");
    printf("%s: %d checks, %d failed\n", argv[2], checks, fails);
    return r ? r : (fails ? 1 : 0);
}
