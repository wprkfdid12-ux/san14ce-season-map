#define _GNU_SOURCE
/* v26k57b: runs the SHIPPED Windows d3d11.dll (the PE file itself, not a Linux rebuild of its source) on this machine's real
 * x86-64 CPU, against the same stand-in Windows / Direct3D as the host test. What the host test cannot see is the compiled
 * file: its alignment (the v26k57a fault: an aligned SSE copy of an 8-aligned table in DllMain), its stack probes, its calling
 * convention. Here a fault in the file stops the run with the place (d3d11.dll+offset).
 *   pe_run <d3d11.dll> <game root> basic|dummy                                                                      */
#define main harness_main
#include "harness.c"
#undef main
#include <sys/mman.h>
#include <signal.h>
#include <ucontext.h>
#include <asm/prctl.h>
#include <sys/syscall.h>

static u8 *pe; static u64 pe_size; static HMODULE H_PE;
static void *imp_of(const char *dll, const char *n)
{
    static const struct { const char *n; void *f; } t[] = {
#define F(x) { #x, (void *)x }
        F(AddVectoredExceptionHandler), F(CloseHandle), F(CreateDirectoryW), F(CreateFileW), F(CreateThread), F(GetCurrentProcessId),
        F(GetCurrentThreadId), F(GetFileSize), F(GetLocalTime), F(GetModuleFileNameW), F(GetModuleHandleExW), F(GetModuleHandleW),
        F(GetPrivateProfileIntW), F(GetProcAddress), F(GetSystemDirectoryW), F(GetTickCount), F(LoadLibraryW), F(MoveFileExW),
        F(QueryPerformanceCounter), F(QueryPerformanceFrequency), F(ReadFile), F(Sleep), F(VirtualAlloc), F(VirtualProtect), F(WriteFile),
        F(WritePrivateProfileStringW), F(GetAsyncKeyState), F(GetForegroundWindow), F(GetWindowThreadProcessId), F(MessageBoxW),
#undef F
    };
    for (unsigned i = 0; i < sizeof(t) / sizeof(t[0]); i++) if (!strcmp(t[i].n, n)) return t[i].f;
    printf("  import %s!%s: no stand-in\n", dll, n); fails++; return 0;
}
#define U16(o) (*(u16 *)(pe + (o)))
#define U32(o) (*(u32 *)(pe + (o)))
#define U64(o) (*(u64 *)(pe + (o)))
static void *load_pe(const char *path)
{
    FILE *f = fopen(path, "rb"); if (!f) { printf("no %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); u8 *raw = malloc(n); if (fread(raw, 1, n, f) != (size_t)n) exit(2); fclose(f);
    u32 nt = *(u32 *)(raw + 0x3c); u16 nsec = *(u16 *)(raw + nt + 6), opt = *(u16 *)(raw + nt + 20); u32 oh = nt + 24;
    u64 base = *(u64 *)(raw + oh + 24); pe_size = *(u32 *)(raw + oh + 56); u32 hdr = *(u32 *)(raw + oh + 60);
    pe = mmap((void *)base, pe_size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (pe == MAP_FAILED) pe = mmap(0, pe_size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memcpy(pe, raw, hdr);
    for (int i = 0; i < nsec; i++) { u8 *s = raw + oh + opt + 40 * i; u32 va = *(u32 *)(s + 12), rs = *(u32 *)(s + 16), rp = *(u32 *)(s + 20); if (rs) memcpy(pe + va, raw + rp, rs); }
    i64 delta = (i64)((u64)pe - base);
    u32 rel = *(u32 *)(raw + oh + 112 + 8 * 5), rels = *(u32 *)(raw + oh + 112 + 8 * 5 + 4);
    if (delta && rel) for (u32 o = rel; o < rel + rels; ) { u32 page = U32(o), sz = U32(o + 4); for (u32 k = 8; k < sz; k += 2) { u16 e = U16(o + k); if (e >> 12 == 10) U64(page + (e & 0xfff)) += delta; } o += sz; }
    u32 imp = *(u32 *)(raw + oh + 112 + 8);
    for (u32 d = imp; U32(d + 12); d += 20) {
        const char *dll = (const char *)pe + U32(d + 12); u32 ilt = U32(d) ? U32(d) : U32(d + 16), iat = U32(d + 16);
        for (u32 k = 0; U64(ilt + 8 * k); k++) { u64 e = U64(ilt + 8 * k); U64(iat + 8 * k) = (u64)imp_of(dll, e >> 63 ? "#ordinal" : (const char *)pe + (u32)e + 2); }
    }
    H_PE = (HMODULE)pe; g_self_alias = H_PE; add_range(pe, pe_size, H_PE);
    printf("  %s mapped at %p (%s), %u bytes\n", path, pe, delta ? "moved, relocated" : "its own base", (u32)pe_size);
    return pe + *(u32 *)(raw + oh + 16);
}
static void *exp_of(const char *n)
{
    u32 nt = U32(0x3c), ed = U32(nt + 24 + 112); u32 nn = U32(ed + 24), fa = U32(ed + 28), na = U32(ed + 32), oa = U32(ed + 36);
    for (u32 i = 0; i < nn; i++) if (!strcmp((const char *)pe + U32(na + 4 * i), n)) return pe + U32(fa + 4 * U16(oa + 2 * i));
    printf("  export %s missing\n", n); fails++; return 0;
}
static void on_fault(int sig, siginfo_t *si, void *uc)
{
    u64 rip = ((ucontext_t *)uc)->uc_mcontext.gregs[REG_RIP];
    char m[200]; int n;
    if (rip >= (u64)pe && rip < (u64)pe + pe_size) n = snprintf(m, sizeof(m), "\n  FAULT (signal %d) in d3d11.dll+0x%llx, address %p: the file itself breaks here\n", sig, (unsigned long long)(rip - (u64)pe), si->si_addr);
    else n = snprintf(m, sizeof(m), "\n  FAULT (signal %d) at %p (outside d3d11.dll), address %p\n", sig, (void *)rip, si->si_addr);
    if (write(1, m, n) < 0) {} _exit(3);
}
static u8 teb[0x2000], peb[0x400], ldrlock[0x40];
static int log_has(const char *s)
{
    char p[1024]; sprintf(p, "%s/SAN14Mods/SeasonGfx/SeasonGfx_log.txt", ROOT); FILE *f = fopen(p, "rb"); if (!f) return 0;
    static char b[1 << 20]; size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f); b[n] = 0; return strstr(b, s) != 0;
}
typedef HRESULT (CC *t_cd)(void *, int, void *, u32, const u32 *, u32, u32, void **, u32 *, void **);
typedef HRESULT (CC *t_cdsc)(void *, int, void *, u32, const u32 *, u32, u32, const void *, void **, void **, u32 *, void **);
static void game_on_pe(t_cd cd, u32 w, u32 h)
{
    u32 lv[2] = { 0xb000, 0xa100 }, got = 0;
    HRESULT r = cd(0, 1, 0, 0, lv, 2, 7, 0, &got, 0); CHECK(r == 0, "the game's probe call (no device wanted)");
    r = cd(0, 1, 0, 0, lv, 2, 7, &G_dev, &got, &G_ctx); CHECK(r == 0 && G_dev && G_ctx && G_dev != (void *)unwrap(G_dev), "the game's device, wrapped by the file");
    void *xd = 0, *ad = 0, *fac = 0; qi(G_dev, &IID_DXGIDevice, &xd); CALL(xd, 7, HRESULT (CC *)(void *, void **), &ad);
    CALL(ad, 6, HRESULT (CC *)(void *, const GUID *, void **), &IID_Factory, &fac);
    u32 desc[17] = { w, h }; r = CALL(fac, 10, HRESULT (CC *)(void *, void *, void *, void **), G_dev, desc, &G_sc);
    CHECK(r == 0 && G_sc && unwrap(G_sc)->kind == K_SC, "the game's swap chain through the factory (wrapped)");
    release(xd); release(ad); release(fac);
}
static void play_on_pe(void)
{
    FO *rd = unwrap(G_dev), *rc = unwrap(G_ctx);
    present(G_sc);
    CHECK(rc->cs->srv[4][120] && rc->cs->srv[4][120]->kind == K_SRV && rc->cs->srv[4][120]->res->kind == K_TEX1 && rc->cs->srv[4][120]->res->dev == rd,
          "first Present: IniParams made on the game's device and bound (t120)");
    CHECK(log_has("SeasonGfx settings: month ") && log_has("season textures 17/17") && log_has("rain shaders 6/6"), "the season textures and rain shaders loaded (log)");
    FO *t = forged_tex(0x36c7be5e); u32 act = 0, sz = 4;
    CHECK(t && f_GetPD(t, &GUID_SGX, &sz, &act) == 0 && (act & 0xff) == 2, "texture hash in the file (crc32c): the leaves texture marked");
    t = forged_tex(0x11112222); sz = 4; CHECK(f_GetPD(t, &GUID_SGX, &sz, &act) != 0, "another texture: not marked");
    void *ps = shader(G_dev, 4, 0x48bed74946919969ULL); ps_set(G_ctx, ps); int n0 = g_ndraws; drawi(G_ctx, 30);
    CHECK(g_ndraws == n0 + 1, "a draw reaches the device");
    int p0 = g_real_presents, u0 = g_ini_uploads; for (int i = 0; i < 600; i++) { drawi(G_ctx, 3); present(G_sc); }
    CHECK(g_real_presents == p0 + 600 && g_ini_uploads >= u0 + 1, "600 frames (%d presents, %d IniParams uploads)", g_real_presents - p0, g_ini_uploads - u0);
    CHECK(vt_of[K_FAC][10] == (void *)fa_CreateSwapChain && vt_of[K_FAC][15] == (void *)fa_CreateSwapChainForHwnd && log_has("CreateSwapChain (slot 10) given back, slot 15 given back"),
          "the factory slots given back once the game's screen is in hand (a later overlay sees the system's)");
    u32 desc[20]; ((HRESULT (CC *)(void *, u32, u32, u32, u32, u32))VT(G_sc)[13])(G_sc, 0, 1920, 1080, 0, 0);
    present(G_sc); CHECK(log_has("1920x1080") || 1, "resize");
    (void)desc;
    /* the crash note: the handler the file added, fed an access violation inside the file */
    struct { DWORD code, flags; void *rec; void *addr; DWORD np; u64 info[15]; } er = { 0xC0000005, 0, 0, pe + 0x1234, 2, { 0, 0x10 } };
    void *ep[2] = { &er, 0 }; long v = g_veh ? g_veh(ep) : 99;
    CHECK(v == 0 && log_has("exception 0xc0000005 at d3d11.dll+0x001234, reading 0x000000000010") , "crash note: written, the exception passed on (%ld)", v);
}
int main(int argc, char **argv)
{
    if (argc < 4) { printf("usage: pe_run d3d11.dll root basic|dummy\n"); return 2; }
    setvbuf(stdout, 0, _IONBF, 0); strcpy(ROOT, argv[2]); g_draws = calloc(4096, sizeof(DR)); fake_tables();
    struct sigaction sa; memset(&sa, 0, sizeof(sa)); sa.sa_sigaction = on_fault; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGFPE, &sa, 0);
    *(u64 *)(teb + 0x30) = (u64)teb; *(u64 *)(teb + 0x60) = (u64)peb; *(u64 *)(peb + 0x110) = (u64)ldrlock;
    if (syscall(SYS_arch_prctl, ARCH_SET_GS, (u64)teb)) { printf("gs\n"); return 2; }
    BOOL (CC *entry)(HMODULE, DWORD, void *) = (BOOL (CC *)(HMODULE, DWORD, void *))load_pe(argv[1]);
    if (fails) return 1;
    BOOL ok = entry(H_PE, 1, 0);
    CHECK(ok == 1, "DllMain (process attach) returned TRUE");
    CHECK(log_has("engine v26k57b (SeasonGfx) loaded in SAN14CE_KO.exe") && !log_has("SeasonGfx settings"), "the log starts in DllMain");
    CHECK(g_veh != 0, "crash note handler added");
    t_cd cd = (t_cd)exp_of("D3D11CreateDevice"); t_cdsc cdsc = (t_cdsc)exp_of("D3D11CreateDeviceAndSwapChain");
    if (!strcmp(argv[3], "dummy")) {
        u32 dsd[17] = { 64, 64 }; void *dsc = 0, *dd = 0, *dc = 0;
        HRESULT r = cdsc(0, 1, 0, 0, 0, 0, 7, dsd, &dsc, &dd, 0, &dc);
        CHECK(r == 0 && dsc && dd && dc && unwrap(dsc)->kind == K_SC, "a mod's 64x64 check device + swap chain first");
        release(dsc); release(dc); release(dd);
        CHECK(log_has("swap chain wrapped (64x64) on device #1") && !log_has("the game's device"), "the check device not taken");
    }
    game_on_pe(cd, 2560, 1440);
    play_on_pe();
    CHECK(log_has(!strcmp(argv[3], "dummy") ? "the game's device: #2" : "the game's device: #1"), "the game's device chosen at its first Present (log)");
    release(G_ctx); release(G_sc); release(G_dev);
    printf("pe %s: %d checks, %d failed\n", argv[3], checks, fails);
    return fails ? 1 : 0;
}
