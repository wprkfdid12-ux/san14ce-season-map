/* SeasonGfx - the season map's own graphics engine (replaces 3DMigoto 1.3.16 for the season patch only).
   Loaded as the game folder's d3d11.dll. It does exactly what the season patch's d3dx.ini asked 3DMigoto to do, and nothing else:
     - shader replacement by the 3DMigoto shader hash (FNV-1, offset 0) from the precompiled ShaderFixes\*.bin
     - per-draw binds for the shaders the ini named (terrain, trees, light pass + rain, water, map objects, territory)
     - texture overrides by the 3DMigoto texture hash (CRC32C, legacy v1.2 data length + description)
     - the IniParams list (t120, 7,460 float4) with the same numbers at the same places, written by the rules DLL
     - the [Present] numbers (frame counter, month, ten-day, time, the direct-link echo)
   What is gone: key polling, LoadLibrary / CreateDXGIFactory hooks, nvapi, hunting, frame analysis, ini parsing.
   The game holds wrapped device / context / swap chain objects of the same kinds 3DMigoto handed out, so the mods that hook
   those (map expansion: table copies; AI mod and integrated-patch minimap: Present slots) see what they saw before.
   The real device comes from SeasonSync.dll (which chains the 2D mod's d3d11_chain.dll) exactly as 3DMigoto's proxy_d3d11. */

typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
typedef signed int i32; typedef signed long long i64; typedef signed int HRESULT;   /* 32 bits on Windows and in the host test */ typedef u32 UINT; typedef int BOOL;
typedef void *HANDLE; typedef void *HMODULE; typedef u32 DWORD;             /* 32 bits on Windows (unsigned long there); u32 so the host test and pe_run match it */ typedef u64 SIZE_T;
#ifdef _WIN32
#define CC
#define IMP __declspec(dllimport)
#define EXPORT __declspec(dllexport)
#else
#define CC __attribute__((ms_abi))
#define IMP extern
#define EXPORT
#endif
#define WINAPI CC
typedef struct { u32 a; u16 b, c; u8 d[8]; } GUID;

/* ---- platform (kernel32 / user32) ---- */
IMP HMODULE WINAPI LoadLibraryW(const u16 *);
IMP void *WINAPI GetProcAddress(HMODULE, const char *);
IMP HMODULE WINAPI GetModuleHandleW(const u16 *);
IMP DWORD WINAPI GetModuleFileNameW(HMODULE, u16 *, DWORD);
IMP UINT WINAPI GetSystemDirectoryW(u16 *, UINT);
IMP BOOL WINAPI VirtualProtect(void *, SIZE_T, DWORD, DWORD *);
IMP void *WINAPI VirtualAlloc(void *, SIZE_T, DWORD, DWORD);
IMP HANDLE WINAPI CreateFileW(const u16 *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
IMP BOOL WINAPI ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
IMP BOOL WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
IMP BOOL WINAPI CloseHandle(HANDLE);
IMP DWORD WINAPI GetFileSize(HANDLE, DWORD *);
IMP UINT WINAPI GetPrivateProfileIntW(const u16 *, const u16 *, int, const u16 *);
IMP BOOL WINAPI WritePrivateProfileStringW(const u16 *, const u16 *, const u16 *, const u16 *);
IMP BOOL WINAPI QueryPerformanceCounter(i64 *);
IMP BOOL WINAPI QueryPerformanceFrequency(i64 *);
IMP DWORD WINAPI GetTickCount(void);
IMP DWORD WINAPI GetCurrentThreadId(void);
IMP HANDLE WINAPI CreateThread(void *, SIZE_T, DWORD (WINAPI *)(void *), void *, DWORD, DWORD *);
IMP void WINAPI Sleep(DWORD);
IMP BOOL WINAPI CreateDirectoryW(const u16 *, void *);
IMP BOOL WINAPI GetModuleHandleExW(DWORD, const void *, HMODULE *);
IMP int WINAPI MessageBoxW(void *, const u16 *, const u16 *, u32);
IMP short WINAPI GetAsyncKeyState(int);
IMP void *WINAPI GetForegroundWindow(void);
IMP DWORD WINAPI GetWindowThreadProcessId(void *, DWORD *);
IMP DWORD WINAPI GetCurrentProcessId(void);
IMP void WINAPI GetLocalTime(u16 *);
IMP BOOL WINAPI MoveFileExW(const u16 *, const u16 *, DWORD);
IMP void *WINAPI AddVectoredExceptionHandler(u32, long (WINAPI *)(void *));

/* ---- small helpers ---- */
#define VT(o) (*(void ***)(o))
static void mset(void *d, int c, u64 n) { u8 *p = (u8 *)d; while (n--) *p++ = (u8)c; }
static void mcpy(void *d, const void *s, u64 n) { u8 *p = (u8 *)d; const u8 *q = (const u8 *)s; while (n--) *p++ = *q++; }
static int meq(const void *a, const void *b, u64 n) { const u8 *p = (const u8 *)a, *q = (const u8 *)b; while (n--) if (*p++ != *q++) return 0; return 1; }
#ifdef _WIN32
void *memset(void *d, int c, SIZE_T n) { mset(d, c, n); return d; }
void *memcpy(void *d, const void *s, SIZE_T n) { mcpy(d, s, n); return d; }
int _fltused = 0;
#endif
static int wlen(const u16 *s) { int n = 0; while (s[n]) n++; return n; }
static void wcpy(u16 *d, const u16 *s) { while ((*d++ = *s++)) {} }
static void wcat(u16 *d, const u16 *s) { while (*d) d++; wcpy(d, s); }
static void wcatA(u16 *d, const char *s) { while (*d) d++; while (*s) *d++ = (u8)*s++; *d = 0; }
static char *pstr(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *pint(char *p, i64 v) { char t[24]; int n = 0; if (v < 0) { *p++ = '-'; v = -v; } do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) *p++ = t[--n]; return p; }
static char *phex(char *p, u64 v, int digits) { static const char h[] = "0123456789abcdef"; for (int i = digits - 1; i >= 0; i--) *p++ = h[(v >> (i * 4)) & 15]; return p; }
static int heq(const GUID *a, const GUID *b) { return meq(a, b, 16); }

static u16 g_game[600];                 /* game folder, ends with '\' */
static u16 g_logpath[700], g_inipath[700], g_statepath[700];
static HMODULE g_self;
static volatile long g_loglock;
static int g_loglines;
static void lograw2(const char *s, int n, int try_only)
{
    if (!g_logpath[0] || g_loglines > 4000) return;
    if (try_only) { if (__sync_lock_test_and_set(&g_loglock, 1)) return; }     /* the crash note: never wait (the fault may be inside a log write) */
    else while (__sync_lock_test_and_set(&g_loglock, 1)) Sleep(0);
    HANDLE h = CreateFileW(g_logpath, 4 /* FILE_APPEND_DATA */, 1, 0, 4 /* OPEN_ALWAYS */, 0x80, 0);
    if (h != (HANDLE)(i64)-1) { u16 t[8]; char b[16], *p = b; GetLocalTime(t);
        *p++ = '['; p = pint(p, t[4] / 10); p = pint(p, t[4] % 10); *p++ = ':'; p = pint(p, t[5] / 10); p = pint(p, t[5] % 10); *p++ = ':';
        p = pint(p, t[6] / 10); p = pint(p, t[6] % 10); *p++ = ']'; *p++ = ' ';
        DWORD w; WriteFile(h, b, (DWORD)(p - b), &w, 0); WriteFile(h, s, (DWORD)n, &w, 0); WriteFile(h, "\r\n", 2, &w, 0); CloseHandle(h); g_loglines++; }
    __sync_lock_release(&g_loglock);
}
static void lograw(const char *s, int n) { lograw2(s, n, 0); }
static void logs(const char *s) { int n = 0; while (s[n]) n++; lograw(s, n); }
static char *pbase(char *q, const u16 *path)       /* the file name of a path, as ASCII ('?' for others) */
{
    int n = 0, s0 = 0; while (path[n]) { if (path[n] == '\\' || path[n] == '/') s0 = n + 1; n++; }
    for (int i = s0; i < n && i < s0 + 120; i++) *q++ = path[i] < 128 ? (char)path[i] : '?';
    return q;
}
static char *pmod(char *q, const void *a)          /* module+offset of an address (who called, where it broke) */
{
    HMODULE h = 0; u16 nm[300];
    if (a && GetModuleHandleExW(6 /* FROM_ADDRESS | UNCHANGED_REFCOUNT */, a, &h) && h) {
        DWORD n = GetModuleFileNameW(h, nm, 290); nm[n < 290 ? n : 289] = 0;
        q = n ? pbase(q, nm) : pstr(q, "?"); q = pstr(q, "+0x"); q = phex(q, (u64)((const u8 *)a - (const u8 *)h), 6);
    } else { q = pstr(q, "0x"); q = phex(q, (u64)a, 12); }
    return q;
}
static int under_loader_lock(void)      /* is this thread inside a DLL's start (the loader lock held)? only said in the log */
{
#if defined(_WIN32) && defined(__x86_64__)
    u8 *peb; __asm__ volatile("movq %%gs:0x60, %0" : "=r"(peb));
    u8 *cs = peb ? *(u8 **)(peb + 0x110) : 0; if (!cs) return 0;
    return *(u64 *)(cs + 0x10) == (u64)GetCurrentThreadId();
#else
    return 0;
#endif
}
/* the crash note: the first faults of the process (any module) are written with their place, before anything else can stop the game */
typedef struct { DWORD code, flags; void *rec; void *addr; DWORD np; u64 info[15]; } EXREC;
static volatile long g_veh_n;
static int loader_lock_elsewhere(void)  /* another thread is loading a DLL: asking for module names would wait on it */
{
#if defined(_WIN32) && defined(__x86_64__)
    u8 *peb; __asm__ volatile("movq %%gs:0x60, %0" : "=r"(peb));
    u8 *cs = peb ? *(u8 **)(peb + 0x110) : 0; if (!cs) return 0;
    u64 o = *(volatile u64 *)(cs + 0x10); return o && o != (u64)GetCurrentThreadId();
#else
    return 0;
#endif
}
static long WINAPI sgx_veh(void *ep)
{
    EXREC *r = *(EXREC **)ep; DWORD c = r->code;
    if (c != 0xC0000005 && c != 0xC000001D && c != 0xC0000096 && c != 0xC0000094 && c != 0xC0000409 && c != 0xC0000374) return 0;
    if (__sync_fetch_and_add(&g_veh_n, 1) >= 12) return 0;
    char m[300], *q = pstr(m, "exception 0x"); q = phex(q, c, 8); q = pstr(q, " at "); if (loader_lock_elsewhere()) { q = pstr(q, "0x"); q = phex(q, (u64)r->addr, 12); } else q = pmod(q, r->addr);
    if (c == 0xC0000005 && r->np >= 2) { q = pstr(q, r->info[0] == 1 ? ", writing 0x" : r->info[0] == 8 ? ", running 0x" : ", reading 0x"); q = phex(q, r->info[1], 12); }
    q = pstr(q, " (first chance: the game or a mod may still handle it)"); *q = 0;
    int n = 0; while (m[n]) n++; lograw2(m, n, 1);
    return 0;                           /* EXCEPTION_CONTINUE_SEARCH: nothing is changed */
}

static void *g_heap_cur; static u64 g_heap_left; static volatile long g_heaplock;
static void *alloc(u64 n)                /* never freed: wrappers, loaded shader files, tables */
{
    n = (n + 15) & ~15ULL;
    while (__sync_lock_test_and_set(&g_heaplock, 1)) Sleep(0);
    if (n > g_heap_left) { u64 want = n > (1ULL << 22) ? n : (1ULL << 22); g_heap_cur = VirtualAlloc(0, want, 0x3000, 4); g_heap_left = g_heap_cur ? want : 0; }
    void *p = 0; if (n <= g_heap_left) { p = g_heap_cur; g_heap_cur = (u8 *)g_heap_cur + n; g_heap_left -= n; }
    __sync_lock_release(&g_heaplock);
    return p;
}
static u8 *readfile(const u16 *path, u32 *len)
{
    HANDLE h = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0); if (h == (HANDLE)(i64)-1) return 0;
    DWORD n = GetFileSize(h, 0), r = 0; u8 *b = 0;
    if (n && n != 0xffffffff && (b = (u8 *)alloc(n + 16)) && ReadFile(h, b, n, &r, 0) && r == n) *len = n; else b = 0;
    CloseHandle(h); return b;
}

/* ---- hashes (as 3DMigoto computes them) ---- */
static u64 fnv64(const u8 *p, u64 n) { u64 h = 0; while (n--) { h *= 0x100000001b3ULL; h ^= *p++; } return h; }   /* util.h fnv_64_buf */
static u32 crc_tab[256]; static int crc_hw;
static void crc_init(void)
{
    for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0x82F63B78u : c >> 1; crc_tab[i] = c; }
#if defined(__x86_64__)
    u32 a, b, c, d; __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0)); crc_hw = (c >> 20) & 1;
#endif
}
#if defined(__x86_64__)
__attribute__((target("sse4.2"))) static u32 crc_hw_run(u32 c, const u8 *p, u64 n)
{
    u64 x = c; while (n >= 8) { u64 v; mcpy(&v, p, 8); x = __builtin_ia32_crc32di(x, v); p += 8; n -= 8; }
    c = (u32)x; while (n--) c = __builtin_ia32_crc32qi(c, *p++); return c;
}
#endif
static u32 crc32c(u32 seed, const void *buf, u64 n)   /* crc32c_append: chainable, inverted in and out */
{
    u32 c = seed ^ 0xffffffffu; const u8 *p = (const u8 *)buf;
#if defined(__x86_64__)
    if (crc_hw) return crc_hw_run(c, p, n) ^ 0xffffffffu;
#endif
    while (n--) c = crc_tab[(c ^ *p++) & 0xff] ^ (c >> 8);
    return c ^ 0xffffffffu;
}

/* ---- D3D11 / DXGI structures used here ---- */
typedef struct { u32 Width, Height, MipLevels, ArraySize, Format, SCount, SQuality, Usage, BindFlags, CPUAccessFlags, MiscFlags; } TEX2D_DESC;
typedef struct { u32 Width, MipLevels, ArraySize, Format, Usage, BindFlags, CPUAccessFlags, MiscFlags; } TEX1D_DESC;
typedef struct { const void *pSysMem; u32 SysMemPitch, SysMemSlicePitch; } SUBRES;
typedef struct { u32 Format, ViewDimension; u32 u[4]; } SRV_DESC;
typedef struct { u32 Format, ViewDimension; u32 u[3]; } UAV_DESC;
typedef struct { u32 Format, ViewDimension; u32 u[3]; } RTV_DESC;
typedef struct { void *pData; u32 RowPitch, DepthPitch; } MAPPED;
typedef struct { BOOL BlendEnable; u32 SrcBlend, DestBlend, BlendOp, SrcBlendAlpha, DestBlendAlpha, BlendOpAlpha; u8 WriteMask, pad[3]; } RTBLEND;
typedef struct { BOOL AlphaToCoverageEnable, IndependentBlendEnable; RTBLEND rt[8]; } BLEND_DESC;
typedef struct { u32 FailOp, DepthFailOp, PassOp, Func; } STENCILOP;
typedef struct { BOOL DepthEnable; u32 DepthWriteMask, DepthFunc; BOOL StencilEnable; u8 ReadMask, WriteMask, pad[2]; STENCILOP front, back; } DS_DESC;
typedef struct { u32 FillMode, CullMode; BOOL FrontCCW; i32 DepthBias; float DepthBiasClamp, SlopeScaledDepthBias; BOOL DepthClip, Scissor, Multisample, AALine; } RS_DESC;
typedef struct { float x, y, w, h, mn, mx; } VIEWPORT;

static const GUID IID_IUnknown = { 0x00000000, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID IID_Dev[6] = {
    { 0xdb6f6ddb, 0xac77, 0x4e88, { 0x82, 0x53, 0x81, 0x9d, 0xf9, 0xbb, 0xf1, 0x40 } }, { 0xa04bfb29, 0x08ef, 0x43d6, { 0xa4, 0x9c, 0xa9, 0xbd, 0xbd, 0xcb, 0xe6, 0x86 } },
    { 0x9d06dffa, 0xd1e5, 0x4d07, { 0x83, 0xa8, 0x1b, 0xb1, 0x23, 0xf2, 0xf8, 0x41 } }, { 0xa05c8c37, 0xd2c6, 0x4732, { 0xb3, 0xa0, 0x9c, 0xe0, 0xb0, 0xdc, 0x9a, 0xe6 } },
    { 0x8992ab71, 0x02e6, 0x4b8d, { 0xba, 0x48, 0xb0, 0x56, 0xdc, 0xda, 0x42, 0xc4 } }, { 0x8ffde202, 0xa0e7, 0x45df, { 0x9e, 0x01, 0xe8, 0x37, 0x80, 0x1b, 0x5e, 0xa0 } } };
static const GUID IID_Ctx[5] = {
    { 0xc0bfa96c, 0xe089, 0x44fb, { 0x8e, 0xaf, 0x26, 0xf8, 0x79, 0x61, 0x90, 0xda } }, { 0xbb2c6faa, 0xb5fb, 0x4082, { 0x8e, 0x6b, 0x38, 0x8b, 0x8c, 0xfa, 0x90, 0xe1 } },
    { 0x420d5b32, 0xb90c, 0x4da4, { 0xbe, 0xf0, 0x35, 0x9f, 0x6a, 0x24, 0xa8, 0x3a } }, { 0xb4e3c01d, 0xe79e, 0x4637, { 0x91, 0xb2, 0x51, 0x0e, 0x9f, 0x4c, 0x9b, 0x8f } },
    { 0x917600da, 0xf58c, 0x4c33, { 0x98, 0xd8, 0x3e, 0x15, 0xb3, 0x90, 0xfa, 0x24 } } };
static const GUID IID_DevChild = { 0x1841e5c8, 0x16b0, 0x489b, { 0xbc, 0xc8, 0x44, 0xcf, 0xb0, 0xd5, 0xde, 0xae } };
static const GUID IID_Sc[7] = {
    { 0xaec22fb8, 0x76f3, 0x4639, { 0x9b, 0xe0, 0x28, 0xeb, 0x43, 0xa6, 0x7a, 0x2e } },   /* IDXGIObject */
    { 0x3d3e0379, 0xf9de, 0x4d58, { 0xbb, 0x6c, 0x18, 0xd6, 0x29, 0x92, 0xf1, 0xa6 } },   /* IDXGIDeviceSubObject */
    { 0x310d36a0, 0xd2e7, 0x4c0a, { 0xaa, 0x04, 0x6a, 0x9d, 0x23, 0xb8, 0x88, 0x6a } }, { 0x790a45f7, 0x0d42, 0x4876, { 0x98, 0x3a, 0x0a, 0x55, 0xcf, 0xe6, 0xf4, 0xaa } },
    { 0xa8be2ac4, 0x199f, 0x4946, { 0xb3, 0x31, 0x79, 0x59, 0x9f, 0xb9, 0x8d, 0xe7 } }, { 0x94d99bdb, 0xf1f8, 0x4ab0, { 0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1 } },
    { 0x3d585d5a, 0xbd4a, 0x489e, { 0xb1, 0xf4, 0x3d, 0xbc, 0xb6, 0x45, 0x2f, 0xfb } } };
static const GUID IID_DXGIDevice = { 0x54ec77fa, 0x1377, 0x44e6, { 0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c } };
static const GUID IID_Adapter = { 0x2411e7e1, 0x12ac, 0x4ccf, { 0xbd, 0x14, 0x97, 0x98, 0xe8, 0x53, 0x4d, 0xc0 } };
static const GUID IID_Factory = { 0x7b7166ec, 0x21c7, 0x44ae, { 0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69 } };
static const GUID IID_Factory1 = { 0x770aae78, 0xf26f, 0x4dba, { 0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87 } };
static const GUID IID_Factory2 = { 0x50c83a1c, 0xe072, 0x4c48, { 0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0 } };
static const GUID IID_Tex2D = { 0x6f15aaf2, 0xd208, 0x4e89, { 0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c } };
static const GUID GUID_SGX = { 0x53475846, 0x7841, 0x4e3b, { 0x9a, 0x51, 0x47, 0x46, 0x58, 0x30, 0x31, 0x37 } };   /* our private data tag */

/* ---- COM call helpers ---- */
typedef HRESULT (CC *f_qi)(void *, const GUID *, void **); typedef u32 (CC *f_ref)(void *);
static HRESULT qi(void *o, const GUID *g, void **out) { return ((f_qi)VT(o)[0])(o, g, out); }
static u32 addref(void *o) { return ((f_ref)VT(o)[1])(o); }
static u32 release(void *o) { return o ? ((f_ref)VT(o)[2])(o) : 0; }
static HRESULT getpriv(void *o, const GUID *g, u32 *size, void *data) { return ((HRESULT (CC *)(void *, const GUID *, u32 *, void *))VT(o)[4])(o, g, size, data); }
static HRESULT setpriv(void *o, const GUID *g, u32 size, const void *data) { return ((HRESULT (CC *)(void *, const GUID *, u32, const void *))VT(o)[5])(o, g, size, data); }

/* real context calls (rc = the context SeasonSync / 2D handed us) */
#define C_PSSetSRV(rc, s, n, v)   ((void (CC *)(void *, u32, u32, void *const *))VT(rc)[8])(rc, s, n, v)
#define C_PSSetShader(rc, s, c, n) ((void (CC *)(void *, void *, void *const *, u32))VT(rc)[9])(rc, s, c, n)
#define C_VSSetShader(rc, s, c, n) ((void (CC *)(void *, void *, void *const *, u32))VT(rc)[11])(rc, s, c, n)
#define C_Draw(rc, a, b)          ((void (CC *)(void *, u32, u32))VT(rc)[13])(rc, a, b)
#define C_Map(rc, r, s, t, f, m)  ((HRESULT (CC *)(void *, void *, u32, u32, u32, MAPPED *))VT(rc)[14])(rc, r, s, t, f, m)
#define C_Unmap(rc, r, s)         ((void (CC *)(void *, void *, u32))VT(rc)[15])(rc, r, s)
#define C_PSSetCB(rc, s, n, b)    ((void (CC *)(void *, u32, u32, void *const *))VT(rc)[16])(rc, s, n, b)
#define C_IASetTopo(rc, t)        ((void (CC *)(void *, u32))VT(rc)[24])(rc, t)
#define C_VSSetSRV(rc, s, n, v)   ((void (CC *)(void *, u32, u32, void *const *))VT(rc)[25])(rc, s, n, v)
#define C_OMSetRTUAV(rc, nr, r, d, us, nu, u, c) ((void (CC *)(void *, u32, void *const *, void *, u32, u32, void *const *, const u32 *))VT(rc)[34])(rc, nr, r, d, us, nu, u, c)
#define C_OMSetBlend(rc, b, f, m) ((void (CC *)(void *, void *, const float *, u32))VT(rc)[35])(rc, b, f, m)
#define C_OMSetDS(rc, d, r)       ((void (CC *)(void *, void *, u32))VT(rc)[36])(rc, d, r)
#define C_RSSetState(rc, s)       ((void (CC *)(void *, void *))VT(rc)[43])(rc, s)
#define C_RSSetVP(rc, n, v)       ((void (CC *)(void *, u32, const VIEWPORT *))VT(rc)[44])(rc, n, v)
#define C_CopyRes(rc, d, s)       ((void (CC *)(void *, void *, void *))VT(rc)[47])(rc, d, s)
#define C_VSGetCB(rc, s, n, b)    ((void (CC *)(void *, u32, u32, void **))VT(rc)[72])(rc, s, n, b)
#define C_PSGetSRV(rc, s, n, v)   ((void (CC *)(void *, u32, u32, void **))VT(rc)[73])(rc, s, n, v)
#define C_PSGetShader(rc, s, c, n) ((void (CC *)(void *, void **, void **, u32 *))VT(rc)[74])(rc, s, c, n)
#define C_VSGetShader(rc, s, c, n) ((void (CC *)(void *, void **, void **, u32 *))VT(rc)[76])(rc, s, c, n)
#define C_IAGetTopo(rc, t)        ((void (CC *)(void *, u32 *))VT(rc)[83])(rc, t)
#define C_VSGetSRV(rc, s, n, v)   ((void (CC *)(void *, u32, u32, void **))VT(rc)[84])(rc, s, n, v)
#define C_OMGetRT(rc, n, r, d)    ((void (CC *)(void *, u32, void **, void **))VT(rc)[89])(rc, n, r, d)
#define C_OMGetRTUAV(rc, nr, r, d, us, nu, u) ((void (CC *)(void *, u32, void **, void **, u32, u32, void **))VT(rc)[90])(rc, nr, r, d, us, nu, u)
#define C_OMGetBlend(rc, b, f, m) ((void (CC *)(void *, void **, float *, u32 *))VT(rc)[91])(rc, b, f, m)
#define C_OMGetDS(rc, d, r)       ((void (CC *)(void *, void **, u32 *))VT(rc)[92])(rc, d, r)
#define C_RSGetState(rc, s)       ((void (CC *)(void *, void **))VT(rc)[94])(rc, s)
#define C_RSGetVP(rc, n, v)       ((void (CC *)(void *, u32 *, VIEWPORT *))VT(rc)[95])(rc, n, v)
#define C_GetType(rc)             ((u32 (CC *)(void *))VT(rc)[112])(rc)
/* real device calls */
#define D_CreateTex1D(d, ds, i, o) ((HRESULT (CC *)(void *, const TEX1D_DESC *, const SUBRES *, void **))VT(d)[4])(d, ds, i, o)
#define D_CreateTex2D(d, ds, i, o) ((HRESULT (CC *)(void *, const TEX2D_DESC *, const SUBRES *, void **))VT(d)[5])(d, ds, i, o)
#define D_CreateSRV(d, r, ds, o)  ((HRESULT (CC *)(void *, void *, const SRV_DESC *, void **))VT(d)[7])(d, r, ds, o)
#define D_CreateUAV(d, r, ds, o)  ((HRESULT (CC *)(void *, void *, const UAV_DESC *, void **))VT(d)[8])(d, r, ds, o)
#define D_CreateVS(d, c, n, l, o) ((HRESULT (CC *)(void *, const void *, SIZE_T, void *, void **))VT(d)[12])(d, c, n, l, o)
#define D_CreatePS(d, c, n, l, o) ((HRESULT (CC *)(void *, const void *, SIZE_T, void *, void **))VT(d)[15])(d, c, n, l, o)
#define D_CreateBlend(d, ds, o)   ((HRESULT (CC *)(void *, const BLEND_DESC *, void **))VT(d)[20])(d, ds, o)
#define D_CreateDS(d, ds, o)      ((HRESULT (CC *)(void *, const DS_DESC *, void **))VT(d)[21])(d, ds, o)
#define D_CreateRS(d, ds, o)      ((HRESULT (CC *)(void *, const RS_DESC *, void **))VT(d)[22])(d, ds, o)
#define T_GetDesc(t, ds)          ((void (CC *)(void *, TEX2D_DESC *))VT(t)[10])(t, ds)
#define V_GetResource(v, r)       ((void (CC *)(void *, void **))VT(v)[7])(v, r)
#define V_GetDesc(v, ds)          ((void (CC *)(void *, void *))VT(v)[8])(v, ds)

/* ---- settings and state ---- */
static int g_quality;                   /* 0 normal, 1 low-spec (SeasonGfx.ini [Gfx] Quality) */
static int g_measure;                   /* 1 = time our own work (off by default) */
static int g_enabled = 1;               /* 0 = pass everything through (season pictures off, game as vanilla) */
static i64 g_qpf, g_qpc0; static DWORD g_tick0;

#define NPARAM 7460
static float g_params[NPARAM * 4];      /* the IniParams list: index i = x,y,z,w at [i*4 .. i*4+3] */
#define PX(i) g_params[(i) * 4 + 0]
#define PY(i) g_params[(i) * 4 + 1]
#define PZ(i) g_params[(i) * 4 + 2]
#define PW(i) g_params[(i) * 4 + 3]
static volatile int g_month, g_xun = 1; static int g_state_month = -1, g_state_xun = -1;
static u32 g_frame;                     /* our own frame number ($wbind compares against it) */

/* roles: what the ini did for a shader hash */
enum { R_NONE, R_TNEAR, R_TFAR, R_TREE, R_TREESH, R_LIT, R_LITB, R_WATER, R_MAPOBJ, R_TERR, R_COUNT };
static const struct { u64 hash; int role; } ROLE_TAB[] = {
    { 0xd3e1f71e809bac74ULL, R_TNEAR }, { 0x9addb6cb884c7a7cULL, R_TFAR },
    { 0xbf4150d0b82682ceULL, R_TREE }, { 0x0695ce34a0328a63ULL, R_TREE },
    { 0x53cdc12b407e93ebULL, R_TREESH }, { 0x5f5e5453f15a67adULL, R_TREESH },
    { 0x70b6fa39daa0880eULL, R_LIT }, { 0x6642ae48461b1425ULL, R_LITB },
    { 0x425be6c323067e73ULL, R_WATER }, { 0x21b20d4947ce454fULL, R_MAPOBJ }, { 0x48bed74946919969ULL, R_TERR } };
/* replacements: ShaderFixes\<hash>-ps_replace.bin / -vs_replace.bin (low-spec: <hash>-ps_replace_low.bin when present) */
static const struct { u64 hash; char vs; char low; } REPL_TAB[] = {
    { 0xd3e1f71e809bac74ULL, 0, 1 }, { 0x9addb6cb884c7a7cULL, 0, 1 }, { 0x425be6c323067e73ULL, 0, 0 }, { 0x48bed74946919969ULL, 0, 0 },
    { 0x8f8964766ab0977eULL, 0, 0 }, { 0xd28d1d5e4d8d3a3cULL, 0, 0 }, { 0xc9a4e0386624d4d2ULL, 1, 0 }, { 0xfbe6dbf68635f4f4ULL, 1, 0 } };
#define NREPL ((int)(sizeof(REPL_TAB) / sizeof(REPL_TAB[0])))
static u8 *g_repl_code[NREPL], *g_repl_lowc[NREPL]; static u32 g_repl_len[NREPL], g_repl_lowlen[NREPL]; static int g_repl_low[NREPL];   /* g_repl_low: the low-spec code was made */
/* texture overrides (3DMigoto texture hashes): 1 = handling=skip, 2 = ps-cb13 = vs-cb0 */
static const struct { u32 hash; u32 act; } TEXO_TAB[] = {
    { 0xd8c55069u, 1 }, { 0xe8303f10u, 1 }, { 0xa864a71eu, 1 }, { 0xa59297a9u, 1 }, { 0x3db9300du, 1 }, { 0x4d6d9f08u, 1 },
    { 0x36c7be5eu, 2 }, { 0x64df0eaau, 2 }, { 0xb07040ccu, 2 }, { 0xcfa2c1f5u, 2 }, { 0xd1543686u, 2 }, { 0xfe4a1df9u, 2 }, { 0x5fccf98bu, 2 } };
#define NTEXO ((int)(sizeof(TEXO_TAB) / sizeof(TEXO_TAB[0])))

/* counters for the self-check log */
static volatile long n_repl[NREPL], n_role_obj[R_COUNT], n_texo[NTEXO], n_draw_role[R_COUNT], n_skip, n_rain, n_drops, n_sc_wrap, n_dev_wrap, n_ctx_wrap;

/* tracked shader objects: we keep a reference, so a pointer is never reused while it is in this table */
#define NTRK 1024
static void *trk_obj[NTRK]; static u8 trk_role[NTRK]; static volatile long trk_n, trk_lock;
static void trk_add(void *o, int role)
{
    while (__sync_lock_test_and_set(&trk_lock, 1)) Sleep(0);
    if (trk_n < NTRK) { addref(o); trk_obj[trk_n] = o; trk_role[trk_n] = (u8)role; __sync_synchronize(); trk_n++; }
    __sync_lock_release(&trk_lock);
}
static int trk_role_of(void *o)
{
    if (!o) return 0;
    long n = trk_n; for (long i = 0; i < n; i++) if (trk_obj[i] == o) return trk_role[i];
    return 0;
}

/* ---- wrappers ---- */
extern void *sgx_pass_tab[160];
typedef struct Dev Dev; typedef struct Ctx Ctx; typedef struct Sc Sc;
struct Dev { void **vt; void *real; Ctx *imm; void *unk; int n; };             /* real = the ID3D11Device1 interface (as 3DMigoto); n = number in the log */
struct Ctx { void **vt; void *real; Dev *dev; int imm;                            /* real = the ID3D11DeviceContext1 interface */
             int role[5]; int any; };   /* role of the bound VS, HS, DS, GS, PS (0 = nothing to do); any = one of them is set */
struct Sc  { void **vt; void *real; Dev *dev; int one; };                        /* real = the IDXGISwapChain1 interface */
static void *dev_vt[96], *ctx_vt[176], *sc_vt[72];   /* writable: other mods may patch a slot or copy the table */
static Dev *g_dev; static Ctx *g_imm; static Sc *g_sc;   /* g_dev = the game's device: the one whose swap chain presents (chosen at its first Present) */
#define CMAIN(c) (g_dev && (c)->dev == g_dev)
static Dev *g_devs[32]; static int g_ndev; static volatile long g_devlock;

/* ---- our resources ---- */
static void *g_ini_tex, *g_ini_srv;     /* IniParams: Texture1D R32G32B32A32_FLOAT, dynamic */
static void *g_res[20];                 /* the season textures (SRVs) by slot 100 + i */
static void *g_land_ref;                /* ResourceSAN14LandHeight = reference vs-t8 (SRV, one reference held) */
static void *g_cache_tex, *g_cache_uav; static u32 g_cache_w, g_cache_h;
static void *g_scene_tex, *g_scene_srv; static TEX2D_DESC g_scene_desc; static u32 g_scene_fmt;
static void *g_bs_rain, *g_ds_rain, *g_ds_drops, *g_rs_rain;
static void *g_ps_rain[2], *g_vs_drops[2], *g_ps_drops[2]; static u32 g_drops_count = 248832;
static u32 g_res_w, g_res_h;            /* swap chain size (get_resolution_from = swap_chain) */
static int g_ready;                     /* resources made */
static int g_ini_dirty;                 /* a mid-frame number changed: upload before the next draw that reads it */

static void ini_upload(void *rc)
{
    if (!g_ini_tex) return;
    MAPPED m; if (C_Map(rc, g_ini_tex, 0, 4 /* WRITE_DISCARD */, 0, &m) >= 0) { mcpy(m.pData, g_params, sizeof(g_params)); C_Unmap(rc, g_ini_tex, 0); }
    g_ini_dirty = 0;
}

/* ---- DDS loading (DirectXTK CreateDDSTextureFromFile, the formats our files use) ---- */
static u32 dds_bpp(u32 f) { switch (f) { case 2: return 128; case 10: return 64; case 28: case 29: case 87: case 88: case 91: return 32; case 71: case 72: return 4; default: return 0; } }
static void *load_dds(void *rd, const char *name)
{
    u16 p[700]; p[0] = 0; wcat(p, g_game); wcatA(p, "ShaderFixes\\"); wcatA(p, name);
    u32 len = 0; u8 *b = readfile(p, &len); if (!b || len < 128 || !meq(b, "DDS ", 4)) { char m[160], *q = pstr(m, "DDS missing or bad: "); q = pstr(q, name); *q = 0; logs(m); return 0; }
    u32 *h = (u32 *)(b + 4); u32 H = h[2], W = h[3], mips = h[6] ? h[6] : 1, pfflags = h[19], fourcc = h[20], bits = h[21];
    u32 fmt = 0, arr = 1, off = 128;
    if ((pfflags & 4) && fourcc == 0x30315844u /* DX10 */) { u32 *x = (u32 *)(b + 128); fmt = x[0]; arr = x[3] ? x[3] : 1; off = 148; }
    else if ((pfflags & 4) && fourcc == 0x31545844u /* DXT1 */) fmt = 71;
    else if ((pfflags & 0x40) && bits == 32 && h[22] == 0xff && h[23] == 0xff00 && h[24] == 0xff0000 && h[25] == 0xff000000u) fmt = 28;   /* R8G8B8A8_UNORM (DirectXTK) */
    else if ((pfflags & 0x40) && bits == 32 && h[22] == 0xff0000 && h[23] == 0xff00 && h[24] == 0xff && h[25] == 0xff000000u) fmt = 87;   /* B8G8R8A8_UNORM */
    u32 bpp = dds_bpp(fmt); if (!bpp) { char m[160], *q = pstr(m, "DDS format not handled: "); q = pstr(q, name); *q = 0; logs(m); return 0; }
    SUBRES *sr = (SUBRES *)alloc(sizeof(SUBRES) * mips * arr); u8 *d = b + off;
    for (u32 a = 0; a < arr; a++) { u32 w = W, hh = H;
        for (u32 m = 0; m < mips; m++) { u32 pitch, rows;
            if (fmt == 71 || fmt == 72) { pitch = ((w + 3) / 4) * 8; rows = (hh + 3) / 4; } else { pitch = (w * bpp + 7) / 8; rows = hh; }
            sr[a * mips + m].pSysMem = d; sr[a * mips + m].SysMemPitch = pitch; sr[a * mips + m].SysMemSlicePitch = pitch * rows; d += pitch * rows;
            w = w > 1 ? w >> 1 : 1; hh = hh > 1 ? hh >> 1 : 1; } }
    if (d > b + len) { char m[160], *q = pstr(m, "DDS too short: "); q = pstr(q, name); *q = 0; logs(m); return 0; }
    TEX2D_DESC td = { W, H, mips, arr, fmt, 1, 0, 0, 8 /* SHADER_RESOURCE */, 0, 0 };
    void *tex = 0, *srv = 0;
    if (D_CreateTex2D(rd, &td, sr, &tex) < 0 || !tex) { logs("DDS texture create failed"); return 0; }
    SRV_DESC sd; mset(&sd, 0, sizeof(sd)); sd.Format = fmt;
    if (arr > 1) { sd.ViewDimension = 5; sd.u[0] = 0; sd.u[1] = mips; sd.u[2] = 0; sd.u[3] = arr; } else { sd.ViewDimension = 4; sd.u[0] = 0; sd.u[1] = mips; }
    if (D_CreateSRV(rd, tex, &sd, &srv) < 0) srv = 0;
    release(tex); return srv;
}

static u8 *load_bin(const char *name, u32 *len)
{
    u16 p[700]; p[0] = 0; wcat(p, g_game); wcatA(p, "ShaderFixes\\"); wcatA(p, name);
    return readfile(p, len);
}
static void *make_ps(void *rd, const char *name) { u32 n = 0; u8 *c = load_bin(name, &n); void *o = 0; if (c && D_CreatePS(rd, c, n, 0, &o) >= 0) return o; { char m[160], *q = pstr(m, "custom pixel shader missing: "); q = pstr(q, name); *q = 0; logs(m); } return 0; }
static void *make_vs(void *rd, const char *name) { u32 n = 0; u8 *c = load_bin(name, &n); void *o = 0; if (c && D_CreateVS(rd, c, n, 0, &o) >= 0) return o; { char m[160], *q = pstr(m, "custom vertex shader missing: "); q = pstr(q, name); *q = 0; logs(m); } return 0; }

static void load_repl(void)
{
    for (int i = 0; i < NREPL; i++) {
        char nm[64], *q = phex(nm, REPL_TAB[i].hash, 16); q = pstr(q, REPL_TAB[i].vs ? "-vs_replace" : "-ps_replace");
        char *end = q; u32 n = 0; u8 *c = 0;
        if (g_quality == 1 && REPL_TAB[i].low) {    /* low-spec: <hash>-ps_replace_low.bin (made by SeasonShaderPrep 'low' after the install) */
            q = pstr(end, "_low.bin"); *q = 0; c = load_bin(nm, &n); g_repl_lowc[i] = c; g_repl_lowlen[i] = n;
            if (!c) { char m[160], *p = pstr(m, "low-spec ground not made yet: "); p = pstr(p, nm); p = pstr(p, " - the normal one is used"); *p = 0; logs(m); }
        }
        q = pstr(end, ".bin"); *q = 0; c = load_bin(nm, &n);
        g_repl_code[i] = c; g_repl_len[i] = n;
        if (!c) { char m[120], *p = pstr(m, "replacement missing: "); p = pstr(p, nm); *p = 0; logs(m); }
    }
}

static void make_resources(Dev *d)
{
    void *rd = d->real;
    TEX1D_DESC t1 = { NPARAM, 1, 1, 2 /* R32G32B32A32_FLOAT */, 2 /* DYNAMIC */, 8, 0x10000 /* CPU WRITE */, 0 };
    SUBRES s = { g_params, 0, 0 };
    if (D_CreateTex1D(rd, &t1, &s, &g_ini_tex) >= 0) { SRV_DESC sd; mset(&sd, 0, sizeof(sd)); sd.Format = 2; sd.ViewDimension = 2; sd.u[0] = 0; sd.u[1] = 1;
        if (D_CreateSRV(rd, g_ini_tex, &sd, &g_ini_srv) < 0) g_ini_srv = 0; }
    if (!g_ini_srv) logs("IniParams texture could not be made");
    static const struct { int slot; const char *f; } R[] = {
        { 102, "season_relief.dds" }, { 103, "season_tags.dds" }, { 104, "season_rock3.dds" }, { 105, "season_rock2.dds" }, { 106, "season_flood.dds" },
        { 107, "season_hazard.dds" }, { 108, "season_zone.dds" }, { 109, "season_climate.dds" }, { 111, "season_snow.dds" }, { 112, "season_veg.dds" },
        { 113, "season_freeze.dds" }, { 114, "season_rockregion.dds" }, { 115, "season_rock.dds" }, { 116, "season_rocklayer.dds" }, { 117, "season_ground.dds" },
        { 118, "season_soil.dds" }, { 119, "season_forest.dds" } };
    int ok = 0; for (u32 i = 0; i < sizeof(R) / sizeof(R[0]); i++) { g_res[R[i].slot - 100] = load_dds(rd, R[i].f); ok += g_res[R[i].slot - 100] != 0; }
    /* CustomShaderSAN14Rain(B) / RainDrops(B): blend, depth and rasterizer exactly as 3DMigoto builds them from the ini (blend_override = 1:
       defaults + the given keys, the same desc for all 8 targets; the depth desc keeps StencilFunc = 0 as 3DMigoto's parser leaves it) */
    BLEND_DESC bd; mset(&bd, 0, sizeof(bd));
    for (int i = 0; i < 8; i++) { bd.rt[i].BlendEnable = 1; bd.rt[i].BlendOp = 1; bd.rt[i].SrcBlend = 5; bd.rt[i].DestBlend = 6; bd.rt[i].BlendOpAlpha = 1; bd.rt[i].SrcBlendAlpha = 1; bd.rt[i].DestBlendAlpha = 2; bd.rt[i].WriteMask = 7; }
    if (D_CreateBlend(rd, &bd, &g_bs_rain) < 0) g_bs_rain = 0;
    DS_DESC dd; mset(&dd, 0, sizeof(dd)); dd.ReadMask = 0xff; dd.WriteMask = 0xff;
    dd.front.FailOp = dd.front.DepthFailOp = dd.front.PassOp = 1; dd.back.FailOp = dd.back.DepthFailOp = dd.back.PassOp = 1;
    dd.DepthEnable = 0; dd.DepthWriteMask = 1; dd.DepthFunc = 2; dd.StencilEnable = 0;
    if (D_CreateDS(rd, &dd, &g_ds_rain) < 0) g_ds_rain = 0;
    dd.DepthEnable = 1; dd.DepthWriteMask = 0; dd.DepthFunc = 7;
    if (D_CreateDS(rd, &dd, &g_ds_drops) < 0) g_ds_drops = 0;
    RS_DESC rs = { 3, 1, 0, 0, 0.0f, 0.0f, 1, 0, 0, 0 };
    if (D_CreateRS(rd, &rs, &g_rs_rain) < 0) g_rs_rain = 0;
    g_ps_rain[0] = make_ps(rd, "SeasonRain.ps_5_0.8000.bin"); g_ps_rain[1] = make_ps(rd, "SeasonRainB.ps_5_0.8000.bin");
    g_ps_drops[0] = make_ps(rd, "SeasonRainDrops.ps_5_0.8000.bin"); g_ps_drops[1] = make_ps(rd, "SeasonRainDropsB.ps_5_0.8000.bin");
    if (g_quality == 1) { u32 n = 0; if (load_bin("SeasonRainDropsLow.vs_5_0.8000.bin", &n) && load_bin("SeasonRainDropsBLow.vs_5_0.8000.bin", &n)) {
            g_vs_drops[0] = make_vs(rd, "SeasonRainDropsLow.vs_5_0.8000.bin"); g_vs_drops[1] = make_vs(rd, "SeasonRainDropsBLow.vs_5_0.8000.bin");
            if (g_vs_drops[0] && g_vs_drops[1]) g_drops_count = 124416;
            else { release(g_vs_drops[0]); release(g_vs_drops[1]); g_vs_drops[0] = g_vs_drops[1] = 0; } }      /* both or neither (one count for both passes) */
        else logs("low-spec drops not made yet - the normal ones are used"); }
    if (!g_vs_drops[0]) g_vs_drops[0] = make_vs(rd, "SeasonRainDrops.vs_5_0.8000.bin");
    if (!g_vs_drops[1]) g_vs_drops[1] = make_vs(rd, "SeasonRainDropsB.vs_5_0.8000.bin");
    char m[200], *q = pstr(m, "resources: IniParams "); q = pstr(q, g_ini_srv ? "ok" : "MISSING"); q = pstr(q, ", season textures "); q = pint(q, ok); q = pstr(q, "/17, rain states ");
    q = pint(q, (g_bs_rain != 0) + (g_ds_rain != 0) + (g_ds_drops != 0) + (g_rs_rain != 0)); q = pstr(q, "/4, rain shaders ");
    q = pint(q, (g_ps_rain[0] != 0) + (g_ps_rain[1] != 0) + (g_ps_drops[0] != 0) + (g_ps_drops[1] != 0) + (g_vs_drops[0] != 0) + (g_vs_drops[1] != 0)); q = pstr(q, "/6, drops ");
    q = pint(q, g_drops_count); *q = 0; logs(m);
    g_ready = 1;
}

/* the season cache (RWTexture2D R32_UINT array 8, width/height_multiply 1.0 of the swap chain) - made when first needed, again on a new size */
static void cache_make(void *rd)
{
    if (!g_res_w || !g_res_h) return;
    if (g_cache_uav && g_cache_w == g_res_w && g_cache_h == g_res_h) return;
    if (g_cache_uav) { release(g_cache_uav); g_cache_uav = 0; } if (g_cache_tex) { release(g_cache_tex); g_cache_tex = 0; }
    TEX2D_DESC td = { g_res_w, g_res_h, 1, 8, 42 /* R32_UINT */, 1, 0, 0, 0x80 | 8 /* UAV | SRV */, 0, 0 };
    if (D_CreateTex2D(rd, &td, 0, &g_cache_tex) < 0) { g_cache_tex = 0; return; }
    UAV_DESC ud; mset(&ud, 0, sizeof(ud)); ud.Format = 42; ud.ViewDimension = 5; ud.u[0] = 0; ud.u[1] = 0; ud.u[2] = 8;
    if (D_CreateUAV(rd, g_cache_tex, &ud, &g_cache_uav) < 0) g_cache_uav = 0;
    g_cache_w = g_res_w; g_cache_h = g_res_h;
}

/* ---- per-draw actions (the ini's ShaderOverride / TextureOverride / CustomShader sections) ---- */
static void rt_size(Ctx *c, float *w, float *h)
{
    void *rtv = 0; C_OMGetRT(c->real, 1, &rtv, 0); *w = -1; *h = -1;
    if (!rtv) return;
    RTV_DESC vd; V_GetDesc(rtv, &vd);
    if (vd.ViewDimension == 4 || vd.ViewDimension == 6) { void *res = 0; V_GetResource(rtv, &res); if (res) { TEX2D_DESC td; T_GetDesc(res, &td); *w = (float)td.Width; *h = (float)td.Height; release(res); } }
    release(rtv);
}
static void set_rt_params(Ctx *c)       /* z = rt_width, w = rt_height (IniParams index 0) */
{
    float w, h; rt_size(c, &w, &h);    /* -1 when there is no 2D target (3DMigoto ProcessParamRTSize leaves rt_width = -1) */
    if (PZ(0) != w || PW(0) != h) { PZ(0) = w; PW(0) = h; if (c->imm) ini_upload(c->real); }
}
static int texo_check(Ctx *c)           /* checktextureoverride = ps-t0 (the resource behind the view, read at the draw): 1 = skip this draw */
{
    void *v = 0, *res = 0; C_PSGetSRV(c->real, 0, 1, &v); if (!v) return 0;
    V_GetResource(v, &res); release(v); if (!res) return 0;
    u32 act = 0, sz = 4; HRESULT hr = getpriv(res, &GUID_SGX, &sz, &act); release(res);
    if (hr < 0 || sz != 4) return 0;
    if ((act & 0xff) == 1) { n_skip++; return 1; }
    if ((act & 0xff) == 2) { void *cb = 0; C_VSGetCB(c->real, 0, 1, &cb); C_PSSetCB(c->real, 13, 1, &cb); release(cb); }
    return 0;
}
static void bind_ground(Ctx *c)         /* CommandListSAN14GroundBind */
{
    void *rc = c->real, *v8 = 0;
    C_VSGetSRV(rc, 8, 1, &v8);
    if (v8 != g_land_ref) { if (g_land_ref) release(g_land_ref); g_land_ref = v8; if (v8) addref(v8); }
    if (g_cache_uav) { static const u32 cnt = 0xffffffffu; C_OMSetRTUAV(rc, 0xffffffffu, 0, 0, 5, 1, &g_cache_uav, &cnt); }
    { void *cb = 0; C_VSGetCB(rc, 0, 1, &cb); C_PSSetCB(rc, 13, 1, &cb); release(cb); }
    set_rt_params(c);
    void *v[18]; for (int i = 0; i < 18; i++) v[i] = g_res[2 + i];
    v[110 - 102] = v8;                  /* ps-t110 = vs-t8 */
    C_PSSetSRV(rc, 102, 18, v);
    release(v8);
}
static void unbind_ground(Ctx *c)       /* post ps-u5 = null, post ps-cb13 = null (y98 = 1 / 3: the test build's full let-go) */
{
    static void *const nul = 0; static const u32 cnt = 0xffffffffu;
    C_OMSetRTUAV(c->real, 0xffffffffu, 0, 0, 5, 1, &nul, &cnt);
    if (PY(98) == 1.0f || PY(98) == 3.0f) {
        static void *const n18[18] = { 0 };
        static const u8 keep[18] = { 0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0 };   /* 102..119: 113 (freeze) and 117 (ground) stay, 108/109 stay */
        for (int i = 0; i < 18; i++) if (!keep[i] && i != 6 && i != 7) C_PSSetSRV(c->real, 102 + i, 1, &n18[i]);
    }
    C_PSSetCB(c->real, 13, 1, &nul);
}

typedef struct { void *rtv[8], *dsv, *uav[8]; u32 nrtv, ustart, nuav; } OMSTATE;
static void om_save(void *rc, OMSTATE *s)
{
    mset(s, 0, sizeof(*s)); C_OMGetRT(rc, 8, s->rtv, &s->dsv);
    for (int i = 0; i < 8; i++) if (s->rtv[i]) s->nrtv = i + 1;
    s->ustart = s->nrtv; s->nuav = 8 - s->ustart;
    C_OMGetRTUAV(rc, 0, 0, 0, s->ustart, s->nuav, s->uav);
}
static void om_restore(void *rc, OMSTATE *s)
{
    static const u32 cnts[8] = { 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu };
    C_OMSetRTUAV(rc, s->nrtv, s->rtv, s->dsv, s->ustart, s->nuav, s->uav, cnts);
    for (u32 i = 0; i < s->nrtv; i++) release(s->rtv[i]);
    release(s->dsv); for (u32 i = 0; i < s->nuav; i++) release(s->uav[i]);
}
/* RunCustomShaderCommand: set the custom shaders and states, run the list, restore (same order as 3DMigoto) */
static void run_custom(Ctx *c, int drops, int b)
{
    void *rc = c->real; void *svs = 0, *sps = 0, *sbs = 0, *sds = 0, *srs = 0; void *vsi[256], *psi[256]; u32 nvsi = 256, npsi = 256;
    float sbf[4]; u32 smask = 0, sref = 0, stopo = 0; VIEWPORT vps[16]; u32 nvp = 16; OMSTATE om;
    void *vs = drops ? g_vs_drops[b] : 0, *ps = drops ? g_ps_drops[b] : g_ps_rain[b];
    if (!ps || (drops && !vs)) return;
    if (drops) { C_VSGetShader(rc, &svs, vsi, &nvsi); C_VSSetShader(rc, vs, 0, 0); }
    C_PSGetShader(rc, &sps, psi, &npsi); C_PSSetShader(rc, ps, 0, 0);
    C_OMGetBlend(rc, &sbs, sbf, &smask); { static const float z4[4] = { 0, 0, 0, 0 }; C_OMSetBlend(rc, g_bs_rain, z4, 0xffffffffu); }
    C_OMGetDS(rc, &sds, &sref); C_OMSetDS(rc, drops ? g_ds_drops : g_ds_rain, 0);
    C_RSGetState(rc, &srs); C_RSSetState(rc, g_rs_rain);
    if (drops) { C_IAGetTopo(rc, &stopo); C_IASetTopo(rc, 4); }
    C_RSGetVP(rc, &nvp, vps);
    om_save(rc, &om);
    static void *const nul = 0;
    if (drops) {
        u32 ts = b ? 5 : 4;            /* RainDrops: vs-t4 = ps-t4, RainDropsB: vs-t5 = ps-t5 */
        void *tv = 0; C_PSGetSRV(rc, ts, 1, &tv); C_VSSetSRV(rc, ts, 1, &tv); release(tv);
        void *cb = 0; ((void (CC *)(void *, u32, u32, void **))VT(rc)[77])(rc, 0, 1, &cb);        /* vs-cb13 = ps-cb0 */
        ((void (CC *)(void *, u32, u32, void *const *))VT(rc)[7])(rc, 13, 1, &cb); release(cb);
        C_PSSetSRV(rc, 101, 1, &g_scene_srv);
        C_Draw(rc, g_drops_count, 0);
        C_VSSetSRV(rc, ts, 1, &nul); ((void (CC *)(void *, u32, u32, void *const *))VT(rc)[7])(rc, 13, 1, &nul); C_PSSetSRV(rc, 101, 1, &nul);
        n_drops++;
    } else {
        C_PSSetSRV(rc, 101, 1, &g_scene_srv);
        C_Draw(rc, 3, 0);
        C_PSSetSRV(rc, 101, 1, &nul);
        n_rain++;
    }
    if (drops) C_VSSetShader(rc, svs, vsi, nvsi);
    C_PSSetShader(rc, sps, psi, npsi);
    C_OMSetBlend(rc, sbs, sbf, smask); C_OMSetDS(rc, sds, sref); C_RSSetState(rc, srs);
    if (drops) C_IASetTopo(rc, stopo);
    C_RSSetVP(rc, nvp, vps);
    om_restore(rc, &om);
    release(svs); release(sps); release(sbs); release(sds); release(srs);
    for (u32 i = 0; i < nvsi && drops; i++) release(vsi[i]); for (u32 i = 0; i < npsi; i++) release(psi[i]);
}
static void scene_copy(Ctx *c)          /* ResourceSAN14Scene = copy o0 */
{
    void *rc = c->real, *rtv = 0; C_OMGetRT(rc, 1, &rtv, 0); if (!rtv) return;
    RTV_DESC vd; V_GetDesc(rtv, &vd); void *res = 0; V_GetResource(rtv, &res);
    if (res) { TEX2D_DESC td; T_GetDesc(res, &td);
        TEX2D_DESC want = td; want.Usage = 0; want.BindFlags = 8; want.CPUAccessFlags = 0; want.MiscFlags = 0;
        if (!g_scene_tex || !meq(&want, &g_scene_desc, sizeof(want)) || g_scene_fmt != vd.Format) {
            if (g_scene_srv) { release(g_scene_srv); g_scene_srv = 0; } if (g_scene_tex) { release(g_scene_tex); g_scene_tex = 0; }
            if (D_CreateTex2D(g_dev->real, &want, 0, &g_scene_tex) >= 0) {
                SRV_DESC sd; mset(&sd, 0, sizeof(sd)); sd.Format = vd.Format;
                if (td.SCount > 1) sd.ViewDimension = 6; else { sd.ViewDimension = 4; sd.u[0] = 0; sd.u[1] = 1; }
                if (D_CreateSRV(g_dev->real, g_scene_tex, &sd, &g_scene_srv) < 0) g_scene_srv = 0;
            } else g_scene_tex = 0;
            g_scene_desc = want; g_scene_fmt = vd.Format;
        }
        if (g_scene_tex) C_CopyRes(rc, g_scene_tex, res);
        release(res); }
    release(rtv);
}

/* before the draw: returns 1 = skip the draw */
static int role_pre(Ctx *c, int r)
{
    void *rc = c->real;
    switch (r) {
    case R_TNEAR: case R_TFAR: cache_make(g_dev->real); bind_ground(c); return 0;
    case R_TREE: case R_TREESH: {       /* the skip only drops the draw: the other commands still run (as 3DMigoto) */
        int skip = texo_check(c);
        if (r == R_TREE) set_rt_params(c);
        C_PSSetSRV(rc, 108, 2, &g_res[8]); return skip; }
    case R_LIT: case R_LITB:
        PX(96) += 1.0f;
        if (PY(100) > 1.5f && PY(97) > 0.5f) PY(96) += 1.0f;
        return 0;
    case R_WATER: {                     /* if $wbind != x100: the pictures once a frame */
        static u32 wbind = 0xffffffffu;
        if (wbind != g_frame) { wbind = g_frame;
            C_PSSetSRV(rc, 113, 1, &g_res[13]); C_PSSetSRV(rc, 108, 2, &g_res[8]); C_PSSetSRV(rc, 117, 1, &g_res[17]); C_PSSetSRV(rc, 100, 1, &g_land_ref); }
        return 0; }
    case R_MAPOBJ: return texo_check(c);
    case R_TERR: C_PSSetSRV(rc, 119, 1, &g_res[19]); return 0;
    }
    return 0;
}
static void role_post(Ctx *c, int r)
{
    static void *const nul = 0;
    switch (r) {
    case R_TNEAR: case R_TFAR: unbind_ground(c); break;
    case R_TREE: case R_TREESH: C_PSSetCB(c->real, 13, 1, &nul); break;
    case R_LIT: case R_LITB:
        if (PY(100) > 1.5f && PY(97) > 0.5f) {
            scene_copy(c);
            if (PY(100) > 2.5f) run_custom(c, 1, r == R_LITB);
            run_custom(c, 0, r == R_LITB);
        }
        break;
    case R_TERR: C_PSSetSRV(c->real, 119, 1, &nul); break;
    }
}

/* ---- measuring (off unless SeasonGfx.ini Measure = 1) ---- */
static i64 m_acc, m_n, m_frames, m_last; static i64 m_draws;
static inline i64 qpc(void) { i64 t; QueryPerformanceCounter(&t); return t; }

/* ---- context methods ---- */
#define CTX(o) ((Ctx *)(o))
/* 3DMigoto BeforeDraw / AfterDraw: the overrides of VS, HS, DS, GS, PS in that order; a skip drops the draw, the post lists still run */
static int ctx_draw_pre(Ctx *c)
{
    int skip = 0;
    for (int i = 0; i < 5; i++) if (c->role[i]) { n_draw_role[c->role[i]]++; skip |= role_pre(c, c->role[i]); }
    return skip;
}
static void ctx_draw_post(Ctx *c) { for (int i = 0; i < 5; i++) if (c->role[i]) role_post(c, c->role[i]); }
#define DRAW_WRAP(name, slot, params, args) \
    static void CC name params { Ctx *c = CTX(self); \
        if (!c->any) { ((void (CC *) params)VT(c->real)[slot]) args; return; } \
        i64 t0 = g_measure ? qpc() : 0; int skip = ctx_draw_pre(c); \
        if (!skip) ((void (CC *) params)VT(c->real)[slot]) args; \
        ctx_draw_post(c); if (g_measure) { m_acc += qpc() - t0; m_draws++; } }
DRAW_WRAP(ctx_DrawIndexed, 12, (void *self, u32 a, u32 b, i32 d), (c->real, a, b, d))
DRAW_WRAP(ctx_Draw, 13, (void *self, u32 a, u32 b), (c->real, a, b))
DRAW_WRAP(ctx_DrawIndexedInstanced, 20, (void *self, u32 a, u32 b, u32 cc, i32 d, u32 e), (c->real, a, b, cc, d, e))
DRAW_WRAP(ctx_DrawInstanced, 21, (void *self, u32 a, u32 b, u32 cc, u32 d), (c->real, a, b, cc, d))
DRAW_WRAP(ctx_DrawAuto, 38, (void *self), (c->real))
DRAW_WRAP(ctx_DrawIndexedInstancedIndirect, 39, (void *self, void *buf, u32 off), (c->real, buf, off))
DRAW_WRAP(ctx_DrawInstancedIndirect, 40, (void *self, void *buf, u32 off), (c->real, buf, off))

/* IniParams stays in t120 of all six stages (3DMigoto Bind3DMigotoResources / SetShaderResources) */
static const int SRV_SET[6] = { 25, 59, 63, 31, 8, 67 };        /* VS HS DS GS PS CS ...SetShaderResources */
typedef void (CC *f_setsrv)(void *, u32, u32, void *const *);
static void bind_ini(Ctx *c) { if (g_ini_srv && CMAIN(c)) for (int i = 0; i < 6; i++) ((f_setsrv)VT(c->real)[SRV_SET[i]])(c->real, 120, 1, &g_ini_srv); }
static void pin_srv(Ctx *c, int slot, u32 start, u32 n, void *const *views)
{
    if (g_ini_srv && CMAIN(c) && start <= 120 && start + n > 120 && n <= 128) {
        void *tmp[128]; for (u32 i = 0; i < n; i++) tmp[i] = views ? views[i] : 0; tmp[120 - start] = g_ini_srv;
        ((f_setsrv)VT(c->real)[slot])(c->real, start, n, tmp); return;
    }
    ((f_setsrv)VT(c->real)[slot])(c->real, start, n, views);
}
#define SRV_WRAP(name, slot) static void CC name(void *self, u32 s, u32 n, void *const *v) { pin_srv(CTX(self), slot, s, n, v); }
SRV_WRAP(ctx_VSSetShaderResources, 25) SRV_WRAP(ctx_HSSetShaderResources, 59) SRV_WRAP(ctx_DSSetShaderResources, 63)
SRV_WRAP(ctx_GSSetShaderResources, 31) SRV_WRAP(ctx_PSSetShaderResources, 8) SRV_WRAP(ctx_CSSetShaderResources, 67)

/* the bound shader of each stage decides the draw's role (3DMigoto SetShader: mCurrent*Shader) */
static const int SH_SET[5] = { 11, 60, 64, 23, 9 }, SH_GET[5] = { 76, 98, 102, 82, 74 };   /* VS HS DS GS PS */
typedef void (CC *f_setsh)(void *, void *, void *const *, u32);
static void set_role(Ctx *c, int st, void *s) { c->role[st] = (g_enabled && CMAIN(c)) ? trk_role_of(s) : 0; c->any = c->role[0] | c->role[1] | c->role[2] | c->role[3] | c->role[4]; }
#define SH_WRAP(name, st) static void CC name(void *self, void *s, void *const *ci, u32 n) { Ctx *c = CTX(self); set_role(c, st, s); ((f_setsh)VT(c->real)[SH_SET[st]])(c->real, s, ci, n); }
SH_WRAP(ctx_VSSetShader, 0) SH_WRAP(ctx_HSSetShader, 1) SH_WRAP(ctx_DSSetShader, 2) SH_WRAP(ctx_GSSetShader, 3) SH_WRAP(ctx_PSSetShader, 4)
static void ctx_rebind(Ctx *c)          /* after ClearState / SwapDeviceContextState / a non-restoring command list: t120 again, the shaders read back */
{
    bind_ini(c);
    for (int st = 0; st < 5; st++) {
        void *s = 0, *ci[256]; u32 n = 256;
        ((void (CC *)(void *, void **, void **, u32 *))VT(c->real)[SH_GET[st]])(c->real, &s, ci, &n);
        set_role(c, st, s); release(s); for (u32 i = 0; i < n && i < 256; i++) release(ci[i]);
    }
}
static void CC ctx_ClearState(void *self) { Ctx *c = CTX(self); ((void (CC *)(void *))VT(c->real)[110])(c->real); ctx_rebind(c); }
static void CC ctx_ExecuteCommandList(void *self, void *cl, BOOL restore)
{
    Ctx *c = CTX(self); ((void (CC *)(void *, void *, BOOL))VT(c->real)[58])(c->real, cl, restore);
    if (!restore) ctx_rebind(c);
}
static HRESULT CC ctx_FinishCommandList(void *self, BOOL restore, void **out)
{
    Ctx *c = CTX(self); HRESULT r = ((HRESULT (CC *)(void *, BOOL, void **))VT(c->real)[114])(c->real, restore, out);
    if (!restore) ctx_rebind(c);
    return r;
}
static void CC ctx_SwapDeviceContextState(void *self, void *st, void **prev)
{
    Ctx *c = CTX(self); ((void (CC *)(void *, void *, void **))VT(c->real)[131])(c->real, st, prev);
    ctx_rebind(c);
}
/* HackerContext::GetDevice: the real call (for the reference count), then our device */
static void CC ctx_GetDevice(void *self, void **out) { Ctx *c = CTX(self); ((void (CC *)(void *, void **))VT(c->real)[3])(c->real, out); if (out && *out && c->dev) *out = c->dev; }
/* HackerContext::QueryInterface: ID3D11DeviceContext and ID3D11DeviceContext1 are ours, everything else is the real object's */
static HRESULT CC ctx_QueryInterface(void *self, const GUID *g, void **out)
{
    Ctx *c = CTX(self); HRESULT r = qi(c->real, g, out);
    if (r >= 0 && out && *out && (heq(g, &IID_Ctx[0]) || heq(g, &IID_Ctx[1]))) *out = self;
    return r;
}

/* ---- device methods ---- */
#define DEV(o) ((Dev *)(o))
#ifndef _WIN32
u64 (*sgx_test_shader_hash)(const u8 *, u64);
#endif
static Ctx *ctx_wrap(Dev *d, void *raw, int imm)     /* takes over one reference of raw */
{
    void *c1 = 0;
    if (qi(raw, &IID_Ctx[1], &c1) >= 0 && c1) release(raw); else c1 = raw;
    Ctx *c = (Ctx *)alloc(sizeof(Ctx)); mset(c, 0, sizeof(*c));
    c->vt = ctx_vt; c->real = c1; c->dev = d; c->imm = imm;
    if (imm && d) d->imm = c;
    bind_ini(c);
    n_ctx_wrap++;
    return c;
}
/* HackerDevice::QueryInterface: ID3D11Device and ID3D11Device1 are ours, everything else is the real object's */
static HRESULT CC dev_QueryInterface(void *self, const GUID *g, void **out)
{
    Dev *d = DEV(self); HRESULT r = qi(d->real, g, out);
    if (r >= 0 && out && *out && (heq(g, &IID_Dev[0]) || heq(g, &IID_Dev[1]))) *out = self;
    return r;
}
static void dev_get_imm(Dev *d, void **out, int slot)  /* GetImmediateContext (40) / GetImmediateContext1 (43) */
{
    if (!out) return;
    ((void (CC *)(void *, void **))VT(d->real)[slot])(d->real, out);   /* the game's reference, as the real call gives it */
    if (!*out) return;
    if (!d->imm) { addref(*out); ctx_wrap(d, *out, 1); }               /* first time: our wrapper keeps one reference */
    *out = d->imm;
}
static void CC dev_GetImmediateContext(void *self, void **out) { dev_get_imm(DEV(self), out, 40); }
static void CC dev_GetImmediateContext1(void *self, void **out) { dev_get_imm(DEV(self), out, 43); }
static HRESULT dev_deferred(void *self, u32 flags, void **out, int slot)
{
    Dev *d = DEV(self); HRESULT r = ((HRESULT (CC *)(void *, u32, void **))VT(d->real)[slot])(d->real, flags, out);
    if (r >= 0 && out && *out) { *out = ctx_wrap(d, *out, 0); static int said; if (!said++) logs("the game made a deferred context (wrapped the same way)"); }
    return r;
}
static HRESULT CC dev_CreateDeferredContext(void *self, u32 f, void **o) { return dev_deferred(self, f, o, 27); }
static HRESULT CC dev_CreateDeferredContext1(void *self, u32 f, void **o) { return dev_deferred(self, f, o, 44); }
/* shaders: the 3DMigoto hash of the game's code picks our replacement and the role (for any graphics stage) */
enum { ST_VS, ST_HS, ST_DS, ST_GS, ST_PS };
static HRESULT dev_create_shader(Dev *d, int slot, int st, const void *code, SIZE_T len, void **args, void **out)
{
    typedef HRESULT (CC *f4)(void *, const void *, SIZE_T, void *, void **);
    typedef HRESULT (CC *f8)(void *, const void *, SIZE_T, void *, u32, void *, u32, u32, void *, void **);
#define MAKE(cd, ln) (slot == 14 ? ((f8)VT(d->real)[14])(d->real, cd, ln, args[0], (u32)(u64)args[1], args[2], (u32)(u64)args[3], (u32)(u64)args[4], args[5], out) \
                             : ((f4)VT(d->real)[slot])(d->real, cd, ln, args[0], out))
    if (!g_enabled || !code || !len) return MAKE(code, len);
    u64 h = fnv64((const u8 *)code, len);
#ifndef _WIN32
    if (sgx_test_shader_hash) h = sgx_test_shader_hash((const u8 *)code, len);   /* host test build only: the harness names its test shaders */
#endif
    int ri = -1;
    if (st == ST_VS || st == ST_PS)
        for (int i = 0; i < NREPL; i++) if (REPL_TAB[i].hash == h && REPL_TAB[i].vs == (st == ST_VS) && (g_repl_code[i] || g_repl_lowc[i])) { ri = i; break; }
    HRESULT r = -1;
    if (ri >= 0 && g_repl_lowc[ri]) {   /* low-spec first; refused (a half-written file?) -> the normal one */
        r = MAKE(g_repl_lowc[ri], g_repl_lowlen[ri]);
        if (r >= 0) g_repl_low[ri] = 1; else logs("the low-spec ground shader was refused by the device - the normal one is used");
    }
    if (r < 0 && ri >= 0 && g_repl_code[ri]) r = MAKE(g_repl_code[ri], g_repl_len[ri]);
    if (r < 0 && ri >= 0) {             /* the replacement was refused: the game's own shader, said once */
        static int said; if (!said++) logs("a replacement shader was refused by the device - the game's own shader is used");
        ri = -1;
    }
    if (ri < 0) r = MAKE(code, len);
#undef MAKE
    if (r >= 0 && out && *out) {
        if (ri >= 0 && __sync_fetch_and_add(&n_repl[ri], 1) == 0) {   /* v26k57b: said once per kind, when the game first makes it (the map's shaders come with the map) */
            char m[160], *q = pstr(m, "shader replaced: "); q = phex(q, REPL_TAB[ri].hash, 16); q = pstr(q, REPL_TAB[ri].vs ? "-vs" : "-ps");
            if (REPL_TAB[ri].low) q = pstr(q, g_repl_low[ri] ? " - LOW-SPEC version" : " - normal version");
            q = pstr(q, " (device #"); q = pint(q, d->n); q = pstr(q, ", frame "); q = pint(q, (int)g_frame); q = pstr(q, ")"); *q = 0; logs(m);
        }
        for (u32 i = 0; i < sizeof(ROLE_TAB) / sizeof(ROLE_TAB[0]); i++) if (ROLE_TAB[i].hash == h) { trk_add(*out, ROLE_TAB[i].role); n_role_obj[ROLE_TAB[i].role]++; break; }
    }
    return r;
}
static HRESULT CC dev_CreateVertexShader(void *self, const void *c, SIZE_T n, void *l, void **o) { void *a[1] = { l }; return dev_create_shader(DEV(self), 12, ST_VS, c, n, a, o); }
static HRESULT CC dev_CreateGeometryShader(void *self, const void *c, SIZE_T n, void *l, void **o) { void *a[1] = { l }; return dev_create_shader(DEV(self), 13, ST_GS, c, n, a, o); }
static HRESULT CC dev_CreateGeometryShaderWithStreamOutput(void *self, const void *c, SIZE_T n, void *so, u32 ne, void *st, u32 ns, u32 rs, void *l, void **o)
{ void *a[6] = { so, (void *)(u64)ne, st, (void *)(u64)ns, (void *)(u64)rs, l }; return dev_create_shader(DEV(self), 14, ST_GS, c, n, a, o); }
static HRESULT CC dev_CreatePixelShader(void *self, const void *c, SIZE_T n, void *l, void **o) { void *a[1] = { l }; return dev_create_shader(DEV(self), 15, ST_PS, c, n, a, o); }
static HRESULT CC dev_CreateHullShader(void *self, const void *c, SIZE_T n, void *l, void **o) { void *a[1] = { l }; return dev_create_shader(DEV(self), 16, ST_HS, c, n, a, o); }
static HRESULT CC dev_CreateDomainShader(void *self, const void *c, SIZE_T n, void *l, void **o) { void *a[1] = { l }; return dev_create_shader(DEV(self), 17, ST_DS, c, n, a, o); }

/* 3DMigoto texture hash (texture_hash = 0: the v1.2.1-compatible length when it fits, else the v1.2.11 per-row walk) */
static u32 blk_size(u32 f) { switch (f) { case 70: case 71: case 72: case 79: case 80: case 81: return 8; case 73: case 74: case 75: case 76: case 77: case 78: case 82: case 83: case 84: case 94: case 95: case 96: case 97: case 98: case 99: return 16; default: return 0; } }
static u32 fmt_bits(u32 f)
{
    if (f >= 1 && f <= 4) return 128; if (f >= 5 && f <= 8) return 96; if (f >= 9 && f <= 22) return 64; if (f >= 23 && f <= 47) return 32;
    if (f >= 48 && f <= 59) return 16; if (f >= 60 && f <= 65) return 8; if (f == 85 || f == 86) return 16; if (f >= 87 && f <= 93) return 32; if (f == 115) return 16; return 0;
}
static u32 tex_hash(const TEX2D_DESC *d, const SUBRES *init)
{
    u32 h = 0;
    if (init && init->pSysMem) {
        u64 v12 = (u64)d->Width * d->Height * d->ArraySize, len;
        u32 bs = blk_size(d->Format), mw = d->Width ? d->Width : 1, mh = d->Height ? d->Height : 1;
        if (!bs) len = (u64)init->SysMemPitch * mh; else len = (u64)((mw + 3) & ~3u) * ((mh + 3) & ~3u) / 16 * bs;
        if (v12 <= len) h = crc32c(0, init->pSysMem, v12);
        else {                          /* hash_tex2d_data(skip_padding): GetSurfaceInfo rows of row_pitch bytes, stepping SysMemPitch */
            u64 rowp, rows; if (bs) { rowp = (u64)(((mw + 3) / 4) ? (mw + 3) / 4 : 1) * bs; rows = ((mh + 3) / 4) ? (mh + 3) / 4 : 1; }
            else { u32 b = fmt_bits(d->Format); rowp = ((u64)mw * b + 7) / 8; rows = mh; }
            u64 msz = rowp < init->SysMemPitch ? rowp : init->SysMemPitch; i64 rem = (i64)len; const u8 *p = (const u8 *)init->pSysMem;
            for (u64 r = 0; r < rows && rem > 0; r++) { h = crc32c(h, p, (u64)rem < msz ? (u64)rem : msz); p += init->SysMemPitch; rem -= (i64)msz; }
        }
    }
    TEX2D_DESC dd = *d;                 /* CalcTexture2DDescHash: AdjustForConstResolution (screen-sized textures hash as 'SRES' etc.) */
    if (g_res_w && g_res_h) {
        u32 w = dd.Width, hh = dd.Height, rw = g_res_w, rh = g_res_h, tag = 0;
        if (w == rw && hh == rh) tag = 0x53524553u; else if (w == rw * 2 && hh == rh * 2) tag = 0x53522A32u; else if (w == rw * 4 && hh == rh * 4) tag = 0x53522A34u;
        else if (w == rw * 8 && hh == rh * 8) tag = 0x53522A38u; else if (w == rw / 2 && hh == rh / 2) tag = 0x53522F32u;
        if (tag) { dd.Width = tag; dd.Height = tag; }
    }
    return crc32c(h, &dd, sizeof(dd));
}
static HRESULT CC dev_CreateTexture2D(void *self, const TEX2D_DESC *ds, const SUBRES *init, void **out)
{
    Dev *d = DEV(self); HRESULT r = D_CreateTex2D(d->real, ds, init, out);
    if (r >= 0 && out && *out && ds && g_enabled) {
        u32 h = tex_hash(ds, init);
        for (int i = 0; i < NTEXO; i++) if (TEXO_TAB[i].hash == h) { u32 act = TEXO_TAB[i].act | ((u32)i << 8); setpriv(*out, &GUID_SGX, 4, &act); n_texo[i]++; break; }
    }
    return r;
}

/* ---- the month / ten-day keys SeasonSync presses (as 3DMigoto read them for d3dx.ini: type = activate, check_foreground_window = 1):
   F13..F24 = month 1..12, ATTN / CRSEL / EXSEL = ten-day 0 / 1 / 2 (SeasonSync is kept as it is: its learn.h is not in the sources,
   so it cannot be rebuilt to call SeasonGfx_SetDate); NONAME starts the rules module's key data mode (its digits use
   F13..F22, so months are not taken from them), EREOF ends it, 1.5 s without a key ends it too. SeasonGfx_SetDate does the same
   without keys. ---- */
static const u8 KEY_VK[17] = { 0x7C, 0x7D, 0x7E, 0x7F, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0xF6, 0xF7, 0xF8, 0xFC, 0xF9 };
static u8 key_was[17]; static int key_dmode; static float key_tdat; static DWORD key_next;
static int game_foreground(void) { DWORD pid = 0; void *w = GetForegroundWindow(); if (!w) return 0; GetWindowThreadProcessId(w, &pid); return pid == GetCurrentProcessId(); }
static void key_poll(float tm)
{
    /* SeasonSync holds each key 180 ms: looking 20 times a second never misses one (3DMigoto looked every frame) */
    DWORD now = GetTickCount(); if ((int)(now - key_next) < 0) return; key_next = now + 50;
    if (key_dmode && tm > key_tdat + 1.5f) key_dmode = 0;
    int fg = -1;
    for (int i = 0; i < 17; i++) {
        int down = (GetAsyncKeyState(KEY_VK[i]) & 0x8000) != 0;
        if (down && !key_was[i]) {
            if (fg < 0) fg = game_foreground();
            if (fg) {
                if (i == 15) { key_dmode = 1; key_tdat = tm; }
                else if (i == 16) key_dmode = 0;
                else if (key_dmode) key_tdat = tm;                  /* a digit / slot key of the data mode: not a date */
                else if (i < 12) g_month = i + 1;
                else g_xun = i - 12;
            }
        }
        key_was[i] = (u8)down;
    }
}

/* ---- swap chain methods ---- */
#define SC(o) ((Sc *)(o))
static void frame_work(Sc *s)           /* [Present] */
{
    (void)s; i64 t0 = g_measure ? qpc() : 0;
    g_frame++;
    float tm = (float)(GetTickCount() - g_tick0) / 1000.0f;
    key_poll(tm);
    PX(0) = (float)g_month; PY(0) = 1.0f; PX(1) = (float)g_xun;
    PZ(1) = tm; PY(2) = tm;
    PW(2) = 0.0f;                       /* $evn and $ev0..$ec15: the key path's disaster slots - the rules module writes the list directly now */
    for (int i = 3; i <= 10; i++) { PX(i) = 0; PY(i) = 0; PZ(i) = 0; PW(i) = 0; }
    PY(60) = PX(61) + 1.0f;             /* the direct-link echo */
    PX(100) = PX(100) + 1.0f;
    if (g_imm) ini_upload(g_imm->real);
    if (g_state_month != g_month || g_state_xun != g_xun) {      /* 'global persist': kept for the next start */
        g_state_month = g_month; g_state_xun = g_xun;
        u16 v[8]; v[0] = (u16)('0' + g_month / 10); v[1] = (u16)('0' + g_month % 10); v[2] = 0; WritePrivateProfileStringW(u"State", u"Month", v, g_statepath);
        v[0] = (u16)('0' + g_xun); v[1] = 0; WritePrivateProfileStringW(u"State", u"Xun", v, g_statepath);
    }
    if (g_measure) { m_acc += qpc() - t0; m_frames++;
        i64 now = qpc(); if (!m_last) m_last = now;
        if (now - m_last > g_qpf * 60) { char m[200], *q = pstr(m, "measure: our time per frame "); q = pint(q, m_frames ? m_acc * 1000000 / g_qpf / m_frames : 0);
            q = pstr(q, " us, role draws per frame "); q = pint(q, m_frames ? m_draws / m_frames : 0); q = pstr(q, ", frames "); q = pint(q, m_frames); *q = 0; logs(m);
            m_acc = m_draws = m_frames = 0; m_last = now; } }
}
static void selfcheck(void); static void mapcheck_tick(void); static int g_map_done;
static int present_main(Sc *s);
static HRESULT CC sc_Present(void *self, u32 sync, u32 flags)
{
    Sc *s = SC(self); if (!(flags & 1) && s->dev && present_main(s)) { frame_work(s); if (g_frame == 300) selfcheck(); if (!g_map_done) mapcheck_tick(); }
    return ((HRESULT (CC *)(void *, u32, u32))VT(s->real)[8])(s->real, sync, flags);
}
static HRESULT CC sc_Present1(void *self, u32 sync, u32 flags, const void *pp)
{
    Sc *s = SC(self); if (!(flags & 1) && s->dev && present_main(s)) { frame_work(s); if (g_frame == 300) selfcheck(); if (!g_map_done) mapcheck_tick(); }
    return ((HRESULT (CC *)(void *, u32, u32, const void *))VT(s->real)[22])(s->real, sync, flags, pp);
}
static void sc_size(Sc *s) { u32 desc[20]; mset(desc, 0, sizeof(desc)); if (s->dev && (!g_dev || s->dev == g_dev) && ((HRESULT (CC *)(void *, u32 *))VT(s->real)[12])(s->real, desc) >= 0) { g_res_w = desc[0]; g_res_h = desc[1]; } }
static void rel0(void **p) { if (*p) { release(*p); *p = 0; } }
static void free_resources(void)        /* the game's device changed: everything made on the earlier one goes */
{
    rel0(&g_ini_srv); rel0(&g_ini_tex); for (int i = 0; i < 20; i++) rel0(&g_res[i]); rel0(&g_land_ref);
    rel0(&g_cache_uav); rel0(&g_cache_tex); g_cache_w = g_cache_h = 0; rel0(&g_scene_srv); rel0(&g_scene_tex); mset(&g_scene_desc, 0, sizeof(g_scene_desc));
    rel0(&g_bs_rain); rel0(&g_ds_rain); rel0(&g_ds_drops); rel0(&g_rs_rain);
    for (int i = 0; i < 2; i++) { rel0(&g_ps_rain[i]); rel0(&g_vs_drops[i]); rel0(&g_ps_drops[i]); }
    g_drops_count = 248832; g_ready = 0;
}
/* the game's device = the one whose swap chain presents. Other mods (the AI mod's layout, castle view, convenience, overlays) make a small
   device and swap chain of their own to find the Present slot; they never present it, or stop: those devices are wrapped the same way
   (their shaders and textures too, as 3DMigoto does for every device) but get none of the season resources. */
static u32 g_main_gap;
static void choose_main(Sc *s, const char *why)
{
    Dev *d = s->dev; int again = g_dev != 0;
    if (again) free_resources();
    g_dev = d; g_imm = d->imm; g_sc = s; g_main_gap = 0;
    sc_size(s);
    make_resources(d);
    if (g_imm) ctx_rebind(g_imm);
    char m[220], *q = pstr(m, again ? "the game's device is now #" : "the game's device: #"); q = pint(q, d->n); q = pstr(q, " ("); q = pstr(q, why);
    q = pstr(q, "), swap chain "); q = pint(q, g_res_w); *q++ = 'x'; q = pint(q, g_res_h); *q = 0; logs(m);
}
static void unhook_factory(void); static int g_fac_held; static u32 g_fac_since, n_main_presents;
static int present_main(Sc *s)
{
    if (s->dev == g_dev) { g_main_gap = 0; n_main_presents++; if (g_fac_held && n_main_presents - g_fac_since >= 120) unhook_factory(); return 1; }
    if (!g_dev) { choose_main(s, "the first one whose swap chain presents"); return 1; }
    if (++g_main_gap < 120) return 0;
    choose_main(s, "the earlier one stopped presenting, this one went on for 120 frames"); return 1;
}
static HRESULT CC sc_ResizeBuffers(void *self, u32 n, u32 w, u32 h, u32 f, u32 fl)
{
    Sc *s = SC(self); HRESULT r = ((HRESULT (CC *)(void *, u32, u32, u32, u32, u32))VT(s->real)[13])(s->real, n, w, h, f, fl);
    if (r >= 0) sc_size(s);
    return r;
}
/* HackerSwapChain::QueryInterface: SwapChain2/3/4 are refused; any interface of the same object is ours; anything else the real one */
static HRESULT CC sc_QueryInterface(void *self, const GUID *g, void **out)
{
    Sc *s = SC(self); HRESULT r = qi(s->real, g, out);
    if (r < 0 || !out || !*out) return r;
    if (heq(g, &IID_Sc[4]) || heq(g, &IID_Sc[5]) || heq(g, &IID_Sc[6])) { release(*out); *out = 0; return 0x80004002; }
    void *u1 = 0, *u2 = 0;
    if (qi(s->real, &IID_IUnknown, &u1) >= 0 && qi(*out, &IID_IUnknown, &u2) >= 0 && u1 == u2) *out = self;
    release(u1); release(u2);
    return r;
}
static Sc *sc_wrap(Dev *d, void *raw)  /* takes over the reference of raw */
{
    void *s1 = 0; if (qi(raw, &IID_Sc[3], &s1) >= 0 && s1) release(raw); else s1 = raw;
    Sc *s = (Sc *)alloc(sizeof(Sc)); mset(s, 0, sizeof(*s)); s->vt = sc_vt; s->real = s1; s->dev = d;
    sc_size(s); n_sc_wrap++;
    u32 desc[20]; mset(desc, 0, sizeof(desc)); ((HRESULT (CC *)(void *, u32 *))VT(s1)[12])(s1, desc);
    char m[160], *q = pstr(m, "swap chain wrapped ("); q = pint(q, desc[0]); *q++ = 'x'; q = pint(q, desc[1]); q = pstr(q, ") on device #"); q = pint(q, d->n); *q = 0; logs(m);
    return s;
}

/* ---- the factory's CreateSwapChain (slot 10) and CreateSwapChainForHwnd (slot 15): our device in, our swap chain out ---- */
typedef HRESULT (CC *f_csc)(void *, void *, void *, void **);
typedef HRESULT (CC *f_cschwnd)(void *, void *, void *, const void *, const void *, void *, void **);
static f_csc o_csc; static f_cschwnd o_cschwnd;
static volatile DWORD g_csc_tid;        /* 3DMigoto hooking_quirk_protection: a nested call inside the real one passes straight through */
static Dev *dev_of(void *p)             /* our device, or any interface of a device we wrapped (3DMigoto lookup_hacker_device) */
{
    if (!p) return 0;
    for (int i = 0; i < g_ndev; i++) if (p == (void *)g_devs[i]) return g_devs[i];
    void *u = 0; if (qi(p, &IID_IUnknown, &u) < 0 || !u) return 0; release(u);
    for (int i = 0; i < g_ndev; i++) if (g_devs[i]->unk == u) return g_devs[i];
    return 0;
}
static HRESULT CC hk_CreateSwapChain(void *f, void *dev, void *desc, void **out)
{
    DWORD me = GetCurrentThreadId(); Dev *d;
    if (g_csc_tid == me || !(d = dev_of(dev))) return o_csc(f, dev, desc, out);
    g_csc_tid = me; HRESULT r = o_csc(f, d->real, desc, out); g_csc_tid = 0;
    if (r >= 0 && out && *out) *out = sc_wrap(d, *out);
    return r;
}
static HRESULT CC hk_CreateSwapChainForHwnd(void *f, void *dev, void *hwnd, const void *d1, const void *fs, void *o, void **out)
{
    DWORD me = GetCurrentThreadId(); Dev *d;
    if (g_csc_tid == me || !(d = dev_of(dev))) return o_cschwnd(f, dev, hwnd, d1, fs, o, out);
    g_csc_tid = me; HRESULT r = o_cschwnd(f, d->real, hwnd, d1, fs, o, out); g_csc_tid = 0;
    if (r >= 0 && out && *out) { Sc *s = sc_wrap(d, *out); s->one = 1; *out = s; }
    return r;
}
static int g_factory_hooked;
/* v26k57b (11-28): the slot is held only until the game's screen is in hand. Steam's overlay (and others like it) hooks the same
   table and gives up when a slot already points into another module ('points to another module, skipping hooks' in its log);
   we come after Steam, but an overlay that starts later would meet our pointer. So: when the game's swap chain has presented
   120 frames through us, the slots go back to what they were (only if they still hold ours - a hook laid on top stays). A new
   device later (a restart) takes the slots again, the same way. */
static void **g_fac_vt;
static void unhook_factory(void)
{
    if (!g_fac_held || !g_fac_vt) return;
    g_fac_held = 0; void **vt = g_fac_vt; DWORD old, ign; int b10 = 0, b15 = -1;
    if (VirtualProtect(&vt[10], 8 * 6, 0x04, &old)) {
        if (vt[10] == (void *)hk_CreateSwapChain) { vt[10] = (void *)o_csc; b10 = 1; }
        if (o_cschwnd) { b15 = 0; if (vt[15] == (void *)hk_CreateSwapChainForHwnd) { vt[15] = (void *)o_cschwnd; b15 = 1; } }
        VirtualProtect(&vt[10], 8 * 6, old, &ign);
    }
    char m[220], *q = pstr(m, "factory: the game's screen is in hand - CreateSwapChain (slot 10) "); q = pstr(q, b10 ? "given back" : "kept (another module hooked on top of ours)");
    if (b15 >= 0) { q = pstr(q, ", slot 15 "); q = pstr(q, b15 ? "given back" : "kept (hooked on top)"); } *q = 0; logs(m);
    if (b10 && b15 != 0) g_factory_hooked = 0;   /* still in someone's chain (kept): stays hooked, never laid twice (that would loop) */
}
static void hook_factory(void)
{
    if (g_factory_hooked) return;
    u16 p[600]; UINT n = GetSystemDirectoryW(p, 560); if (!n) return; p[n] = 0; wcat(p, u"\\dxgi.dll");
    HMODULE m = LoadLibraryW(p); if (!m) { logs("factory: system dxgi.dll not loaded"); return; }
    HRESULT (CC *cf1)(const GUID *, void **) = (HRESULT (CC *)(const GUID *, void **))GetProcAddress(m, "CreateDXGIFactory1");
    void *f = 0; if (!cf1 || cf1(&IID_Factory1, &f) < 0 || !f) { logs("factory: CreateDXGIFactory1 failed"); return; }
    void **vt = VT(f); HMODULE owner = 0;
    if (!GetModuleHandleExW(6, vt, &owner) || owner != m) logs("factory: the function table is not in the system dxgi.dll (patched anyway)");
    int has2 = 0; { void *f2 = 0; if (qi(f, &IID_Factory2, &f2) >= 0 && f2) { has2 = VT(f2) == vt; release(f2); } }
    DWORD old, ign;
    if (VirtualProtect(&vt[10], 8 * 6, 0x04, &old)) {
        if (vt[10] != (void *)hk_CreateSwapChain) { o_csc = (f_csc)vt[10]; vt[10] = (void *)hk_CreateSwapChain; }
        if (has2 && vt[15] != (void *)hk_CreateSwapChainForHwnd) { o_cschwnd = (f_cschwnd)vt[15]; vt[15] = (void *)hk_CreateSwapChainForHwnd; }
        VirtualProtect(&vt[10], 8 * 6, old, &ign);
        g_factory_hooked = 1; g_fac_vt = vt; g_fac_held = 1; g_fac_since = n_main_presents;
        HMODULE w10 = 0, w15 = 0; GetModuleHandleExW(6, (void *)o_csc, &w10); if (o_cschwnd) GetModuleHandleExW(6, (void *)o_cschwnd, &w15);
        char msg[200], *q = pstr(msg, "factory: CreateSwapChain (slot 10) "); q = pstr(q, w10 == m ? "was the system's" : "was already hooked by another module - chained");
        q = pstr(q, has2 ? ", CreateSwapChainForHwnd (slot 15) " : ", no Factory2 slots"); if (has2) q = pstr(q, w15 == m ? "was the system's" : "chained"); *q = 0; logs(msg);
    } else logs("factory: the function table could not be written");
    release(f);
}

/* ---- the device: made through SeasonSync.dll (proxy_d3d11) ---- */
typedef HRESULT (CC *f_create)(void *, int, void *, u32, const u32 *, u32, u32, void **, u32 *, void **);
static f_create g_real_create; static HMODULE g_proxy;
static void settings(void);
static void proxy_load(void)
{
    if (g_real_create) return;
    u16 p[700]; p[0] = 0; wcat(p, g_game); wcat(p, u"SeasonSync.dll");
    g_proxy = LoadLibraryW(p);
    if (!g_proxy) { UINT n = GetSystemDirectoryW(p, 560); p[n] = 0; wcat(p, u"\\d3d11.dll"); g_proxy = LoadLibraryW(p); logs("SeasonSync.dll not found - the system d3d11.dll is used directly (no 2D chain, no season rules start)"); }
    else logs("device maker: SeasonSync.dll (it chains d3d11_chain.dll when the 2D mod is there)");
    if (g_proxy) g_real_create = (f_create)GetProcAddress(g_proxy, "D3D11CreateDevice");
}
static Dev *dev_wrap(void *raw)         /* takes over the reference of raw */
{
    void *d1 = 0; if (qi(raw, &IID_Dev[1], &d1) >= 0 && d1) release(raw); else d1 = raw;
    void *u = 0; if (qi(d1, &IID_IUnknown, &u) >= 0 && u) release(u);
    Dev *d = (Dev *)alloc(sizeof(Dev)); mset(d, 0, sizeof(*d)); d->vt = dev_vt; d->real = d1; d->unk = u;
    while (__sync_lock_test_and_set(&g_devlock, 1)) Sleep(0);
    d->n = ++n_dev_wrap; if (g_ndev < 32) g_devs[g_ndev++] = d;
    __sync_lock_release(&g_devlock);
    return d;
}
static volatile DWORD g_create_tid;     /* hooking_quirk_protection for a nested D3D11CreateDevice */
static volatile long g_first_dev, g_ncalls;
static HRESULT create_device(void *caller, const char *what, void *adapter, int type, void *sw, u32 flags, const u32 *fl, u32 nfl, u32 sdk, void **dev, u32 *got, void **ctx)
{
    DWORD me = GetCurrentThreadId();
    if (g_create_tid == me) return g_real_create ? g_real_create(adapter, type, sw, flags, fl, nfl, sdk, dev, got, ctx) : (HRESULT)0x80004005;
    settings();
    long k = __sync_add_and_fetch(&g_ncalls, 1);
    if (!g_real_create) { char m[300], *q = pstr(m, "loading SeasonSync.dll (first graphics call, from "); q = pmod(q, caller); q = pstr(q, under_loader_lock() ? ", inside another DLL's start)" : ")"); *q = 0; logs(m); }
    proxy_load();
    if (!g_real_create) return 0x80004005;
    g_create_tid = me;
    HRESULT r = g_real_create(adapter, type, sw, flags, fl, nfl, sdk, dev, got, ctx);
    g_create_tid = 0;
    if (k <= 16) { char m[300], *q = pstr(m, what); q = pstr(q, " #"); q = pint(q, k); q = pstr(q, " from "); q = pmod(q, caller); q = pstr(q, ": driver "); q = pint(q, type);
        q = pstr(q, ", flags 0x"); q = phex(q, flags, 4); q = pstr(q, dev ? ", device wanted" : ", probe only"); q = pstr(q, " -> 0x"); q = phex(q, (u32)r, 8); *q = 0; logs(m); }
    if (r < 0 || !g_enabled) return r;
    Dev *d = 0;
    if (dev && *dev) {
        d = dev_wrap(*dev); *dev = d;
        if (!__sync_lock_test_and_set(&g_first_dev, 1)) { load_repl(); hook_factory(); }
        else if (!g_factory_hooked) { hook_factory(); if (g_factory_hooked) logs("factory: taken again for a new device, until its screen is in hand"); }
        char m[120], *q = pstr(m, "device #"); q = pint(q, d->n); q = pstr(q, " wrapped"); *q = 0; logs(m);
    }
    if (ctx && *ctx) {
        Ctx *c = ctx_wrap(d, *ctx, 1); *ctx = c;
    }
    return r;
}
EXPORT HRESULT WINAPI D3D11CreateDevice(void *adapter, int type, void *sw, u32 flags, const u32 *fl, u32 nfl, u32 sdk, void **dev, u32 *got, void **ctx)
{
    return create_device(__builtin_return_address(0), "D3D11CreateDevice", adapter, type, sw, flags, fl, nfl, sdk, dev, got, ctx);
}
/* D3D11CreateDeviceAndSwapChain: as 3DMigoto does it - the device, then the swap chain through the factory (wrapped once, the same way) */
EXPORT HRESULT WINAPI D3D11CreateDeviceAndSwapChain(void *adapter, int type, void *sw, u32 flags, const u32 *fl, u32 nfl, u32 sdk, void *scdesc, void **psc, void **dev, u32 *got, void **ctx)
{
    void *d = 0; HRESULT r = create_device(__builtin_return_address(0), "D3D11CreateDeviceAndSwapChain", adapter, type, sw, flags, fl, nfl, sdk, &d, got, ctx);
    if (r < 0) return r;
    if (psc && d) {
        void *xd = 0, *ad = 0, *fac = 0; HRESULT s = 0x80004005; *psc = 0;
        if (qi(d, &IID_DXGIDevice, &xd) >= 0 && xd) {
            if (((HRESULT (CC *)(void *, const GUID *, void **))VT(xd)[6])(xd, &IID_Adapter, &ad) >= 0 && ad) {
                if (((HRESULT (CC *)(void *, const GUID *, void **))VT(ad)[6])(ad, &IID_Factory, &fac) >= 0 && fac) {
                    s = ((HRESULT (CC *)(void *, void *, void *, void **))VT(fac)[10])(fac, d, scdesc, psc); release(fac); }
                release(ad); }
            release(xd); }
        if (s < 0) { release(d); d = 0; if (ctx && *ctx) { release(*ctx); *ctx = 0; } if (dev) *dev = 0; return s; }
        r = s;
    }
    if (dev) *dev = d; else release(d);
    return r;
}

/* ---- exports for the season DLLs ---- */
EXPORT float *WINAPI SeasonGfx_Params(int *count) { if (count) *count = NPARAM; return g_params; }
EXPORT void WINAPI SeasonGfx_SetDate(int month, int xun) { if (month >= 1 && month <= 12) g_month = month; if (xun >= 0 && xun <= 2) g_xun = xun; }
EXPORT int WINAPI SeasonGfx_Info(int what) { return what == 0 ? 57 : what == 1 ? g_quality : what == 2 ? g_ready : what == 3 ? (int)g_frame : 0; }

/* ---- self-check: written once at frame 300; a notice only for real trouble ---- */
static u16 g_notice[400];
static DWORD WINAPI notice_thread(void *p) { (void)p; MessageBoxW(0, g_notice, u"계절 맵 그래픽 엔진", 0x30 | 0x10000 | 0x40000); return 0; }
static void selfcheck(void)
{
    int nrep = 0, ntrk = 0; for (int i = 0; i < NREPL; i++) nrep += n_repl[i] > 0;
    for (int r = 1; r < R_COUNT; r++) ntrk += n_role_obj[r] > 0;
    int ntex = 0; for (int i = 0; i < NTEXO; i++) ntex += n_texo[i] > 0;
    char m[400], *q = pstr(m, "self-check at frame 300: replaced shaders "); q = pint(q, nrep); q = pstr(q, "/"); q = pint(q, NREPL);
    q = pstr(q, " kinds, roles seen "); q = pint(q, ntrk); q = pstr(q, "/"); q = pint(q, R_COUNT - 1);
    q = pstr(q, ", texture overrides found "); q = pint(q, ntex); q = pstr(q, "/"); q = pint(q, NTEXO);
    q = pstr(q, ", swap chains wrapped "); q = pint(q, n_sc_wrap);
    q = pstr(q, ", direct link "); q = pstr(q, PW(60) == 1.0f ? "on" : "not yet"); *q = 0; logs(m);
    q = pstr(m, "draws by role so far: ground near "); q = pint(q, n_draw_role[R_TNEAR]); q = pstr(q, ", ground far "); q = pint(q, n_draw_role[R_TFAR]);
    q = pstr(q, ", trees "); q = pint(q, n_draw_role[R_TREE]); q = pstr(q, ", tree shadows "); q = pint(q, n_draw_role[R_TREESH]);
    q = pstr(q, ", light pass "); q = pint(q, n_draw_role[R_LIT] + n_draw_role[R_LITB]); q = pstr(q, ", water "); q = pint(q, n_draw_role[R_WATER]);
    q = pstr(q, ", map objects "); q = pint(q, n_draw_role[R_MAPOBJ]); q = pstr(q, " (skipped "); q = pint(q, n_skip); q = pstr(q, "), territory "); q = pint(q, n_draw_role[R_TERR]);
    q = pstr(q, ", rain passes "); q = pint(q, n_rain); q = pstr(q, ", drop passes "); q = pint(q, n_drops); *q = 0; logs(m);
    /* other mods that changed our objects' tables (map expansion copies, Present hooks): said so the log shows who is chained */
    if (g_sc) { void **v = VT(g_sc); if (v != sc_vt) logs("our swap chain uses a copy of its function table (another mod - e.g. the map expansion helper)");
        void **t = v; for (int k = 8; k <= 22; k += 14) { void *fn = t[k]; void *mine = k == 8 ? (void *)sc_Present : (void *)sc_Present1;
            if (fn != mine) { HMODULE who = 0; u16 nm[300]; char b[300], *z = pstr(b, "Present slot "); z = pint(z, k); z = pstr(z, " is hooked by ");
                if (GetModuleHandleExW(6, fn, &who) && GetModuleFileNameW(who, nm, 290)) { int n = wlen(nm), s0 = 0; for (int i = 0; i < n; i++) if (nm[i] == '\\') s0 = i + 1; for (int i = s0; i < n && z < b + 280; i++) *z++ = nm[i] < 128 ? (char)nm[i] : '?'; }
                else z = pstr(z, "(unknown)"); z = pstr(z, " (chained, ours runs inside)"); *z = 0; logs(b); } } }
    if (g_imm) { void **v = VT(g_imm); if (v != ctx_vt) logs("our context uses a copy of its function table (another mod - e.g. the map expansion helper)"); }
    /* a notice only for what stops season pictures for sure (files missing, list or swap chain not made); shaders the game has not
       made yet by frame 300 are only logged */
    int nres = 0; for (int i = 2; i < 20; i++) nres += g_res[i] != 0;
    int nfile = 0; for (int i = 0; i < NREPL; i++) nfile += g_repl_code[i] != 0;
    int ncs = (g_ps_rain[0] != 0) + (g_ps_rain[1] != 0) + (g_ps_drops[0] != 0) + (g_ps_drops[1] != 0) + (g_vs_drops[0] != 0) + (g_vs_drops[1] != 0);
    int ok = g_ini_srv && n_sc_wrap && nres == 17 && nfile == NREPL && ncs == 6;
    char a[200], *z = pstr(a, "SGX57 L"); z = pint(z, g_ini_srv != 0); z = pstr(z, " T"); z = pint(z, nres); z = pstr(z, "/17 R"); z = pint(z, nfile);
    z = pstr(z, "/8 C"); z = pint(z, ncs); z = pstr(z, "/6 P"); z = pint(z, n_sc_wrap > 0); z = pstr(z, " Q"); z = pint(z, g_quality); *z = 0;
    { char b[240], *y = pstr(b, ok ? "code " : "TROUBLE - notice shown, code "); y = pstr(y, a); *y = 0; logs(b); }
    if (!ok) {
        static const u16 pre[] = u"계절 맵 그래픽 엔진: 계절 그림에 필요한 것이 일부 빠졌습니다. 게임은 그대로 됩니다.\n설치기에서 '다시 맞추기'를 누르면 고쳐집니다.\n\n코드 ";
        static const u16 post[] = u"\n(자세한 내용: SAN14Mods\\SeasonGfx\\SeasonGfx_log.txt)";
        int i = 0; for (const u16 *s = pre; *s && i < 380; s++) g_notice[i++] = *s;
        for (const char *s = a; *s && i < 380; s++) g_notice[i++] = (u8)*s;
        for (const u16 *s = post; *s && i < 398; s++) g_notice[i++] = *s; g_notice[i] = 0;
        CreateThread(0, 0, notice_thread, 0, 0, 0);
    }
}

/* v26k57b: the map check - the frame-300 check comes at the title screen, before the map's shaders exist; this one is written once,
   300 frames after the ground is first drawn, with the draws of those 300 frames (nothing more is written after it) */
static u32 g_map_frame; static long g_map_base[R_COUNT], g_map_rain, g_map_drops, g_map_skip;
static void mapcheck_tick(void)
{
    if (!g_map_frame) {
        if (n_draw_role[R_TNEAR] + n_draw_role[R_TFAR] == 0) return;
        g_map_frame = g_frame; for (int r = 0; r < R_COUNT; r++) g_map_base[r] = n_draw_role[r]; g_map_rain = n_rain; g_map_drops = n_drops; g_map_skip = n_skip;
        char m[120], *q = pstr(m, "the map shows: ground first drawn at frame "); q = pint(q, (int)g_frame); *q = 0; logs(m); return;
    }
    if (g_frame < g_map_frame + 300) return;
    g_map_done = 1;
    int nrep = 0; for (int i = 0; i < NREPL; i++) nrep += n_repl[i] > 0;
    int ntex = 0; for (int i = 0; i < NTEXO; i++) ntex += n_texo[i] > 0;
    char m[400], *q = pstr(m, "map check (300 frames after the map showed): replaced shaders "); q = pint(q, nrep); q = pstr(q, "/"); q = pint(q, NREPL);
    q = pstr(q, " kinds, texture overrides found "); q = pint(q, ntex); q = pstr(q, "/"); q = pint(q, NTEXO);
    q = pstr(q, ", month "); q = pint(q, g_month); q = pstr(q, " xun "); q = pint(q, g_xun); q = pstr(q, ", direct link "); q = pstr(q, PW(60) == 1.0f ? "on" : "not yet"); *q = 0; logs(m);
#define D(r) (int)(n_draw_role[r] - g_map_base[r])
    q = pstr(m, "draws in those 300 frames: ground near "); q = pint(q, D(R_TNEAR)); q = pstr(q, ", ground far "); q = pint(q, D(R_TFAR));
    q = pstr(q, ", trees "); q = pint(q, D(R_TREE)); q = pstr(q, ", tree shadows "); q = pint(q, D(R_TREESH));
    q = pstr(q, ", light pass "); q = pint(q, D(R_LIT) + D(R_LITB)); q = pstr(q, ", water "); q = pint(q, D(R_WATER));
    q = pstr(q, ", map objects "); q = pint(q, D(R_MAPOBJ)); q = pstr(q, " (skipped "); q = pint(q, (int)(n_skip - g_map_skip)); q = pstr(q, "), territory "); q = pint(q, D(R_TERR));
    q = pstr(q, ", rain passes "); q = pint(q, (int)(n_rain - g_map_rain)); q = pstr(q, ", drop passes "); q = pint(q, (int)(n_drops - g_map_drops)); *q = 0; logs(m);
#undef D
}

/* ---- set-up ---- */
static int g_set;
static void settings(void)
{
    if (g_set) return; g_set = 1;
    u16 d[700]; d[0] = 0; wcat(d, g_game); wcat(d, u"SAN14Mods"); CreateDirectoryW(d, 0); wcat(d, u"\\SeasonGfx"); CreateDirectoryW(d, 0);
    wcpy(g_inipath, d); wcat(g_inipath, u"\\SeasonGfx.ini");
    wcpy(g_statepath, d); wcat(g_statepath, u"\\SeasonGfx_state.ini");
    g_quality = 0;                      /* v26k57b (11-28): the low-spec choice was taken out - always the normal pictures (an old Quality=1 is ignored) */
    g_measure = (int)GetPrivateProfileIntW(u"Gfx", u"Measure", 0, g_inipath) == 1;
    g_enabled = (int)GetPrivateProfileIntW(u"Gfx", u"Enabled", 1, g_inipath) != 0;
    int pm = (int)GetPrivateProfileIntW(u"State", u"Month", 0, g_statepath), px = (int)GetPrivateProfileIntW(u"State", u"Xun", 1, g_statepath);
    if (pm < 1) { u16 up[700]; up[0] = 0; wcat(up, g_game); wcat(up, u"d3dx_user.ini");     /* first start after 3DMigoto: its saved month */
        pm = (int)GetPrivateProfileIntW(u"Constants", u"$month", 0, up); px = (int)GetPrivateProfileIntW(u"Constants", u"$xun", px, up); }
    if (pm >= 1 && pm <= 12 && !g_month) g_month = pm; if (px >= 0 && px <= 2) g_xun = px;
    g_state_month = g_month; g_state_xun = g_xun;
    char m[200], *q = pstr(m, "SeasonGfx settings: month "); q = pint(q, g_month); q = pstr(q, crc_hw ? ", crc hw" : ", crc table");
    q = pstr(q, g_measure ? ", measuring on" : ""); q = pstr(q, g_enabled ? "" : ", season pictures OFF by setting"); *q = 0; logs(m);
}
static void vt_build(void)
{
    for (int i = 0; i < 96; i++) dev_vt[i] = sgx_pass_tab[i];
    for (int i = 0; i < 160; i++) ctx_vt[i] = sgx_pass_tab[i];
    for (int i = 160; i < 176; i++) ctx_vt[i] = sgx_pass_tab[159];
    for (int i = 0; i < 72; i++) sc_vt[i] = sgx_pass_tab[i];
    dev_vt[0] = (void *)dev_QueryInterface; dev_vt[5] = (void *)dev_CreateTexture2D;
    dev_vt[12] = (void *)dev_CreateVertexShader; dev_vt[13] = (void *)dev_CreateGeometryShader; dev_vt[14] = (void *)dev_CreateGeometryShaderWithStreamOutput;
    dev_vt[15] = (void *)dev_CreatePixelShader; dev_vt[16] = (void *)dev_CreateHullShader; dev_vt[17] = (void *)dev_CreateDomainShader;
    dev_vt[27] = (void *)dev_CreateDeferredContext; dev_vt[40] = (void *)dev_GetImmediateContext;
    dev_vt[43] = (void *)dev_GetImmediateContext1; dev_vt[44] = (void *)dev_CreateDeferredContext1;
    ctx_vt[0] = (void *)ctx_QueryInterface; ctx_vt[3] = (void *)ctx_GetDevice;
    ctx_vt[8] = (void *)ctx_PSSetShaderResources; ctx_vt[9] = (void *)ctx_PSSetShader; ctx_vt[11] = (void *)ctx_VSSetShader;
    ctx_vt[12] = (void *)ctx_DrawIndexed; ctx_vt[13] = (void *)ctx_Draw; ctx_vt[20] = (void *)ctx_DrawIndexedInstanced; ctx_vt[21] = (void *)ctx_DrawInstanced;
    ctx_vt[23] = (void *)ctx_GSSetShader; ctx_vt[25] = (void *)ctx_VSSetShaderResources; ctx_vt[31] = (void *)ctx_GSSetShaderResources;
    ctx_vt[38] = (void *)ctx_DrawAuto; ctx_vt[39] = (void *)ctx_DrawIndexedInstancedIndirect; ctx_vt[40] = (void *)ctx_DrawInstancedIndirect;
    ctx_vt[58] = (void *)ctx_ExecuteCommandList; ctx_vt[59] = (void *)ctx_HSSetShaderResources; ctx_vt[60] = (void *)ctx_HSSetShader;
    ctx_vt[63] = (void *)ctx_DSSetShaderResources; ctx_vt[64] = (void *)ctx_DSSetShader; ctx_vt[67] = (void *)ctx_CSSetShaderResources;
    ctx_vt[110] = (void *)ctx_ClearState; ctx_vt[114] = (void *)ctx_FinishCommandList; ctx_vt[131] = (void *)ctx_SwapDeviceContextState;
    sc_vt[0] = (void *)sc_QueryInterface; sc_vt[8] = (void *)sc_Present; sc_vt[13] = (void *)sc_ResizeBuffers; sc_vt[22] = (void *)sc_Present1;
}
static void log_start(void)             /* at the very start: the log (the last run's kept as _prev), the crash note */
{
    u16 d[700]; d[0] = 0; wcat(d, g_game); wcat(d, u"SAN14Mods"); CreateDirectoryW(d, 0); wcat(d, u"\\SeasonGfx"); CreateDirectoryW(d, 0);
    u16 prev[720]; wcpy(prev, d); wcat(prev, u"\\SeasonGfx_log_prev.txt");
    wcpy(g_logpath, d); wcat(g_logpath, u"\\SeasonGfx_log.txt");
    MoveFileExW(g_logpath, prev, 1 /* REPLACE_EXISTING */);
    u16 exe[600]; DWORD n = GetModuleFileNameW(0, exe, 590); exe[n < 590 ? n : 589] = 0;
    char m[300], *q = pstr(m, "engine v26k57b (SeasonGfx) loaded in "); q = pbase(q, exe); q = pstr(q, " (process "); q = pint(q, GetCurrentProcessId()); q = pstr(q, ")"); *q = 0; logs(m);
    AddVectoredExceptionHandler(0, sgx_veh);
}
static void init_once(HMODULE self)
{
    g_self = self;
    u16 p[600]; DWORD n = GetModuleFileNameW(self, p, 560); while (n && p[n - 1] != '\\' && p[n - 1] != '/') n--; p[n] = 0; wcpy(g_game, p);
    log_start();
    QueryPerformanceFrequency(&g_qpf); QueryPerformanceCounter(&g_qpc0); g_tick0 = GetTickCount();
    crc_init(); vt_build();
    PX(60) = 7171.0f;                   /* [Constants] x60 = 7171: the direct-link marker */
}
#ifdef _WIN32
BOOL WINAPI DllMain(HMODULE h, DWORD reason, void *res) { (void)res; if (reason == 1) init_once(h); return 1; }
#else
void sgx_host_init(HMODULE h) { init_once(h); }
#endif
