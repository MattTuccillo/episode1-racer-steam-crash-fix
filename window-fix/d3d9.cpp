// Unofficial fan-made fix. Not affiliated with or endorsed by the game's owners. See README.md and LICENSE.
// Small d3d9.dll add-on for Episode I Racer (Steam). The game's DirectDraw layer loads "d3d9.dll" by
// name, so this file in the game folder is used first. It passes everything on to Windows' own d3d9.dll.
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdarg.h>
#include <vector>

static HMODULE g_self, g_real;
static bool g_log, g_full, g_lock, g_sky, g_hud; static int g_fps, g_capEvery, g_capMax;
static wchar_t g_dir[MAX_PATH];
static CRITICAL_SECTION g_cs;

static void Log(const char* f, ...) {
    if (!g_log) return;
    EnterCriticalSection(&g_cs);
    wchar_t p[MAX_PATH]; swprintf_s(p, L"%sRacerWindow.log", g_dir);
    FILE* o; if (!_wfopen_s(&o, p, L"a")) { fprintf(o, "%8lu ", GetTickCount()); va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
    LeaveCriticalSection(&g_cs);
}
static void Init() {
    static bool done; if (done) return; done = true;
    GetModuleFileNameW(g_self, g_dir, MAX_PATH); *(wcsrchr(g_dir, L'\\') + 1) = 0;
    wchar_t ini[MAX_PATH]; swprintf_s(ini, L"%sRacerWindow.ini", g_dir);
    g_log = GetPrivateProfileIntW(L"RacerWindow", L"Log", 0, ini) != 0;
    wchar_t mode[32]; GetPrivateProfileStringW(L"RacerWindow", L"Mode", L"window", mode, 32, ini);
    g_full = !_wcsicmp(mode, L"fullscreen");   // borderless window over the whole monitor
    g_sky = GetPrivateProfileIntW(L"RacerWindow", L"SkyFix", 1, ini) != 0;
    g_capMax = GetPrivateProfileIntW(L"RacerWindow", L"Capture", 0, ini);          // diagnostic: frames to record per run
    g_capEvery = GetPrivateProfileIntW(L"RacerWindow", L"CaptureSeconds", 12, ini);
    g_hud = GetPrivateProfileIntW(L"RacerWindow", L"HudAtTop", 1, ini) != 0;
    g_lock = GetPrivateProfileIntW(L"RacerWindow", L"LockMouse", 1, ini) != 0;
    g_fps = GetPrivateProfileIntW(L"RacerWindow", L"MaxFps", 60, ini);   // 60 is what the game gets in its own fullscreen
    wchar_t s[MAX_PATH]; GetSystemDirectoryW(s, MAX_PATH); wcscat_s(s, L"\\d3d9.dll");
    // The game ignores window messages during cutscenes. Without this, clicking its window then makes
    // Windows cover it with a still "Not Responding" copy.
    DisableProcessWindowsGhosting();
    g_real = LoadLibraryW(s);
    Log("--- start, real d3d9 = %p", g_real);
}
static void* Patch(void* obj, int i, void* fn) {
    void** vt = *(void***)obj; if (vt[i] == fn) return nullptr;
    DWORD old; VirtualProtect(&vt[i], sizeof(void*), PAGE_EXECUTE_READWRITE, &old);
    void* prev = vt[i]; vt[i] = fn; VirtualProtect(&vt[i], sizeof(void*), old, &old); return prev;
}
#define HOOK(obj, i, name) do { void* p_ = Patch(obj, i, (void*)My##name); if (p_) o##name = (decltype(o##name))p_; } while (0)

typedef HRESULT(WINAPI* CreateDevice_t)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
typedef HRESULT(WINAPI* Reset_t)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
typedef HRESULT(WINAPI* Present_t)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
typedef HRESULT(WINAPI* Clear_t)(IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
typedef HRESULT(WINAPI* SetRenderState_t)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
static CreateDevice_t oCreateDevice; static Reset_t oReset; static Present_t oPresent; static Clear_t oClear; static SetRenderState_t oSetRenderState;

static void LogPP(const char* w, const D3DPRESENT_PARAMETERS* p) {
    Log("%s: %ux%u fmt=%d count=%u ms=%d swap=%d hwnd=%p windowed=%d autodepth=%d/%d flags=%lx hz=%u interval=%x", w, p->BackBufferWidth, p->BackBufferHeight, p->BackBufferFormat,
        p->BackBufferCount, p->MultiSampleType, p->SwapEffect, p->hDeviceWindow, p->Windowed, p->EnableAutoDepthStencil, p->AutoDepthStencilFormat, p->Flags, p->FullScreen_RefreshRateInHz, p->PresentationInterval);
}
// --- window mode: the game's fullscreen request becomes an ordinary window, so no monitor changes mode
static HWND g_wnd; static int g_w, g_h;
// The game draws on one thread and runs its window on another, and each can hold a lock the other needs.
// So the drawing thread only looks and posts g_fitMsg; every change happens on the window's own thread.
static WNDPROC g_proc; static bool g_uni, g_own; static UINT g_fitMsg; static volatile LONG g_posted; static volatile bool g_moving;
static bool FitWindow(bool apply);
// Windowed fullscreen: the window covers the monitor, but its client area is only the centred picture.
// The rest is window frame, painted black. Mouse positions stay right because they use the client area.
static RECT Picture(const RECT& r) {
    int w = r.right - r.left, h = r.bottom - r.top, pw = w, ph = MulDiv(w, g_h, g_w);
    if (ph > h) { ph = h; pw = MulDiv(h, g_w, g_h); }
    RECT o = { r.left + (w - pw) / 2, r.top + (h - ph) / 2, 0, 0 }; o.right = o.left + pw; o.bottom = o.top + ph; return o;
}
static void PaintBars(HWND h) {
    RECT w, c; GetWindowRect(h, &w); c = Picture(w); OffsetRect(&c, -w.left, -w.top); OffsetRect(&w, -w.left, -w.top);
    HDC dc = GetWindowDC(h); if (!dc) return;
    ExcludeClipRect(dc, c.left, c.top, c.right, c.bottom); FillRect(dc, &w, (HBRUSH)GetStockObject(BLACK_BRUSH)); ReleaseDC(h, dc);
}
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_fitMsg) { InterlockedExchange(&g_posted, 0); g_own = true; FitWindow(true); g_own = false; return 0; }
    if (m == WM_ACTIVATEAPP || m == WM_ACTIVATE || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_CLOSE || m == WM_SIZE) Log("window message %x w=%x", m, w);
    if (m == WM_WINDOWPOSCHANGING && !g_own) {   // keep our size when the game or its ddraw.dll sets one (0x8000: minimise/restore)
        WINDOWPOS* p = (WINDOWPOS*)l; if (!(p->flags & (SWP_NOSIZE | 0x8000))) p->flags |= SWP_NOSIZE | SWP_NOMOVE;
        if (p->hwndInsertAfter == HWND_TOPMOST) { if (GetForegroundWindow() == h) p->hwndInsertAfter = HWND_TOP; else p->flags |= SWP_NOZORDER; }
    }
    if (m == WM_ENTERSIZEMOVE) { g_moving = true; ClipCursor(nullptr); }
    if (m == WM_EXITSIZEMOVE) g_moving = false;
    if ((m == WM_ACTIVATEAPP && !w) || m == WM_KILLFOCUS || m == WM_CLOSE || m == WM_DESTROY) { if (g_lock) ClipCursor(nullptr); }
    if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT) { SetCursor(nullptr); return TRUE; }   // the game draws its own pointer
    if (m >= WM_MOUSEFIRST && m <= WM_MBUTTONDBLCLK && g_w) {   // same scaling for positions in messages
        RECT c; if (GetClientRect(h, &c) && c.right > 0 && c.bottom > 0) l = MAKELPARAM(MulDiv((short)LOWORD(l), g_w, c.right), MulDiv((short)HIWORD(l), g_h, c.bottom));
    }
    if (g_full && !IsIconic(h)) {
        if (m == WM_NCCALCSIZE) { RECT* r = (RECT*)l; *r = Picture(*r); return 0; }   // first field of both lParam forms
        if (m == WM_NCPAINT) { PaintBars(h); return 0; }
        if (m == WM_NCACTIVATE) { PaintBars(h); return TRUE; }
    }
    return g_uni ? CallWindowProcW(g_proc, h, m, w, l) : CallWindowProcA(g_proc, h, m, w, l);
}
static bool FitFull(bool apply) {
    MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT want = Picture(mi.rcMonitor), w, c; GetWindowRect(g_wnd, &w); GetClientRect(g_wnd, &c);
    DWORD st = GetWindowLongW(g_wnd, GWL_STYLE), ex = GetWindowLongW(g_wnd, GWL_EXSTYLE);
    if (EqualRect(&w, &mi.rcMonitor) && c.right == want.right - want.left && c.bottom == want.bottom - want.top && !(st & WS_CAPTION) && !(ex & WS_EX_TOPMOST)) return true;
    if (!apply) return false;
    SetWindowLongW(g_wnd, GWL_STYLE, (st & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MAXIMIZE)) | WS_POPUP);
    SetWindowPos(g_wnd, HWND_NOTOPMOST, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOACTIVATE);
    Log("windowed fullscreen, picture %ldx%ld", want.right - want.left, want.bottom - want.top);
    return true;
}
static bool FitWindow(bool apply) {   // returns whether the window is already right
    if (!g_wnd || !IsWindow(g_wnd) || IsIconic(g_wnd)) return true;
    if (g_full) return FitFull(apply);
    MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT f = { 0, 0, 0, 0 }; AdjustWindowRectEx(&f, style, FALSE, 0);
    int fw = f.right - f.left, fh = f.bottom - f.top, ww = mi.rcWork.right - mi.rcWork.left, wh = mi.rcWork.bottom - mi.rcWork.top;
    int k = min((ww - fw) / g_w, (wh - fh) / g_h); if (k < 1) k = 1;   // largest whole multiple that fits
    int cw = g_w * k, ch = g_h * k;
    DWORD st = GetWindowLongW(g_wnd, GWL_STYLE), ex = GetWindowLongW(g_wnd, GWL_EXSTYLE);
    RECT c; GetClientRect(g_wnd, &c);
    if ((st & (WS_POPUP | style)) == style && !(ex & WS_EX_TOPMOST) && c.right == cw && c.bottom == ch) return true;
    if (!apply) return false;
    SetWindowLongW(g_wnd, GWL_STYLE, (st & ~(WS_POPUP | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MAXIMIZE)) | style);
    SetWindowPos(g_wnd, HWND_NOTOPMOST, mi.rcWork.left + (ww - cw - fw) / 2, mi.rcWork.top + (wh - ch - fh) / 2, cw + fw, ch + fh, SWP_FRAMECHANGED | SWP_NOACTIVATE);
    Log("window set to %dx%d (x%d)", cw, ch, k);
    return true;
}
// The menus work on a 640x480 grid at 0,0. The game puts the pointer on the chosen item and reads it back in those
// units; the item only stays selected, and only reacts to confirm, while the pointer reads as being on it. So both
// calls are converted between that grid and the real, larger picture.
static bool Scaled(RECT& c, POINT& o) { o = { 0, 0 }; return g_wnd && g_w && GetClientRect(g_wnd, &c) && c.right > 0 && c.bottom > 0 && ClientToScreen(g_wnd, &o); }
static BOOL WINAPI MyGetCursorPos(POINT* p) {
    BOOL r = GetCursorPos(p); RECT c; POINT o; if (r && Scaled(c, o)) { p->x = MulDiv(p->x - o.x, 640, c.right); p->y = MulDiv(p->y - o.y, 480, c.bottom); } return r;
}
static volatile LONG g_moves;                        // how often the game has placed the pointer: its menus do so on every move
static BOOL WINAPI MySetCursorPos(int x, int y) {
    InterlockedIncrement(&g_moves);
    RECT c; POINT o; if (Scaled(c, o)) {
        bool grid = x >= 0 && y >= 0 && x <= 640 && y <= 480; int a = o.x + MulDiv(x, c.right, grid ? 640 : g_w), b = o.y + MulDiv(y, c.bottom, grid ? 480 : g_h);
        static int n; if (n++ < 2000) Log("pointer to %d,%d, placed at %d,%d", x, y, a, b); x = a; y = b; }
    return SetCursorPos(x, y);
}
static BOOL WINAPI MyClientToScreen(HWND h, POINT* p) { return h == g_wnd && g_w && !IsIconic(h) ? TRUE : ClientToScreen(h, p); }
static BOOL WINAPI MyScreenToClient(HWND h, POINT* p) { return h == g_wnd && g_w && !IsIconic(h) ? TRUE : ScreenToClient(h, p); }
static BOOL WINAPI MyGetClientRect(HWND h, RECT* r) { BOOL k = GetClientRect(h, r); if (k && h == g_wnd && g_w && !IsIconic(h)) { r->right = g_w; r->bottom = g_h; } return k; }
static int WINAPI MyGetSystemMetrics(int i) { return g_w && i == SM_CXSCREEN ? g_w : g_h && i == SM_CYSCREEN ? g_h : GetSystemMetrics(i); }
static void HookGame() {
    BYTE* b = (BYTE*)GetModuleHandleW(nullptr); auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress; if (!rva) return;
    static const struct { const char* n; void* f; } H[] = { { "GetCursorPos", (void*)MyGetCursorPos }, { "SetCursorPos", (void*)MySetCursorPos }, { "GetClientRect", (void*)MyGetClientRect }, { "GetSystemMetrics", (void*)MyGetSystemMetrics },
        { "ClientToScreen", (void*)MyClientToScreen }, { "ScreenToClient", (void*)MyScreenToClient } };
    int done = 0;
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(b + rva); imp->Name; imp++) {
        if (_stricmp((char*)(b + imp->Name), "user32.dll") || !imp->OriginalFirstThunk) continue;
        auto n = (IMAGE_THUNK_DATA*)(b + imp->OriginalFirstThunk), f = (IMAGE_THUNK_DATA*)(b + imp->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) if (!IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal)) for (auto& h : H) if (!strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(b + n->u1.AddressOfData))->Name, h.n)) {
            DWORD old; VirtualProtect(f, sizeof *f, PAGE_READWRITE, &old); f->u1.Function = (DWORD_PTR)h.f; VirtualProtect(f, sizeof *f, old, &old); done++; }
    }
    Log("pointer scaling: %d calls hooked", done);
}
static void RequestFit() {
    if (!g_wnd || !g_w) return;
    if (!g_proc) {
        HookGame();
        g_fitMsg = RegisterWindowMessageW(L"RacerWindowFit"); g_uni = !!IsWindowUnicode(g_wnd);
        g_proc = (WNDPROC)(g_uni ? GetWindowLongW(g_wnd, GWL_WNDPROC) : GetWindowLongA(g_wnd, GWL_WNDPROC));
        if (g_uni) SetWindowLongW(g_wnd, GWL_WNDPROC, (LONG)WndProc); else SetWindowLongA(g_wnd, GWL_WNDPROC, (LONG)WndProc);
    }
    if (!FitWindow(false) && !InterlockedExchange(&g_posted, 1)) PostMessageW(g_wnd, g_fitMsg, 0, 0);
}
// The game hides the real pointer and draws its own, so without this the real one wanders onto whatever is
// behind the window and clicks land there. Alt+Tab or the Windows key releases it.
static void LockMouse() {
    if (!g_lock || g_moving || !g_wnd || GetForegroundWindow() != g_wnd || IsIconic(g_wnd)) return;
    RECT c, now; GetClientRect(g_wnd, &c); if (c.right <= 0) return;
    MapWindowPoints(g_wnd, nullptr, (POINT*)&c, 2); GetClipCursor(&now);
    if (EqualRect(&c, &now)) return;
    ClipCursor(&c);
    if (GetForegroundWindow() != g_wnd) ClipCursor(nullptr);   // focus left meanwhile
}
static void LimitFps() {
    if (g_fps <= 0) return;
    static LARGE_INTEGER f, next; LARGE_INTEGER t; if (!f.QuadPart) { QueryPerformanceFrequency(&f); timeBeginPeriod(1); }
    QueryPerformanceCounter(&t); LONGLONG step = f.QuadPart / g_fps;
    if (t.QuadPart > next.QuadPart + step) next = t;   // first frame, or running late
    while (t.QuadPart < next.QuadPart) { LONGLONG ms = (next.QuadPart - t.QuadPart) * 1000 / f.QuadPart; Sleep(ms > 2 ? (DWORD)(ms - 2) : 0); QueryPerformanceCounter(&t); }
    next.QuadPart += step;
}
static void MakeWindowed(D3DPRESENT_PARAMETERS* p, HWND focus) {
    HWND h = p->hDeviceWindow ? p->hDeviceWindow : focus;
    if (h) g_wnd = h;
    if (p->BackBufferWidth) { g_w = p->BackBufferWidth; g_h = p->BackBufferHeight; }
    p->Windowed = TRUE; p->FullScreen_RefreshRateInHz = 0; if (g_fps > 0) p->PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;   // never passed on as fullscreen
}
static unsigned g_frame; static DWORD g_lastClear = 1, g_lastFog = 1;

// --- diagnostic recorder: every draw call of one frame, plus a picture of it, taken now and then in a race
typedef HRESULT(WINAPI* DP_t)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT(WINAPI* DIP_t)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT(WINAPI* DPUP_t)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
typedef HRESULT(WINAPI* DIPUP_t)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT, const void*, UINT);
typedef HRESULT(WINAPI* Stretch_t)(IDirect3DDevice9*, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*, const RECT*, D3DTEXTUREFILTERTYPE);
static DP_t oDP; static DIP_t oDIP; static DPUP_t oDPUP; static DIPUP_t oDIPUP; static Stretch_t oStretch;
static FILE* g_cap; static int g_capN, g_capDraw; static DWORD g_capLast; static bool g_race;
static UINT Verts(D3DPRIMITIVETYPE t, UINT n) { return t == D3DPT_TRIANGLELIST ? n * 3 : t == D3DPT_LINELIST ? n * 2 : t == D3DPT_POINTLIST ? n : t == D3DPT_LINESTRIP ? n + 1 : n + 2; }
static void Note(IDirect3DDevice9* d, const char* how, D3DPRIMITIVETYPE t, UINT prims, const BYTE* v, UINT stride, UINT count) {
    DWORD fvf = 0, z = 0, zw = 0, ab = 0, fog = 0, zf = 0; d->GetFVF(&fvf); d->GetRenderState(D3DRS_ZENABLE, &z); d->GetRenderState(D3DRS_ZWRITEENABLE, &zw); d->GetRenderState(D3DRS_ZFUNC, &zf);
    d->GetRenderState(D3DRS_ALPHABLENDENABLE, &ab); d->GetRenderState(D3DRS_FOGENABLE, &fog);
    IDirect3DBaseTexture9* tx = nullptr; d->GetTexture(0, &tx); D3DSURFACE_DESC sd = {}; if (tx) { if (tx->GetType() == D3DRTYPE_TEXTURE) ((IDirect3DTexture9*)tx)->GetLevelDesc(0, &sd); tx->Release(); }
    fprintf(g_cap, "%4d %-5s type=%d prims=%u fvf=%lx tex=%p %ux%u z=%lu/%lu/%lu blend=%lu fog=%lu", g_capDraw++, how, t, prims, fvf, tx, sd.Width, sd.Height, z, zw, zf, ab, fog);
    if (v && stride >= 16 && count) {
        float lo[4], hi[4]; memcpy(lo, v, 16); memcpy(hi, v, 16);
        for (UINT i = 1; i < count; i++) { const float* f = (const float*)(v + i * stride); for (int k = 0; k < 4; k++) { lo[k] = min(lo[k], f[k]); hi[k] = max(hi[k], f[k]); } }
        fprintf(g_cap, " x=%.1f..%.1f y=%.1f..%.1f z=%.5f..%.5f w=%.5f..%.5f", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], lo[3], hi[3]);
        if ((fvf & D3DFVF_XYZRHW) && (fvf & D3DFVF_DIFFUSE) && stride >= 20) fprintf(g_cap, " col=%08lx", *(const DWORD*)(v + 16));
    }
    fputc('\n', g_cap);
}
static void NoteVB(IDirect3DDevice9* d, const char* how, D3DPRIMITIVETYPE t, UINT prims, UINT first, UINT count) {
    IDirect3DVertexBuffer9* vb = nullptr; UINT off = 0, st = 0; void* v = nullptr; d->GetStreamSource(0, &vb, &off, &st);
    if (vb && FAILED(vb->Lock(off + first * st, count * st, &v, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) ) v = nullptr;
    Note(d, how, t, prims, (BYTE*)v, st, count); if (v) vb->Unlock(); if (vb) vb->Release();
}
static HRESULT WINAPI MyDP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT s, UINT n) { if (g_cap) NoteVB(d, "DP", t, n, s, Verts(t, n)); return oDP(d, t, s, n); }
static HRESULT WINAPI MyDIP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT b, UINT m, UINT c, UINT s, UINT n) { if (g_cap) NoteVB(d, "DIP", t, n, b + m, c); return oDIP(d, t, b, m, c, s, n); }
static HRESULT WINAPI MyDPUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT n, const void* v, UINT st) { if (g_cap) Note(d, "DPUP", t, n, (const BYTE*)v, st, Verts(t, n)); return oDPUP(d, t, n, v, st); }
// --- race HUD: the lap/time/position bar and mini-map sit 92 lines down a 960-line picture; move them to the top.
// HUD pieces are the only unfogged draws with a constant z of 0 and w of 2. The full-width bar marks a race HUD.
static bool g_bar, g_barNow;
static const float HUD_UP = 80;
static bool MoveHud(const void* v, UINT m, UINT c, UINT st, std::vector<BYTE>& out) {
    if (!g_h || st < 16 || !c || c > 4096) return false;
    const BYTE* b = (const BYTE*)v + m * st; auto at = [&](UINT i) { return (const float*)(b + i * st); };
    for (UINT i = 0; i < c; i++) if (at(i)[2] != 0 || at(i)[3] != 2) return false;
    float k = g_h / 960.0f; bool moved = false; UINT step = c % 4 ? c : 4;                 // text is batched, four corners a letter
    for (UINT q = 0; q < c; q += step) {
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (UINT i = q; i < q + step; i++) { x0 = min(x0, at(i)[0] / k); x1 = max(x1, at(i)[0] / k); y0 = min(y0, at(i)[1] / k); y1 = max(y1, at(i)[1] / k); }
        bool bar = x0 <= 1 && x1 >= 1270 && y0 > 80 && y1 < 170; if (bar) g_barNow = true;
        if (!g_bar || y0 < 85 || !(y1 <= 240 || (x0 >= 900 && y1 <= 500))) continue;
        if (!moved) { out.assign((const BYTE*)v, b + c * st); moved = true; }
        for (UINT i = q; i < q + step; i++) { float* y = (float*)(out.data() + (m + i) * st) + 1; *y = bar && *y / k < y0 + 1 ? 0 : *y - HUD_UP * k; }   // the bar itself reaches the edge
    }
    return moved;
}
static HRESULT WINAPI MyDIPUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT m, UINT c, UINT n, const void* i, D3DFORMAT f, const void* v, UINT st) { if (g_cap) Note(d, "DIPUP", t, n, (const BYTE*)v + m * st, st, c); 
    static thread_local std::vector<BYTE> moved; DWORD fvf = 0, fog = 1;
    if (g_hud && SUCCEEDED(d->GetFVF(&fvf)) && (fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW && SUCCEEDED(d->GetRenderState(D3DRS_FOGENABLE, &fog)) && !fog && MoveHud(v, m, c, st, moved)) v = moved.data();
    return oDIPUP(d, t, m, c, n, i, f, v, st); }
static HRESULT WINAPI MyStretch(IDirect3DDevice9* d, IDirect3DSurface9* a, const RECT* r, IDirect3DSurface9* b, const RECT* q, D3DTEXTUREFILTERTYPE f) {
    if (g_cap) { D3DSURFACE_DESC s = {}, t = {}; a->GetDesc(&s); b->GetDesc(&t); fprintf(g_cap, "%4d copy %ux%u -> %ux%u to %ld,%ld..%ld,%ld\n", g_capDraw++, s.Width, s.Height, t.Width, t.Height, q ? q->left : 0, q ? q->top : 0, q ? q->right : 0, q ? q->bottom : 0); }
    return oStretch(d, a, r, b, q, f);
}
static void SavePicture(IDirect3DDevice9* d, const wchar_t* path) {
    IDirect3DSurface9 *b = nullptr, *m = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) return;
    D3DSURFACE_DESC s; b->GetDesc(&s); D3DLOCKED_RECT k; FILE* f = nullptr;
    if (SUCCEEDED(d->CreateOffscreenPlainSurface(s.Width, s.Height, s.Format, D3DPOOL_SYSTEMMEM, &m, nullptr)) && SUCCEEDED(d->GetRenderTargetData(b, m)) && SUCCEEDED(m->LockRect(&k, nullptr, D3DLOCK_READONLY))) {
        if (!_wfopen_s(&f, path, L"wb")) {
            BITMAPFILEHEADER h = { 0x4D42, 54 + s.Width * s.Height * 4, 0, 0, 54 }; BITMAPINFOHEADER i = { 40, (LONG)s.Width, -(LONG)s.Height, 1, 32 };
            fwrite(&h, 14, 1, f); fwrite(&i, 40, 1, f); for (UINT y = 0; y < s.Height; y++) fwrite((BYTE*)k.pBits + y * k.Pitch, 4, s.Width, f); fclose(f);
        }
        m->UnlockRect();
    }
    if (m) m->Release(); b->Release();
}
static void Recorder(IDirect3DDevice9* d) {          // called just before each frame is shown
    wchar_t p[MAX_PATH];
    if (g_cap) { fclose(g_cap); g_cap = nullptr; swprintf_s(p, L"%sRacerCapture%d.bmp", g_dir, g_capN); SavePicture(d, p); Log("recorded frame %d, %d draws", g_capN, g_capDraw); return; }
    if (!g_race || g_capN >= g_capMax || GetTickCount() - g_capLast < (DWORD)g_capEvery * 1000) return;
    g_capLast = GetTickCount(); g_capDraw = 0; swprintf_s(p, L"%sRacerCapture%d.txt", g_dir, ++g_capN); _wfopen_s(&g_cap, p, L"w");
}
static HRESULT WINAPI MyPresent(IDirect3DDevice9* d, const RECT* s, const RECT* t, HWND h, const RGNDATA* r) {
    if (g_bar != g_barNow) Log("race HUD %s", g_barNow ? "on" : "off"); g_bar = g_barNow; g_barNow = false;
    if (g_capMax) Recorder(d);
    RequestFit(); LockMouse(); LimitFps();
    HRESULT hr = oPresent(d, s, t, h, r);
    static DWORD beat; DWORD now = GetTickCount();
    if (now - beat > 1000) { beat = now; Log("drawing, frame %u, in front=%d", g_frame, GetForegroundWindow() == g_wnd); }
    if (g_frame++ < 3 || FAILED(hr)) Log("Present #%u src=%d dst=%d hwnd=%p hr=%lx", g_frame, s != 0, t != 0, h, hr);
    return hr;
}
static HRESULT WINAPI MyClear(IDirect3DDevice9* d, DWORD n, const D3DRECT* r, DWORD f, D3DCOLOR c, float z, DWORD st) {
    if ((f & D3DCLEAR_TARGET) && c != g_lastClear) { g_lastClear = c; Log("Clear target colour=%08lx rects=%lu (fog=%08lx) frame %u", c, n, g_lastFog, g_frame); }
    if (f & D3DCLEAR_TARGET) g_race = (c & 0xFFFFFF) != 0 && (c & 0xFFFFFF) != 0xFF;
    if (g_cap) fprintf(g_cap, "%4d clear flags=%lx colour=%08lx fog=%08lx\n", g_capDraw++, f, c, g_lastFog);
    // This turquoise is a placeholder behind the sky; it shows wherever the sky is not drawn. Use the haze colour.
    if (g_sky && (f & D3DCLEAR_TARGET) && (c & 0xFFFFFF) == 0x00D6BC && (g_lastFog & 0xFFFFFF) > 1) c = g_lastFog;
    return oClear(d, n, r, f, c, z, st);
}
static HRESULT WINAPI MySetRenderState(IDirect3DDevice9* d, D3DRENDERSTATETYPE t, DWORD v) {
    if (t == D3DRS_FOGCOLOR && v != g_lastFog) { g_lastFog = v; Log("fog colour=%08lx frame %u", v, g_frame); }
    return oSetRenderState(d, t, v);
}
static HRESULT WINAPI MyReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) {
    LogPP("Reset", p); MakeWindowed(p, nullptr); HRESULT hr = oReset(d, p); Log("  Reset hr=%lx", hr); return hr;
}
static HRESULT WINAPI MyCreateDevice(IDirect3D9* o, UINT a, D3DDEVTYPE t, HWND h, DWORD f, D3DPRESENT_PARAMETERS* p, IDirect3DDevice9** out) {
    Log("CreateDevice adapter=%u focus=%p flags=%lx", a, h, f); LogPP("  asked", p); MakeWindowed(p, h); RequestFit();
    HRESULT hr = oCreateDevice(o, a, t, h, f, p, out); Log("  CreateDevice hr=%lx", hr);
    if (SUCCEEDED(hr) && out && *out) { HOOK(*out, 16, Reset); HOOK(*out, 17, Present); HOOK(*out, 43, Clear); HOOK(*out, 57, SetRenderState);
        if (g_capMax) { HOOK(*out, 34, Stretch); HOOK(*out, 81, DP); HOOK(*out, 82, DIP); HOOK(*out, 83, DPUP); }
        if (g_capMax || g_hud) HOOK(*out, 84, DIPUP); }
    return hr;
}
extern "C" int __cdecl RacerMenuMoves() { return g_moves; }
extern "C" int __cdecl RacerHudOn() { return g_bar; }
extern "C" IDirect3D9* WINAPI My_Direct3DCreate9(UINT v) {
    Init(); auto f = (IDirect3D9*(WINAPI*)(UINT))GetProcAddress(g_real, "Direct3DCreate9");
    IDirect3D9* o = f ? f(v) : nullptr; Log("Direct3DCreate9(%u) = %p", v, o);
    if (o) HOOK(o, 16, CreateDevice);
    return o;
}
BOOL WINAPI DllMain(HINSTANCE i, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) { g_self = i; InitializeCriticalSection(&g_cs); DisableThreadLibraryCalls(i); }
    return TRUE;
}
