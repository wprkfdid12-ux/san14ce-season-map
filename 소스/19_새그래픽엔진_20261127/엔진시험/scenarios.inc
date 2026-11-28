/* scenarios for harness.c */
static void *G_dev, *G_ctx, *G_sc, *G_fac;
static FO *G_rt_tex, *G_rtv, *G_dsv_tex, *G_dsv, *G_land_tex, *G_land, *G_cb0, *G_cb_lit, *G_depth, *G_depthB;
static void game_device(void)
{
    /* the probe (FUN_14057e590), then the real device (FUN_1409571d0) */
    u32 lv[2] = { 0xb000, 0xa100 }, got = 0;
    HRESULT r = D3D11CreateDevice(0, 1, 0, 0, lv, 2, 7, 0, &got, 0);
    CHECK(r == 0 && g_probe_calls == 1, "probe passes through (%ld)", (long)r);
    r = D3D11CreateDevice(0, 1, 0, 0, lv, 2, 7, &G_dev, &got, &G_ctx);
    CHECK(r == 0 && G_dev && G_ctx, "device made");
    CHECK(G_dev != (void *)g_rdev && unwrap(G_dev) == g_rdev, "the game holds our device, ours holds the real one");
    CHECK(G_ctx != (void *)g_rctx && unwrap(G_ctx) == g_rctx, "the game holds our context");
}
static void game_swapchain(void)
{
    /* FUN_140951300: device -> IDXGIDevice -> GetAdapter -> GetParent(IDXGIFactory) -> CreateSwapChain -> MakeWindowAssociation */
    void *xd = 0, *ad = 0, *fac = 0;
    CHECK(qi(G_dev, &IID_DXGIDevice, &xd) == 0 && xd == (void *)g_xdev, "QI IDXGIDevice gives the real one (as 3DMigoto)");
    CALL(xd, 7, HRESULT (CC *)(void *, void **), &ad);
    CALL(ad, 6, HRESULT (CC *)(void *, const GUID *, void **), &IID_Factory, &fac);
    G_fac = fac;
    u32 desc[17] = { 2560, 1440 };
    long dref = g_rdev->ref;
    HRESULT r = CALL(fac, 10, HRESULT (CC *)(void *, void *, void *, void **), G_dev, desc, &G_sc);
    CHECK(r == 0 && G_sc, "swap chain made");
    CHECK(g_csc_dev_seen == g_rdev, "the real CreateSwapChain got the real device (unwrapped)");
    CHECK(G_sc && ((FO *)G_sc)->kind != K_SC && unwrap(G_sc)->kind == K_SC, "the game holds our swap chain");
    CHECK(g_res_w == 2560 && g_res_h == 1440, "resolution from the swap chain %ux%u", g_res_w, g_res_h);
    CHECK(g_rdev->ref == dref + 1, "device references: the swap chain holds one (%ld -> %ld)", dref, g_rdev->ref);
    release(xd); release(ad);
    CHECK(!g_dev && !g_ready, "v26k57b: no season resources before the first Present");
    present(G_sc);                      /* the title screen: the device whose swap chain presents is the game's */
    CHECK(g_dev == (Dev *)G_dev && g_ready && ((FO *)g_ini_tex)->dev == g_rdev, "v26k57b: the first Present makes the game's device the season device");
}
static void game_targets(void)
{
    G_rt_tex = tex2(G_dev, 2560, 1440, 28, 0, 0); G_rt_tex->t2.BindFlags = 0x20 | 8;
    CALL(G_dev, 9, HRESULT (CC *)(void *, void *, const void *, void **), G_rt_tex, 0, (void **)&G_rtv);
    G_dsv_tex = tex2(G_dev, 2560, 1440, 44, 0, 0); G_dsv = mk(K_DSV); G_dsv->res = G_dsv_tex;
    void *rt = G_rtv; CALL(G_ctx, 33, void (CC *)(void *, u32, void *const *, void *), 1, &rt, G_dsv);
    VIEWPORT vp = { 0, 0, 2560, 1440, 0, 1 }; CALL(G_ctx, 44, void (CC *)(void *, u32, const VIEWPORT *), 1, &vp);
    G_land_tex = tex2(G_dev, 256, 256, 41, 0, 0); G_land = srv_of(G_dev, G_land_tex);
    G_cb0 = mk(K_BUF); G_cb_lit = mk(K_BUF);
    FO *dt = tex2(G_dev, 2560, 1440, 40, 0, 0); G_depth = srv_of(G_dev, dt); G_depthB = srv_of(G_dev, dt);
}
static void check_qi(void)
{
    void *p = 0;
    CHECK(qi(G_dev, &IID_Dev[0], &p) == 0 && p == G_dev, "device QI Device -> ours"); release(p);
    CHECK(qi(G_dev, &IID_Dev[1], &p) == 0 && p == G_dev, "device QI Device1 -> ours"); release(p);
    CHECK(qi(G_dev, &IID_Dev[2], &p) == 0 && p == (void *)g_rdev, "device QI Device2 -> the real one (as 3DMigoto)"); release(p);
    CHECK(qi(G_dev, &IID_IUnknown, &p) == 0 && p == (void *)g_rdev, "device QI IUnknown -> the real one (as 3DMigoto)"); release(p);
    CHECK(qi(G_ctx, &IID_Ctx[0], &p) == 0 && p == G_ctx, "context QI Context -> ours"); release(p);
    CHECK(qi(G_ctx, &IID_Ctx[1], &p) == 0 && p == G_ctx, "context QI Context1 -> ours"); release(p);
    CHECK(qi(G_ctx, &IID_Ctx[2], &p) == 0 && p == (void *)g_rctx, "context QI Context2 -> real"); release(p);
    void *d = 0; CALL(G_ctx, 3, void (CC *)(void *, void **), &d); CHECK(d == G_dev, "context GetDevice -> our device"); release(d);
    void *c = 0; CALL(G_dev, 40, void (CC *)(void *, void **), &c); CHECK(c == G_ctx, "GetImmediateContext -> our context"); release(c);
    c = 0; CALL(G_dev, 43, void (CC *)(void *, void **), &c); CHECK(c == G_ctx, "GetImmediateContext1 -> our context"); release(c);
    if (G_sc) {
        CHECK(qi(G_sc, &IID_Sc[2], &p) == 0 && p == G_sc, "swap chain QI SwapChain -> ours"); release(p);
        CHECK(qi(G_sc, &IID_Sc[3], &p) == 0 && p == G_sc, "swap chain QI SwapChain1 -> ours"); release(p);
        CHECK(qi(G_sc, &IID_IUnknown, &p) == 0 && p == G_sc, "swap chain QI IUnknown -> ours (same object)"); release(p);
        p = (void *)1; CHECK(qi(G_sc, &IID_Sc[4], &p) == (HRESULT)0x80004002 && !p, "swap chain QI SwapChain2 refused (as 3DMigoto)");
        CALL(G_sc, 7, HRESULT (CC *)(void *, const GUID *, void **), &IID_Dev[0], &p); CHECK(p == (void *)g_rdev, "swap chain GetDevice -> the real device (as 3DMigoto)"); release(p);
    }
}
static void check_resources(void)
{
    CHECK(g_ready && g_ini_srv, "IniParams made");
    FO *it = (FO *)g_ini_tex;
    CHECK(it->kind == K_TEX1 && it->t1.Width == 7460 && it->t1.Format == 2 && it->t1.Usage == 2 && it->t1.CPUAccessFlags == 0x10000, "IniParams: Texture1D 7460 x R32G32B32A32_FLOAT dynamic");
    CHECK(((FO *)g_ini_srv)->vdim == 2, "IniParams view: TEXTURE1D");
    static const struct { int slot; const char *f; u32 fmt, w, mips, arr; } E[] = {
        { 102, "season_relief.dds", 28, 1024, 11, 1 }, { 103, "season_tags.dds", 28, 512, 1, 1 }, { 104, "season_rock3.dds", 28, 1024, 11, 1 }, { 105, "season_rock2.dds", 28, 1024, 11, 1 },
        { 106, "season_flood.dds", 28, 1024, 11, 1 }, { 107, "season_hazard.dds", 28, 512, 1, 1 }, { 108, "season_zone.dds", 28, 512, 1, 1 }, { 109, "season_climate.dds", 10, 128, 1, 13 },
        { 111, "season_snow.dds", 71, 1024, 9, 1 }, { 112, "season_veg.dds", 71, 1024, 9, 1 }, { 113, "season_freeze.dds", 28, 2048, 1, 1 }, { 114, "season_rockregion.dds", 28, 256, 1, 1 },
        { 115, "season_rock.dds", 28, 1024, 11, 1 }, { 116, "season_rocklayer.dds", 28, 256, 1, 1 }, { 117, "season_ground.dds", 71, 1024, 9, 18 }, { 118, "season_soil.dds", 28, 256, 1, 1 },
        { 119, "season_forest.dds", 28, 1024, 1, 1 } };
    for (unsigned i = 0; i < sizeof(E) / sizeof(E[0]); i++) {
        FO *v = (FO *)g_res[E[i].slot - 100]; FO *t = v ? v->res : 0;
        CHECK(v && t && t->t2.Format == E[i].fmt && t->t2.Width == E[i].w && t->t2.MipLevels == E[i].mips && t->t2.ArraySize == E[i].arr && t->t2.BindFlags == 8 && t->t2.Usage == 0,
              "%s: fmt %u %ux%u mips %u arr %u", E[i].f, t ? t->t2.Format : 0, t ? t->t2.Width : 0, t ? t->t2.Height : 0, t ? t->t2.MipLevels : 0, t ? t->t2.ArraySize : 0);
        CHECK(v && v->vdim == (E[i].arr > 1 ? 5u : 4u) && v->vfmt == E[i].fmt, "%s view", E[i].f);
        CHECK(t && t->ref == 1, "%s: only the view holds the texture (%ld)", E[i].f, t ? t->ref : -1);
    }
    BLEND_DESC *bd = (BLEND_DESC *)((FO *)g_bs_rain)->desc;
    int ok = !bd->AlphaToCoverageEnable && !bd->IndependentBlendEnable;
    for (int i = 0; i < 8; i++) ok &= bd->rt[i].BlendEnable == 1 && bd->rt[i].SrcBlend == 5 && bd->rt[i].DestBlend == 6 && bd->rt[i].BlendOp == 1 && bd->rt[i].SrcBlendAlpha == 1 && bd->rt[i].DestBlendAlpha == 2 && bd->rt[i].BlendOpAlpha == 1 && bd->rt[i].WriteMask == 7;
    CHECK(ok, "rain blend = ADD SRC_ALPHA INV_SRC_ALPHA, alpha ADD ZERO ONE, mask 7, all 8 targets");
    DS_DESC *a = (DS_DESC *)((FO *)g_ds_rain)->desc, *b = (DS_DESC *)((FO *)g_ds_drops)->desc;
    CHECK(!a->DepthEnable && a->DepthWriteMask == 1 && a->DepthFunc == 2 && !a->StencilEnable && a->ReadMask == 0xff && a->WriteMask == 0xff && a->front.FailOp == 1 && a->front.PassOp == 1 && a->back.DepthFailOp == 1 && a->front.Func == 0, "rain depth: off");
    CHECK(b->DepthEnable && b->DepthWriteMask == 0 && b->DepthFunc == 7 && !b->StencilEnable, "drops depth: test GREATER_EQUAL, no write");
    RS_DESC *rs = (RS_DESC *)((FO *)g_rs_rain)->desc;
    CHECK(rs->FillMode == 3 && rs->CullMode == 1 && rs->DepthClip == 1 && !rs->Scissor && !rs->FrontCCW, "rain rasterizer: solid, cull none, depth clip");
    u32 n; u8 *f;
    f = file_bytes("ShaderFixes/SeasonRain.ps_5_0.8000.bin", &n); CHECK(f && ((FO *)g_ps_rain[0])->len == n && !memcmp(((FO *)g_ps_rain[0])->code, f, n), "rain shader = the shipped bin");
    f = file_bytes("ShaderFixes/SeasonRainDropsB.vs_5_0.8000.bin", &n); CHECK(f && ((FO *)g_vs_drops[1])->len == n && !memcmp(((FO *)g_vs_drops[1])->code, f, n), "drops B vertex shader = the shipped bin");
}
static void check_shaders(void)
{
    for (int i = 0; i < NREPL; i++) {
        FO *s = (FO *)shader(G_dev, REPL_TAB[i].vs ? 0 : 4, REPL_TAB[i].hash);
        char nm[80]; sprintf(nm, "ShaderFixes/%016llx-%s_replace%s.bin", (unsigned long long)REPL_TAB[i].hash, REPL_TAB[i].vs ? "vs" : "ps", g_repl_low[i] ? "_low" : "");
        u32 n = 0; u8 *f = file_bytes(nm, &n);
        CHECK(f && s->len == n && !memcmp(s->code, f, n), "%016llx: the device got %s (%u bytes)", (unsigned long long)REPL_TAB[i].hash, nm, n);
    }
    FO *s = (FO *)shader(G_dev, 4, 0x1234567812345678ULL);
    CHECK(s->len == 16 && !memcmp(s->code, "TEST", 4), "other shaders: the game's own code");
    /* a replacement hash created as the wrong stage is not replaced */
    s = (FO *)shader(G_dev, 0, 0xd3e1f71e809bac74ULL);
    CHECK(s->len == 16, "a pixel replacement is not used for a vertex shader");
    /* the real hash function: 3DMigoto fnv_64_buf (offset 0) */
    u8 code[5] = { 'D', 'X', 'B', 'C', 1 }; u64 h = 0; for (int i = 0; i < 5; i++) { h *= 0x100000001b3ULL; h ^= code[i]; }
    CHECK(fnv64(code, 5) == h, "shader hash = FNV-1 64 with offset 0");
}
static void check_texhash(void)
{
    /* engine hash vs. an independent CRC32C (bitwise) of the 3DMigoto steps */
    u8 data[1024]; for (int i = 0; i < 1024; i++) data[i] = (u8)(i * 7 + 3);
    TEX2D_DESC d = { 16, 16, 1, 1, 28, 1, 0, 0, 8, 0, 0 }; SUBRES s = { data, 64, 1024 };
    CHECK(tex_hash(&d, &s) == hash_ref_rgba16(data, 0, 0), "RGBA 16x16: v1.2.1 length (256 bytes) then the description");
    CHECK(crc32c(0, data, 1000) == crc_ref(0, data, 1000) && crc32c(77, data, 13) == crc_ref(77, data, 13), "crc32c = the CRC32C 3DMigoto uses");
    /* BC1 64x64: W*H*A = 4096 > padded 64*64/16*8 = 2048 -> the per-row walk (16 rows of 128 bytes, pitch 128) */
    TEX2D_DESC b = { 64, 64, 1, 1, 71, 1, 0, 0, 8, 0, 0 }; u8 bc[2048]; for (int i = 0; i < 2048; i++) bc[i] = (u8)(i ^ 0x5a);
    SUBRES bs = { bc, 128, 2048 }; u32 h = 0; for (int r = 0; r < 16; r++) h = crc_ref(h, bc + r * 128, 128); h = crc_ref(h, (const u8 *)&b, 44);
    CHECK(tex_hash(&b, &bs) == h, "BC1: the v1.2.11 row walk");
    /* padded rows: RGBA 30x8 with pitch 128: W*H*A = 240 <= 1024 -> 240 bytes straight */
    TEX2D_DESC p = { 30, 8, 1, 1, 28, 1, 0, 0, 8, 0, 0 }; SUBRES ps = { data, 128, 1024 };
    CHECK(tex_hash(&p, &ps) == crc_ref(crc_ref(0, data, 240), (const u8 *)&p, 44), "RGBA padded: 240 bytes");
    /* no initial data: the description alone */
    CHECK(tex_hash(&p, 0) == crc_ref(0, (const u8 *)&p, 44), "no data: the description alone");
    /* screen-sized: 'SRES' (swap chain 2560x1440) */
    TEX2D_DESC q = { 2560, 1440, 1, 1, 28, 1, 0, 0, 8, 0, 0 }, q2 = q; q2.Width = q2.Height = 0x53524553u;
    CHECK(tex_hash(&q, 0) == crc_ref(0, (const u8 *)&q2, 44), "screen-sized texture hashes as SRES");
}
static FO *forged_tex(u32 target) { u8 *data = calloc(1, 1024); for (int i = 0; i < 252; i++) data[i] = (u8)(i * 13 + target); forge(data, target); FO *t = tex2(G_dev, 16, 16, 28, data, 64); return t; }
static void check_texture_overrides(FO **leaf, FO **rock, FO **plain)
{
    FO *t = forged_tex(0x36c7be5e); u32 act = 0, sz = 4;
    CHECK(f_GetPD(t, &GUID_SGX, &sz, &act) == 0 && (act & 0xff) == 2, "leaves texture (36c7be5e) marked: ps-cb13 = vs-cb0");
    *leaf = srv_of(G_dev, t);
    t = forged_tex(0xa59297a9); sz = 4; act = 0;
    CHECK(f_GetPD(t, &GUID_SGX, &sz, &act) == 0 && (act & 0xff) == 1, "rock texture (a59297a9) marked: skip");
    *rock = srv_of(G_dev, t);
    t = forged_tex(0x11112222); sz = 4; CHECK(f_GetPD(t, &GUID_SGX, &sz, &act) != 0, "other texture: not marked");
    *plain = srv_of(G_dev, t);
}
static int draws_since(int n0) { return g_ndraws - n0; }
static void scen_terrain(void)
{
    void *vs = shader(G_dev, 0, 0x7777000000000001ULL), *ps = shader(G_dev, 4, 0xd3e1f71e809bac74ULL);
    vs_set(G_ctx, vs); ps_set(G_ctx, ps); vs_srv(G_ctx, 8, G_land); vs_cb(G_ctx, 0, G_cb0);
    int n0 = g_ndraws, up0 = g_ini_uploads; long lref = G_land->ref;
    drawi(G_ctx, 300);
    CHECK(draws_since(n0) == 1, "terrain: one draw");
    DR *d = &g_draws[g_ndraws - 1]; int ok = 1;
    for (int s = 102; s <= 119; s++) if (s != 110) ok &= d->st.srv[4][s] == (FO *)g_res[s - 100];
    CHECK(ok, "terrain: ps-t102..119 = the season pictures");
    CHECK(d->st.srv[4][110] == G_land, "terrain: ps-t110 = vs-t8");
    CHECK(d->st.uav[5] && d->st.uav[5] == (FO *)g_cache_uav, "terrain: ps-u5 = the cache");
    FO *cache = d->st.uav[5] ? d->st.uav[5]->res : 0;
    CHECK(cache && cache->t2.Width == 2560 && cache->t2.Height == 1440 && cache->t2.ArraySize == 8 && cache->t2.Format == 42 && cache->t2.BindFlags == (0x80 | 8), "terrain: cache = R32_UINT x8 at the swap chain size");
    CHECK(((FO *)g_cache_uav)->vdim == 5 && ((u32 *)((FO *)g_cache_uav)->desc)[4] == 8, "cache view: TEXTURE2DARRAY, 8 layers");
    CHECK(d->st.cb[4][13] == G_cb0, "terrain: ps-cb13 = vs-cb0");
    CHECK(d->st.srv[4][120] == (FO *)g_ini_srv, "terrain: t120 = IniParams");
    CHECK(PZ(0) == 2560 && PW(0) == 1440, "terrain: z0/w0 = the target size");
    CHECK(g_ini_uploads == up0 + 1 && g_ini_seen[2] == 2560, "terrain: the new size uploaded before the draw");
    CS *cs = g_rctx->cs;
    CHECK(!cs->uav[5] && !cs->cb[4][13], "terrain post: u5 and cb13 let go");
    CHECK(cs->srv[4][102] == (FO *)g_res[2] && cs->srv[4][119] == (FO *)g_res[19], "terrain post: the pictures stay bound");
    CHECK(g_land_ref == (void *)G_land && G_land->ref == lref + 2, "LandHeight = reference vs-t8 (one reference held, ps-t110 holds the other)");
    up0 = g_ini_uploads; drawi(G_ctx, 300);
    CHECK(g_ini_uploads == up0, "terrain again: same size, no upload");
    /* far ground the same way */
    void *psf = shader(G_dev, 4, 0x9addb6cb884c7a7cULL); ps_set(G_ctx, psf); n0 = g_ndraws; drawi(G_ctx, 100);
    CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.uav[5] == (FO *)g_cache_uav && g_draws[g_ndraws - 1].st.srv[4][117] == (FO *)g_res[17], "far ground: the same binds");
    /* y98 = 1: the test build's full let-go */
    PY(98) = 1; drawi(G_ctx, 10); PY(98) = 0;
    CHECK(!cs->srv[4][102] && !cs->srv[4][119] && cs->srv[4][113] == (FO *)g_res[13] && cs->srv[4][108] == (FO *)g_res[8], "y98 = 1: GroundUnbind (113/117/108/109 kept)");
    ps_set(G_ctx, 0); vs_set(G_ctx, 0);
}
static void scen_trees(FO *leaf, FO *rock, FO *plain)
{
    for (int pass = 0; pass < 2; pass++) {
        /* pass 0: the tree hash as the pixel shader, pass 1: as the vertex shader (3DMigoto checks every stage) */
        void *tree = shader(G_dev, pass ? 0 : 4, 0xbf4150d0b82682ceULL), *other = shader(G_dev, pass ? 4 : 0, 0x7777000000000002ULL);
        if (pass) { vs_set(G_ctx, tree); ps_set(G_ctx, other); } else { vs_set(G_ctx, other); ps_set(G_ctx, tree); }
        FO *cb = mk(K_BUF); vs_cb(G_ctx, 0, cb);
        PZ(0) = 5; PW(0) = 5;
        ps_srv(G_ctx, 0, leaf); int n0 = g_ndraws; drawi(G_ctx, 60);
        CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.cb[4][13] == cb, "tree (%s) with leaves: ps-cb13 = vs-cb0", pass ? "VS" : "PS");
        CHECK(g_draws[g_ndraws - 1].st.srv[4][108] == (FO *)g_res[8] && g_draws[g_ndraws - 1].st.srv[4][109] == (FO *)g_res[9], "tree: t108 city, t109 climate");
        CHECK(PZ(0) == 2560 && PW(0) == 1440, "tree: z0/w0 = the target size");
        CHECK(!g_rctx->cs->cb[4][13], "tree post: cb13 = null");
        ps_srv(G_ctx, 0, plain); n0 = g_ndraws; drawi(G_ctx, 60);
        CHECK(draws_since(n0) == 1 && !g_draws[g_ndraws - 1].st.cb[4][13], "tree, other texture: no cb13");
        ps_srv(G_ctx, 0, rock); n0 = g_ndraws; PZ(0) = 7; drawi(G_ctx, 60);
        CHECK(draws_since(n0) == 0, "tree, rock texture: skipped");
        CHECK(PZ(0) == 2560, "tree skipped: its other commands still ran");
        void *shadow = shader(G_dev, pass ? 0 : 4, 0x53cdc12b407e93ebULL);
        if (pass) vs_set(G_ctx, shadow); else ps_set(G_ctx, shadow);
        ps_srv(G_ctx, 0, leaf); PZ(0) = 9; n0 = g_ndraws; drawi(G_ctx, 60);
        CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.cb[4][13] == cb && PZ(0) == 9, "tree shadow: cb13 from the leaves, no z/w");
        vs_set(G_ctx, 0); ps_set(G_ctx, 0); ps_srv(G_ctx, 0, 0); vs_cb(G_ctx, 0, 0);
    }
}
static void scen_mapobj(FO *rock, FO *plain)
{
    void *ps = shader(G_dev, 4, 0x21b20d4947ce454fULL); ps_set(G_ctx, ps);
    ps_srv(G_ctx, 0, rock); int n0 = g_ndraws; drawi(G_ctx, 30); CHECK(draws_since(n0) == 0, "map objects: rock sculpture skipped");
    ps_srv(G_ctx, 0, plain); n0 = g_ndraws; drawi(G_ctx, 30); CHECK(draws_since(n0) == 1, "map objects: others drawn");
    ps_srv(G_ctx, 0, 0); n0 = g_ndraws; drawi(G_ctx, 30); CHECK(draws_since(n0) == 1, "map objects: no texture drawn");
    ps_set(G_ctx, 0);
}
static int same_state(CS *a, CS *b, const char **what)
{
    for (int st = 0; st < 6; st++) if (a->sh[st] != b->sh[st]) { *what = "shader"; return 0; }
    if (a->blend != b->blend || memcmp(a->bf, b->bf, 16) || a->smask != b->smask) { *what = "blend"; return 0; }
    if (a->dss != b->dss || a->sref != b->sref) { *what = "depth"; return 0; }
    if (a->rs != b->rs) { *what = "raster"; return 0; }
    if (a->topo != b->topo) { *what = "topology"; return 0; }
    if (a->nvp != b->nvp || memcmp(a->vp, b->vp, a->nvp * sizeof(VIEWPORT))) { *what = "viewports"; return 0; }
    for (int i = 0; i < 8; i++) if (a->rtv[i] != b->rtv[i] || a->uav[i] != b->uav[i]) { *what = "targets"; return 0; }
    if (a->dsv != b->dsv) { *what = "dsv"; return 0; }
    for (int st = 0; st < 6; st++) for (int i = 0; i < 128; i++) if (a->srv[st][i] != b->srv[st][i]) { *what = "srv"; return 0; }
    for (int st = 0; st < 6; st++) for (int i = 0; i < 14; i++) if (a->cb[st][i] != b->cb[st][i]) { *what = "cb"; return 0; }
    return 1;
}
static void scen_lit(int B)
{
    void *vs = shader(G_dev, 0, 0x7777000000000003ULL), *ps = shader(G_dev, 4, B ? 0x6642ae48461b1425ULL : 0x70b6fa39daa0880eULL);
    vs_set(G_ctx, vs); ps_set(G_ctx, ps);
    ps_srv(G_ctx, B ? 5 : 4, B ? G_depthB : G_depth); ps_cb(G_ctx, 0, G_cb_lit);
    FO *gb = mk(K_BLEND), *gd = mk(K_DSS), *gr = mk(K_RS); float bf[4] = { 1, 2, 3, 4 };
    CALL(G_ctx, 35, void (CC *)(void *, void *, const float *, u32), gb, bf, 0xff00ff); CALL(G_ctx, 36, void (CC *)(void *, void *, u32), gd, 3);
    CALL(G_ctx, 43, void (CC *)(void *, void *), gr); CALL(G_ctx, 24, void (CC *)(void *, u32), 5);
    VIEWPORT vp2[2] = { { 0, 0, 2560, 1440, 0, 1 }, { 1, 2, 3, 4, 0, 1 } }; CALL(G_ctx, 44, void (CC *)(void *, u32, const VIEWPORT *), 2, vp2);
    for (int level = 0; level < 3; level++) {
        PY(100) = level == 0 ? 0.0f : level == 1 ? 2.0f : 3.0f; PY(97) = 1.0f;
        CS before = *g_rctx->cs; long psref = ((FO *)ps)->ref, rtref = G_rtv->ref;
        float x96 = PX(96), y96 = PY(96); int n0 = g_ndraws, c0 = g_copies;
        draw(G_ctx, 3);
        int want = level == 0 ? 1 : level == 1 ? 2 : 3;
        CHECK(draws_since(n0) == want, "lit%s y100=%g: %d draws (got %d)", B ? "B" : "", PY(100), want, draws_since(n0));
        CHECK(PX(96) == x96 + 1 && PY(96) == y96 + (level ? 1 : 0), "lit: x96 / y96 counted");
        if (level) {
            CHECK(g_copies == c0 + 1 && g_copy_src == G_rt_tex && g_copy_dst == (FO *)g_scene_tex, "lit: Scene = copy o0");
            FO *sc = (FO *)g_scene_tex; CHECK(sc && sc->t2.Width == 2560 && sc->t2.Format == 28 && sc->t2.BindFlags == 8, "scene copy texture");
            DR *r = &g_draws[g_ndraws - 1];
            CHECK(r->kind == 13 && r->a == 3 && r->st.sh[4] == (FO *)g_ps_rain[B] && r->st.sh[0] == (FO *)vs, "rain: PS = SeasonRain%s, VS = the game's", B ? "B" : "");
            CHECK(r->st.blend == (FO *)g_bs_rain && r->st.dss == (FO *)g_ds_rain && r->st.rs == (FO *)g_rs_rain && r->st.topo == 5 && r->st.sref == 0, "rain: its states, topology inherited");
            CHECK(r->st.srv[4][101] == (FO *)g_scene_srv && r->st.bf[0] == 0 && r->st.smask == 0xffffffffu, "rain: ps-t101 = Scene, factor 0, mask all");
            CHECK(r->st.rtv[0] == G_rtv && r->st.dsv == G_dsv && r->st.nvp == 2, "rain: the game's targets and viewports");
            if (level == 2) {
                DR *q = &g_draws[g_ndraws - 2];
                CHECK(q->kind == 13 && q->a == g_drops_count && q->st.sh[0] == (FO *)g_vs_drops[B] && q->st.sh[4] == (FO *)g_ps_drops[B], "drops: %u vertices, SeasonRainDrops%s", q->a, B ? "B" : "");
                CHECK(q->st.topo == 4 && q->st.dss == (FO *)g_ds_drops && q->st.blend == (FO *)g_bs_rain, "drops: triangle list, depth test");
                CHECK(q->st.srv[0][B ? 5 : 4] == (B ? G_depthB : G_depth) && q->st.cb[0][13] == G_cb_lit && q->st.srv[4][101] == (FO *)g_scene_srv, "drops: vs-t%d = ps-t%d, vs-cb13 = ps-cb0, ps-t101 = Scene", B ? 5 : 4, B ? 5 : 4);
                CHECK(g_draws[g_ndraws - 3].st.sh[4] == (FO *)ps, "the game's light pass first");
            }
        }
        const char *what = "";
        CHECK(same_state(&before, g_rctx->cs, &what), "lit: the game's state is back after the passes (%s differs)", what);
        CHECK(((FO *)ps)->ref == psref && G_rtv->ref == rtref, "lit: references unchanged");
    }
    PY(97) = 0.0f; PY(100) = 3.0f; int n0 = g_ndraws; draw(G_ctx, 3); CHECK(draws_since(n0) == 1, "lit: no rain anywhere (y97 = 0): nothing added");
    PY(100) = 0; vs_set(G_ctx, 0); ps_set(G_ctx, 0);
}
static void scen_water(void)
{
    void *ps = shader(G_dev, 4, 0x425be6c323067e73ULL); ps_set(G_ctx, ps);
    CS *cs = g_rctx->cs; ps_srv(G_ctx, 113, 0); ps_srv(G_ctx, 100, 0);
    present(G_sc);
    drawi(G_ctx, 10);
    CHECK(cs->srv[4][113] == (FO *)g_res[13] && cs->srv[4][108] == (FO *)g_res[8] && cs->srv[4][109] == (FO *)g_res[9] && cs->srv[4][117] == (FO *)g_res[17] && cs->srv[4][100] == G_land, "water: pictures + t100 = LandHeight");
    ps_srv(G_ctx, 113, 0); drawi(G_ctx, 10);
    CHECK(!cs->srv[4][113], "water: once a frame ($wbind != x100)");
    present(G_sc); drawi(G_ctx, 10);
    CHECK(cs->srv[4][113] == (FO *)g_res[13], "water: again in the next frame");
    ps_set(G_ctx, 0);
}
static void scen_territory(void)
{
    void *ps = shader(G_dev, 4, 0x48bed74946919969ULL); ps_set(G_ctx, ps);
    int n0 = g_ndraws; drawi(G_ctx, 10);
    CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.srv[4][119] == (FO *)g_res[19] && !g_rctx->cs->srv[4][119], "territory: t119 = forest during the draw, null after");
    ps_set(G_ctx, 0);
}
static void scen_present(void)
{
    SeasonGfx_SetDate(5, 2); PX(61) = 1234.0f; g_fake_tick += 2500;
    float x100 = PX(100); int u0 = g_ini_uploads, p0 = g_real_presents;
    present(G_sc);
    CHECK(g_real_presents == p0 + 1, "present passed on");
    CHECK(PX(100) == x100 + 1 && PX(0) == 5 && PY(0) == 1 && PX(1) == 2 && PY(60) == 1235.0f && PX(60) == 7171.0f, "present: x100+1, month 5, ten-day 2, echo 1235, marker 7171");
    float t = (float)(g_fake_tick - g_tick0) / 1000.0f;
    CHECK(PZ(1) == t && PY(2) == t, "present: time = (now - start) / 1000 (%g)", t);
    CHECK(g_ini_uploads == u0 + 1 && !memcmp(g_ini_seen, g_params, sizeof(g_params)), "present: the whole list uploaded");
    CALL(G_sc, 8, HRESULT (CC *)(void *, u32, u32), 0, 1);      /* DXGI_PRESENT_TEST */
    CHECK(PX(100) == x100 + 1, "test present: no frame counted");
    SeasonGfx_SetDate(-1, 0); CHECK(g_month == 5 && g_xun == 0, "SetDate -1 keeps the month");
    int n = 0; float *L = SeasonGfx_Params(&n); CHECK(L == g_params && n == 7460 && L[240] == 7171.0f, "SeasonGfx_Params: the list, 7460 entries, marker at L[240]");
}
static void scen_pin(void)
{
    void *arr[30] = { 0 }; FO *x = mk(K_SRV); arr[25] = x; arr[0] = x;
    CALL(G_ctx, 8, t_set3, 95, 30, arr);
    CHECK(g_rctx->cs->srv[4][120] == (FO *)g_ini_srv && g_rctx->cs->srv[4][95] == x, "t120 stays IniParams when the game's range covers it");
    CALL(G_ctx, 25, t_set3, 120, 1, &arr[1]);
    CHECK(g_rctx->cs->srv[0][120] == (FO *)g_ini_srv, "vs-t120 pinned too");
    CALL(G_ctx, 31, t_set3, 119, 2, &arr[0]); CHECK(g_rctx->cs->srv[3][120] == (FO *)g_ini_srv, "gs-t120 pinned");
    ((void (CC *)(void *))VT(G_ctx)[110])(G_ctx);  /* ClearState */
    int ok = 1; for (int st = 0; st < 6; st++) ok &= g_rctx->cs->srv[st][120] == (FO *)g_ini_srv;
    CHECK(ok, "ClearState: IniParams bound again in all six stages");
    game_targets();
}
static void scen_refcounts(void)
{
    /* the device and context the game holds: our wrappers forward every reference */
    long d0 = g_rdev->ref; addref(G_dev); CHECK(g_rdev->ref == d0 + 1, "device AddRef forwarded"); release(G_dev); CHECK(g_rdev->ref == d0, "device Release forwarded");
    long c0 = g_rctx->ref; for (int i = 0; i < 5; i++) { void *c = 0; CALL(G_dev, 40, void (CC *)(void *, void **), &c); release(c); }
    CHECK(g_rctx->ref == c0, "GetImmediateContext x5 + Release: balanced (%ld -> %ld)", c0, g_rctx->ref);
    long s0 = unwrap(G_sc)->ref; void *p = 0; for (int i = 0; i < 5; i++) { qi(G_sc, &IID_Sc[3], &p); release(p); } CHECK(unwrap(G_sc)->ref == s0, "swap chain QI + Release balanced");
}
static void scen_deferred(void)
{
    void *dc = 0; HRESULT r = CALL(G_dev, 27, HRESULT (CC *)(void *, u32, void **), 0, &dc);
    CHECK(r == 0 && dc && ((FO *)dc)->kind != K_CTX && unwrap(dc)->kind == K_CTX && unwrap(dc)->deferred, "deferred context wrapped");
    void *ps = shader(G_dev, 4, 0x48bed74946919969ULL); ps_set(dc, ps); int n0 = g_ndraws; drawi(dc, 4);
    CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.srv[4][119] == (FO *)g_res[19], "deferred: the role works there too");
    CHECK(unwrap(dc)->cs->srv[4][120] == (FO *)g_ini_srv, "deferred: IniParams bound at creation");
    void *cl = 0; CALL(dc, 114, HRESULT (CC *)(void *, BOOL, void **), 0, &cl);
    CHECK(unwrap(dc)->cs->srv[4][120] == (FO *)g_ini_srv, "FinishCommandList(FALSE): rebound");
    ps_set(G_ctx, ps); CALL(G_ctx, 58, void (CC *)(void *, void *, BOOL), cl, 0);
    CHECK(g_rctx->cs->srv[0][120] == (FO *)g_ini_srv, "ExecuteCommandList(FALSE): rebound");
    n0 = g_ndraws; drawi(G_ctx, 4); CHECK(draws_since(n0) == 1 && !g_draws[g_ndraws - 1].st.srv[4][119], "after ExecuteCommandList(FALSE) the cleared shader has no role");
    release(dc);
}

/* ---- other mods ---- */
static void **me_src_ctx, **me_src_sc, **me_src_fac; static void *me_ctx[160], *me_sc[48], *me_fac[32]; static int me_draws, me_presents, me_csc, ai_presents;
static void CC me_DrawIndexed(void *c, u32 a, u32 b, i32 d) { me_draws++; ((void (CC *)(void *, u32, u32, i32))me_src_ctx[12])(c, a, b, d); }
static HRESULT CC me_Present(void *s, u32 a, u32 f) { me_presents++; return ((HRESULT (CC *)(void *, u32, u32))me_src_sc[8])(s, a, f); }
static HRESULT CC me_CSC(void *f, void *d, void *ds, void **o) { me_csc++; return ((HRESULT (CC *)(void *, void *, void *, void **))me_src_fac[10])(f, d, ds, o); }
static HRESULT (CC *ai_prev)(void *, u32, u32);
static HRESULT CC ai_Present(void *s, u32 a, u32 f) { ai_presents++; return ai_prev(s, a, f); }
static void me_sync_sc(void) { memcpy(me_sc, me_src_sc, sizeof(me_sc)); me_sc[8] = (void *)me_Present; }
static void scen_mods(const char *order)
{
    /* map expansion: the game's CreateDXGIFactory (IAT hook) before the device: the factory's table copied, slot 10 calls the source live */
    void *gfac = 0; fake_cf1(&IID_Factory, &gfac);
    me_src_fac = VT(gfac); memcpy(me_fac, me_src_fac, sizeof(me_fac)); me_fac[10] = (void *)me_CSC; *(void ***)gfac = me_fac;
    game_device();
    /* the integrated patch's loader might come in either order; the swap chain through the hooked factory */
    u32 desc[17] = { 1920, 1080 }; HRESULT r = CALL(gfac, 10, HRESULT (CC *)(void *, void *, void *, void **), G_dev, desc, &G_sc);
    CHECK(r == 0 && me_csc == 1 && unwrap(G_sc)->kind == K_SC && g_csc_dev_seen == g_rdev, "map expansion's factory hook -> ours -> the real one");
    me_src_ctx = VT(G_ctx); memcpy(me_ctx, me_src_ctx, sizeof(me_ctx)); me_ctx[12] = (void *)me_DrawIndexed; *(void ***)G_ctx = me_ctx;
    if (!strcmp(order, "ai-first")) { ai_prev = (HRESULT (CC *)(void *, u32, u32))VT(G_sc)[8]; VT(G_sc)[8] = (void *)ai_Present; }
    me_src_sc = VT(G_sc); me_sync_sc(); *(void ***)G_sc = me_sc;
    if (strcmp(order, "ai-first")) { ai_prev = (HRESULT (CC *)(void *, u32, u32))VT(G_sc)[8]; VT(G_sc)[8] = (void *)ai_Present; }
    CHECK(!g_cache_tex, "v26k57b: nothing made before the first Present");
    present(G_sc);                      /* the title screen through the mods' hooks: the game's device takes the season resources */
    CHECK(g_dev && unwrap(G_dev) == g_rdev && g_ready, "the first Present through the mods' hooks: the game's device is the season device");
    int pr0 = g_real_presents, me0 = me_presents;
    game_targets();
    void *ps = shader(G_dev, 4, 0xd3e1f71e809bac74ULL); ps_set(G_ctx, ps); vs_srv(G_ctx, 8, G_land); vs_cb(G_ctx, 0, G_cb0);
    int n0 = g_ndraws; drawi(G_ctx, 50);
    CHECK(me_draws == 1 && draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.uav[5] == (FO *)g_cache_uav, "map expansion's context copy -> our ground binds");
    FO *cache = (FO *)g_cache_tex; CHECK(cache && cache->t2.Width == 1920, "cache at 1920x1080");
    /* ClearView through Context1 (map expansion [132]) */
    void *c1 = 0; qi(G_ctx, &IID_Ctx[1], &c1); CHECK(c1 == G_ctx, "Context1 is ours");
    CALL(c1, 132, void (CC *)(void *, void *, const float *, const void *, u32), 0, 0, 0, 0); CHECK(g_clearviews == 1, "ClearView passed on"); release(c1);
    float x100 = PX(100);
    for (int i = 0; i < 600; i++) { if (i % 256 == 255) { void *keep = me_sc[8]; me_sync_sc(); (void)keep; } present(G_sc); }
    CHECK(PX(100) == x100 + 600 && g_real_presents == pr0 + 600, "600 presents through the mods' hooks: 600 frames (%g)", PX(100) - x100);
    CHECK(me_presents == me0 + 600, "map expansion saw all (%d)", me_presents - me0);
    /* integrated patch (minimap): Device1 / Context1, its own context state, swap in, draw, swap back */
    void *d1 = 0; qi(G_dev, &IID_Dev[1], &d1); CHECK(d1 == G_dev, "Device1 is ours");
    void *st = 0; u32 lv = 0xb100, ch = 0; CALL(d1, 47, HRESULT (CC *)(void *, u32, const u32 *, u32, u32, const GUID *, u32 *, void **), 0, &lv, 1, 7, &IID_Dev[1], &ch, &st);
    CHECK(st && ((FO *)st)->kind == K_CSTATE, "CreateDeviceContextState passed on");
    void *prev = 0; CALL(G_ctx, 131, void (CC *)(void *, void *, void **), st, &prev);
    CHECK(g_rctx->cs == ((FO *)st)->cs && g_rctx->cs->srv[4][120] == (FO *)g_ini_srv, "its state: IniParams pinned there too (as 3DMigoto)");
    void *fps = shader(G_dev, 4, 0x7777000000000009ULL); ps_set(G_ctx, fps); n0 = g_ndraws; drawi(G_ctx, 6);
    CHECK(draws_since(n0) == 1 && !g_draws[g_ndraws - 1].st.uav[5], "its draw: no season work");
    CALL(G_ctx, 131, void (CC *)(void *, void *, void **), prev, 0);
    n0 = g_ndraws; drawi(G_ctx, 50);
    CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.uav[5] == (FO *)g_cache_uav, "swapped back: the game's ground shader keeps its role");
    release(d1);
}

/* ---- replay of the map expansion's record of 40,000 real calls (thread t50580) ---- */
typedef struct { u64 key; void *obj; } KV;
static KV kv_sh[4096]; static int n_sh;
static void *rp_obj(u64 key, int st, void *dev, u64 role_hash)
{
    if (!key) return 0;
    for (int i = 0; i < n_sh; i++) if (kv_sh[i].key == (key ^ (u64)st << 60)) return kv_sh[i].obj;
    void *o = shader(dev, st, role_hash ? role_hash : (0x5500000000000000ULL | key)); kv_sh[n_sh].key = key ^ (u64)st << 60; kv_sh[n_sh++].obj = o; return o;
}
static FO *rp_view(u64 key) { static KV v[4096]; static int n; if (!key) return 0; for (int i = 0; i < n; i++) if (v[i].key == key) return v[i].obj; FO *t = tex2(G_dev, 2560, 1440, 28, 0, 0); FO *r = mk(K_RTV); r->res = t; r->vdim = 4; v[n].key = key; v[n++].obj = r; return r; }
static int replay(const char *path, void *ctx, void *dev, int roles, u64 *sig)
{
    FILE *f = fopen(path, "r"); if (!f) { printf("  no record %s\n", path); return 0; }
    char line[200]; int nd = 0; u64 h = 1469598103934665603ULL; FO *rt[8] = { 0 }; u32 nrt = 0;
    static const u64 PS_ROLE[6] = { 0x21b20d4947ce454fULL, 0xbf4150d0b82682ceULL, 0xd3e1f71e809bac74ULL, 0x425be6c323067e73ULL, 0x48bed74946919969ULL, 0x53cdc12b407e93ebULL };
    static const u64 PS_TOP[6] = { 0x027497f260b8ULL, 0x027497f2d5f8ULL, 0x0274c8ddf838ULL, 0x027497f21bf8ULL, 0x0274c8de31f8ULL, 0x02749283ddf8ULL };
    while (fgets(line, sizeof line, f)) {
        char op[16]; unsigned long long a = 0, b = 0, c = 0, d = 0; if (sscanf(line, "%15s %llx %llx %llx %llx", op, &a, &b, &c, &d) < 2) continue;
        if (!strcmp(op, "VS")) vs_set(ctx, rp_obj(a, 0, dev, 0));
        else if (!strcmp(op, "PS")) { u64 rh = 0; if (roles) for (int i = 0; i < 6; i++) if (a == PS_TOP[i]) rh = PS_ROLE[i]; ps_set(ctx, rp_obj(a, 4, dev, rh)); }
        else if (!strcmp(op, "OMRT")) { nrt = (u32)a; memset(rt, 0, sizeof rt); rt[0] = rp_view(b); CALL(ctx, 33, void (CC *)(void *, u32, void *const *, void *), nrt > 8 ? 8 : nrt, (void *const *)rt, 0); }
        else if (!strcmp(op, "RTV")) { if (a < 8) { rt[a] = rp_view(b); CALL(ctx, 33, void (CC *)(void *, u32, void *const *, void *), nrt > 8 ? 8 : nrt, (void *const *)rt, 0); } }
        else if (!strcmp(op, "VP")) { VIEWPORT v = { (float)a, (float)b, (float)c, (float)d, 0, 1 }; CALL(ctx, 44, void (CC *)(void *, u32, const VIEWPORT *), 1, &v); }
        else if (!strcmp(op, "SC")) { u32 r4[4] = { (u32)a, (u32)b, (u32)c, (u32)d }; CALL(ctx, 45, void (CC *)(void *, u32, const void *), 1, r4); }
        else if (!strcmp(op, "CLRT")) { float col[4] = { 0 }; CALL(ctx, 50, void (CC *)(void *, void *, const float *), rp_view(a), col); }
        else if (!strcmp(op, "CLDS")) { CALL(ctx, 53, void (CC *)(void *, void *, u32, float, u8), 0, (u32)b, 0.0f, 0); }
        else if (!strcmp(op, "D")) { draw(ctx, (u32)a); nd++; h = (h ^ (a + 13)) * 0x100000001b3ULL; }
        else if (!strcmp(op, "DI")) { CALL(ctx, 12, void (CC *)(void *, u32, u32, i32), (u32)a, (u32)b, (i32)c); nd++; h = (h ^ (a * 7 + b)) * 0x100000001b3ULL; }
        else if (!strcmp(op, "DII")) { CALL(ctx, 20, void (CC *)(void *, u32, u32, u32, i32, u32), (u32)a, (u32)b, (u32)c, 0, 0); nd++; h = (h ^ (a * 11 + b)) * 0x100000001b3ULL; }
    }
    fclose(f); *sig = h; return nd;
}
static void scen_replay(const char *path)
{
    game_device(); game_swapchain();
    g_record = 0;
    /* first straight into a second fake context (what the game would do without us), then through ours */
    FO *dctx = mk_ctx(g_rdev, 0); u64 s1 = 0, s2 = 0; int t0 = g_draw_total;
    int nd = replay(path, dctx, g_rdev, 0, &s1); int direct = g_draw_total - t0;
    t0 = g_draw_total; int m0 = g_misc_calls; n_sh = 0;
    int nd2 = replay(path, G_ctx, G_dev, 1, &s2); int ours = g_draw_total - t0;
    CHECK(nd > 29000 && nd == nd2, "replayed %d draws", nd);
    CHECK(direct == nd && ours == nd, "every draw reached the device once (direct %d, through us %d)", direct, ours);
    CHECK(g_misc_calls - m0 > 1000, "the other calls passed on (%d)", g_misc_calls - m0);
    long sum = 0; for (int r = 1; r < R_COUNT; r++) sum += n_draw_role[r];
    CHECK(sum > 1000, "role draws in the replay: %ld (map objects %ld, trees %ld, ground %ld, water %ld)", sum, (long)n_draw_role[R_MAPOBJ], (long)n_draw_role[R_TREE], (long)n_draw_role[R_TNEAR], (long)n_draw_role[R_WATER]);
    printf("  replay: %d draws, role draws %ld\n", nd, sum);
}

static void *ov_prev; static int ov_calls;     /* 'overlay' scenario: another module's CreateSwapChain hook laid on top of ours */
static HRESULT CC ov_CreateSwapChain(void *f, void *dev, void *desc, void **out) { ov_calls++; return ((HRESULT (CC *)(void *, void *, void *, void **))ov_prev)(f, dev, desc, out); }
static char *log_now(u32 *n) { static char b[1 << 20]; u32 k = 0; u8 *f = file_bytes("SAN14Mods/SeasonGfx/SeasonGfx_log.txt", &k); if (!f) k = 0; if (k > sizeof(b) - 1) k = sizeof(b) - 1; if (k) memcpy(b, f, k); b[k] = 0; *n = k; return b; }
static int log_count(const char *w) { u32 n; char *b = log_now(&n); int c = 0; for (char *p = b; (p = strstr(p, w)); p++) c++; return c; }
static int log_contains(const char *w) { return log_count(w) > 0; }
static int run_scenario(const char *name, const char *arg)
{
    if (!strcmp(name, "basic")) {
        game_device(); game_swapchain(); game_targets(); check_qi(); check_resources(); check_shaders(); check_texhash();
        FO *leaf, *rock, *plain; check_texture_overrides(&leaf, &rock, &plain);
        scen_terrain(); scen_trees(leaf, rock, plain); scen_mapobj(rock, plain); scen_lit(0); scen_lit(1); scen_water(); scen_territory();
        scen_present(); scen_pin(); scen_refcounts(); scen_deferred();
        for (int i = 0; i < 300; i++) present(G_sc);
        CHECK(!g_boxes, "no notice on a healthy start");
        return 0;
    }
    if (!strcmp(name, "low")) {          /* v26k57b (11-28): the low-spec choice was taken out - an old Quality=1 left in the ini changes nothing */
        game_device(); game_swapchain(); game_targets(); check_shaders();
        CHECK(g_quality == 0 && !g_repl_low[0] && !g_repl_low[1] && g_drops_count == 248832, "Quality=1 in an old ini: the normal shaders, all the drops");
        CHECK(log_contains("SeasonGfx settings: month ") && !log_contains("quality"), "the log says nothing about a quality");
        present(G_sc); void *gp = shader(G_dev, 4, 0xd3e1f71e809bac74ULL); ps_set(G_ctx, gp); drawi(G_ctx, 30);
        for (int i = 0; i < 299; i++) { drawi(G_ctx, 30); present(G_sc); }
        CHECK(!log_contains("map check"), "no map check before 300 frames of map");
        drawi(G_ctx, 30); present(G_sc); present(G_sc);
        CHECK(log_contains("shader replaced: d3e1f71e809bac74-ps - normal version") && log_contains("shader replaced: 9addb6cb884c7a7c-ps - normal version"), "log: each ground shader said once, the normal one");
        CHECK(log_contains("the map shows: ground first drawn at frame") && log_contains("map check (300 frames after the map showed): replaced shaders") && log_contains("draws in those 300 frames: ground near 299,"),
              "map check: the map's draws counted");
        for (int i = 0; i < 400; i++) present(G_sc);
        CHECK(log_count("map check") == 1, "the map check is written once");
        return 0;
    }
    if (!strcmp(name, "overlay")) {      /* v26k57b (11-28): the factory slot is held only until the game's screen is in hand (Steam's overlay skips a slot that points elsewhere) */
        void **fvt = vt_of[K_FAC]; void *orig10 = fvt[10], *orig15 = fvt[15];
        game_device(); CHECK(fvt[10] == (void *)hk_CreateSwapChain && fvt[15] == (void *)hk_CreateSwapChainForHwnd, "first device: slots 10 and 15 held");
        game_swapchain(); CHECK(G_sc && unwrap(G_sc)->kind == K_SC && VT(G_sc)[8] == (void *)sc_Present, "the game's swap chain wrapped while held");
        for (int i = 0; i < 119; i++) present(G_sc);
        CHECK(fvt[10] == (void *)hk_CreateSwapChain, "still held before 120 frames of the game's screen");
        present(G_sc); present(G_sc);
        CHECK(fvt[10] == orig10 && fvt[15] == orig15 && log_contains("CreateSwapChain (slot 10) given back, slot 15 given back"), "120 frames: both slots given back as they were");
        u32 f0 = g_frame; present(G_sc); CHECK(g_frame == f0 + 1, "the game's frames go on through our swap chain");
        /* an overlay hooking now meets the system's pointer */
        CHECK(fvt[10] == orig10, "a later overlay sees the system's CreateSwapChain");
        /* a new device later (a restart): taken again, given back again after its screen is in hand */
        u32 lv[1] = { 0xb000 }; void *d2 = 0, *c2 = 0; D3D11CreateDevice(0, 1, 0, 0, lv, 1, 7, &d2, 0, &c2);
        CHECK(fvt[10] == (void *)hk_CreateSwapChain && log_contains("factory: taken again for a new device"), "a new device: the slot taken again");
        void *xd = 0, *ad = 0, *fac = 0, *sc2 = 0; qi(d2, &IID_DXGIDevice, &xd); CALL(xd, 7, HRESULT (CC *)(void *, void **), &ad);
        CALL(ad, 6, HRESULT (CC *)(void *, const GUID *, void **), &IID_Factory, &fac);
        u32 desc[17] = { 1920, 1080 }; CALL(fac, 10, HRESULT (CC *)(void *, void *, void *, void **), d2, desc, &sc2);
        CHECK(sc2 && VT(sc2)[8] == (void *)sc_Present, "the new device's swap chain wrapped");
        for (int i = 0; i < 121; i++) present(sc2);
        CHECK(g_dev == (Dev *)d2 && fvt[10] == (void *)hk_CreateSwapChain, "the new device presents on: it is the game's now (slot still held)");
        for (int i = 0; i < 120; i++) present(sc2);
        CHECK(fvt[10] == orig10 && log_count("(slot 10) given back") == 2, "given back again");
        /* another module hooked on top of ours before the give-back: its hook stays, ours stays under it, never laid twice */
        void *d3 = 0, *c3 = 0; D3D11CreateDevice(0, 1, 0, 0, lv, 1, 7, &d3, 0, &c3);
        CHECK(fvt[10] == (void *)hk_CreateSwapChain, "taken again for a third device");
        static void *top_prev; top_prev = fvt[10]; fvt[10] = (void *)ov_CreateSwapChain; ov_prev = top_prev;
        for (int i = 0; i < 130; i++) present(sc2);
        CHECK(fvt[10] == (void *)ov_CreateSwapChain && log_contains("CreateSwapChain (slot 10) kept (another module hooked on top of ours)"), "hooked on top: left as it is");
        void *d4 = 0, *c4 = 0; D3D11CreateDevice(0, 1, 0, 0, lv, 1, 7, &d4, 0, &c4);
        CHECK(fvt[10] == (void *)ov_CreateSwapChain, "a fourth device: not laid again over a chain we are still in");
        void *sc4 = 0; u32 desc4[17] = { 800, 600 }; ov_calls = 0; CALL(fac, 10, HRESULT (CC *)(void *, void *, void *, void **), d4, desc4, &sc4);
        CHECK(sc4 && ov_calls == 1 && VT(sc4)[8] == (void *)sc_Present, "through the other module's hook and ours, once each: wrapped, no loop");
        return 0;
    }
    if (!strcmp(name, "mods")) { scen_mods(arg); return 0; }
    if (!strcmp(name, "replay")) { scen_replay(arg); return 0; }
    if (!strcmp(name, "nosync")) {
        g_no_seasonsync = 1; game_device(); game_swapchain();
        CHECK(g_proxy == H_SYS, "without SeasonSync the system d3d11 makes the device");
        return 0;
    }
    if (!strcmp(name, "disabled")) {
        u32 lv[1] = { 0xb000 }; void *d = 0, *c = 0; D3D11CreateDevice(0, 1, 0, 0, lv, 1, 7, &d, 0, &c);
        CHECK(d == (void *)g_rdev && c == (void *)g_rctx, "Enabled = 0: the real objects, nothing wrapped");
        return 0;
    }
    if (!strcmp(name, "persist1")) { game_device(); game_swapchain(); SeasonGfx_SetDate(9, 0); present(G_sc); return 0; }
    if (!strcmp(name, "persist2")) { game_device(); CHECK(g_month == 9 && g_xun == 0, "month and ten-day kept from the last run (%d, %d)", g_month, g_xun); return 0; }
    if (!strcmp(name, "migoto")) { game_device(); CHECK(g_month == 4 && g_xun == 2, "first start after 3DMigoto: its saved month (%d, %d)", g_month, g_xun); return 0; }
    if (!strcmp(name, "broken")) {      /* the season files missing: the game runs, the log and one notice say so */
        game_device(); game_swapchain(); for (int i = 0; i < 300; i++) present(G_sc);
        CHECK(g_boxes == 1 && strstr(g_last_box, "SGX57 L1 T0/17 R0/8 C0/6 P1"), "one notice with the code");
        return 0;
    }
    if (!strcmp(name, "keys")) {          /* SeasonSync's key presses, read the way 3DMigoto read them for d3dx.ini */
        game_device(); game_swapchain();
        #define TAP(vk) do { g_keys[vk] = 1; g_fake_tick += 60; present(G_sc); g_fake_tick += 60; present(G_sc); g_keys[vk] = 0; g_fake_tick += 60; present(G_sc); } while (0)
        TAP(0x80); CHECK(g_month == 5 && PX(0) == 5, "F17 -> month 5 (%d)", g_month);
        TAP(0xF6); CHECK(g_xun == 0, "ATTN -> first ten days"); TAP(0xF8); CHECK(g_xun == 2 && PX(1) == 2, "EXSEL -> last ten days");
        g_keys[0x87] = 1; for (int i = 0; i < 10; i++) { g_fake_tick += 20; present(G_sc); } g_keys[0x87] = 0; g_fake_tick += 60; present(G_sc); CHECK(g_month == 12, "a held key counts once");
        TAP(0xFC); TAP(0x7C); TAP(0x7D); CHECK(g_month == 12, "data mode (NONAME): digits are not months");
        TAP(0xF9); TAP(0x7C); CHECK(g_month == 1, "after EREOF: F13 -> month 1");
        TAP(0xFC); g_fake_tick += 2000; present(G_sc); TAP(0x7E); CHECK(g_month == 3, "data mode ends by itself after 1.5 s");
        g_fg = 0; TAP(0x7F); CHECK(g_month == 3, "not the foreground window: ignored"); g_fg = 1;
        int k0 = g_keypolls; for (int i = 0; i < 100; i++) { g_fake_tick += 10; present(G_sc); } CHECK(g_keypolls - k0 == 17 * 20, "100 frames in 1 s: keys looked at 20 times (%d calls)", g_keypolls - k0);
        return 0;
    }
    if (!strcmp(name, "dummy")) {         /* v26k57b: the AI mod's layout (and castle view, convenience) make a 64x64 device + swap chain of their own first */
        u32 dsd[17] = { 64, 64 }; void *dsc = 0, *dd = 0, *dc = 0;
        HRESULT r = D3D11CreateDeviceAndSwapChain(0, 1, 0, 0, 0, 0, 7, dsd, &dsc, &dd, 0, &dc);
        CHECK(r == 0 && dsc && dd && dc && unwrap(dsc)->kind == K_SC, "a mod's check device and swap chain (wrapped as with 3DMigoto)");
        CHECK(VT(dsc)[8] == (void *)sc_Present, "its Present slot is ours (the mod hooks it there)");
        CHECK(!g_dev && !g_ready, "the check device is not taken for the game's: nothing made on it");
        release(dsc); release(dc); release(dd);
        u32 lv[2] = { 0xb000, 0xa100 }, got = 0;
        r = D3D11CreateDevice(0, 1, 0, 0, lv, 2, 7, &G_dev, &got, &G_ctx); CHECK(r == 0 && G_dev && G_ctx, "the game's device");
        FO *real = unwrap(G_dev); CHECK(real != g_rdev, "a different real device than the check one");
        void *xd = 0, *ad = 0, *fac = 0; qi(G_dev, &IID_DXGIDevice, &xd); CALL(xd, 7, HRESULT (CC *)(void *, void **), &ad);
        CALL(ad, 6, HRESULT (CC *)(void *, const GUID *, void **), &IID_Factory, &fac);
        u32 desc[17] = { 2560, 1440 }; CALL(fac, 10, HRESULT (CC *)(void *, void *, void *, void **), G_dev, desc, &G_sc);
        CHECK(G_sc && unwrap(G_sc)->scdev == real, "the game's swap chain on the game's real device");
        void *ps = shader(G_dev, 4, 0x48bed74946919969ULL);
        CHECK(trk_role_of(unwrap(ps)) || trk_role_of(ps), "the game's shaders are tracked before its first Present");
        present(G_sc);
        CHECK(g_dev == (Dev *)G_dev && g_ready && ((FO *)g_ini_tex)->dev == real && ((FO *)g_res[19])->dev == real, "the game's device took the season resources at its first Present");
        CHECK(g_res_w == 2560 && g_res_h == 1440, "resolution from the game's swap chain (%ux%u)", g_res_w, g_res_h);
        CHECK(unwrap(G_ctx)->cs->srv[4][120] == (FO *)g_ini_srv, "IniParams bound on the game's context right away");
        ps_set(G_ctx, ps); int n0 = g_ndraws; drawi(G_ctx, 4);
        CHECK(draws_since(n0) == 1 && g_draws[g_ndraws - 1].st.srv[4][119] == (FO *)g_res[19], "territory role works on the game's device");
        /* a mod's check swap chain that presents once later does not take over */
        void *dsc2 = 0, *dd2 = 0, *dc2 = 0; D3D11CreateDeviceAndSwapChain(0, 1, 0, 0, 0, 0, 7, dsd, &dsc2, &dd2, 0, &dc2); present(dsc2);
        CHECK(g_dev == (Dev *)G_dev, "a check swap chain presenting once later: the game's device stays");
        u32 f0 = g_frame; present(G_sc); CHECK(g_frame == f0 + 1, "the game's frames go on");
        /* the earlier device stops, another presents 120 frames: that one is the game's now (a game restarting its device) */
        for (int i = 0; i < 120; i++) present(dsc2);
        CHECK(g_dev == (Dev *)dd2 && g_ready && ((FO *)g_ini_tex)->dev == unwrap(dd2), "after 120 frames only from another device it becomes the season device");
        return 0;
    }
    printf("unknown scenario\n"); return 2;
}
