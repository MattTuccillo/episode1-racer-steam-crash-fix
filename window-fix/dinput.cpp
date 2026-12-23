// Unofficial fan-made fix. Not affiliated with or endorsed by the game's owners. See README.md and LICENSE.
// Small dinput.dll add-on for Episode I Racer (Steam). Windows' dinput.dll overruns its memory on some
// non-controller HID devices (e.g. motherboard RGB controllers) that it takes for joysticks. This passes
// everything on to Windows' own dinput.dll, but hides HID devices that are not actual input devices,
// gives PlayStation controllers a racing layout on top of the game's default controls, and reports a
// disconnected controller or lost keyboard as "nothing pressed" instead of leaving inputs stuck.
#define DIRECTINPUT_VERSION 0x0500
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <hidsdi.h>
#include <wchar.h>

static HMODULE g_real;
typedef HANDLE(WINAPI* CreateFileW_t)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static CreateFileW_t oCreateFileW = CreateFileW;

static bool IsInputDevice(LPCWSTR path) {
    HANDLE h = oCreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return true;                 // unknown: leave it to dinput
    bool ok = true; PHIDP_PREPARSED_DATA pp;
    if (HidD_GetPreparsedData(h, &pp)) {
        HIDP_CAPS c; 
        if (HidP_GetCaps(pp, &c) == HIDP_STATUS_SUCCESS)        // mouse, joystick, gamepad, keyboard, keypad, multi-axis; simulation (wheels)
            ok = (c.UsagePage == 1 && (c.Usage == 2 || (c.Usage >= 4 && c.Usage <= 8))) || c.UsagePage == 2;
        HidD_FreePreparsedData(pp);
    }
    CloseHandle(h); return ok;
}
static HANDLE WINAPI MyCreateFileW(LPCWSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t) {
    if (n && !_wcsnicmp(n, L"\\\\?\\hid#", 8) && !IsInputDevice(n)) { SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; }
    return oCreateFileW(n, a, s, sa, d, f, t);
}
static void Load() {
    if (g_real) return;
    wchar_t p[MAX_PATH]; GetSystemDirectoryW(p, MAX_PATH); wcscat_s(p, L"\\dinput.dll");
    HMODULE m = LoadLibraryW(p); if (!m) return;
    BYTE* b = (BYTE*)m; auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(b + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; imp->Name; imp++) {
        auto n = (IMAGE_THUNK_DATA*)(b + imp->OriginalFirstThunk), f = (IMAGE_THUNK_DATA*)(b + imp->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) {
            if (IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal) || strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(b + n->u1.AddressOfData))->Name, "CreateFileW")) continue;
            DWORD old; VirtualProtect(f, sizeof *f, PAGE_READWRITE, &old);
            oCreateFileW = (CreateFileW_t)f->u1.Function; f->u1.Function = (DWORD_PTR)MyCreateFileW; VirtualProtect(f, sizeof *f, old, &old);
        }
    }
    g_real = m;
}

// ---- settings and log (shared RacerWindow.ini)
static bool g_log, g_ps = true;
static wchar_t g_dir[MAX_PATH];
static void Settings() {
    static bool done; if (done) return; done = true;
    HMODULE me; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&Settings, &me);
    GetModuleFileNameW(me, g_dir, MAX_PATH); *(wcsrchr(g_dir, L'\\') + 1) = 0;
    wchar_t ini[MAX_PATH]; swprintf_s(ini, L"%sRacerWindow.ini", g_dir);
    g_log = GetPrivateProfileIntW(L"RacerWindow", L"Log", 0, ini) != 0;
    g_ps = GetPrivateProfileIntW(L"RacerWindow", L"PlayStationLayout", 1, ini) != 0;
}
static void Log(const char* f, ...) {
    if (!g_log) return;
    wchar_t p[MAX_PATH]; swprintf_s(p, L"%sRacerInput.log", g_dir); FILE* o;
    if (!_wfopen_s(&o, p, L"a")) { fprintf(o, "%8lu ", GetTickCount()); va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
}

// ---- controller state
struct Range { LONG lo, hi; LONG mid() const { return lo + (hi - lo) / 2; } };
enum { X, Y, Z, RX, RY, RZ };                        // order of the axes in DIJOYSTATE
struct Pad { Range r[6]; };
static void Neutral(const Pad& p, DIJOYSTATE* s) {
    LONG* a = &s->lX; for (int i = 0; i < 6; i++) a[i] = p.r[i].mid();
    s->rglSlider[0] = s->rglSlider[1] = 0; for (DWORD& v : s->rgdwPOV) v = (DWORD)-1; memset(s->rgbButtons, 0, sizeof s->rgbButtons);
}
static LONG Scale(double f, const Range& r) { return r.lo + (LONG)(f * (r.hi - r.lo) + 0.5); }
static double Part(LONG v, const Range& r) { return r.hi > r.lo ? (double)(v - r.lo) / (r.hi - r.lo) : 0.5; }
enum { K_ESC = 1, K_CAMERA = 2, K_BACK = 4 };        // pad buttons the game only offers as keys
// PS4/PS5 pad, as Windows reports it: Z/RZ right stick, RX/RY = L2/R2 (rest at the bottom), buttons
// Square Cross Circle Triangle L1 R1 L2 R2 Share Options L3 R3. The game's defaults: Z = both triggers
// (rest in the middle), RX = roll (positive is left), hat left/right = roll, buttons 1 confirm/thrust,
// 2 back/brake, 3 boost, 4 repair, 5 slide, 6 special. Race layout: triggers drive, left thumb steers, right
// thumb has boost/slide/repair, shoulders tilt. Cross is 1 for the menus, and in a race also 3.
static int FromPlayStation(const Pad& p, DIJOYSTATE* s, double push = 1, bool race = true) {
    DIJOYSTATE o = *s; const BYTE* b = o.rgbButtons;
    s->lZ = Scale(0.5 + (Part(o.lRx, p.r[RX]) - Part(o.lRy, p.r[RY])) / 2, p.r[Z]);
    s->lRx = Scale(Part(o.lZ, p.r[Z]), p.r[RX]); s->lRy = Scale(Part(o.lRz, p.r[RZ]), p.r[RY]); s->lRz = p.r[RZ].mid();
    memset(s->rgbButtons, 0, sizeof s->rgbButtons);
    s->rgbButtons[0] = b[1]; if (race) s->rgbButtons[2] = b[1]; s->rgbButtons[1] = b[3]; s->rgbButtons[4] = b[0]; s->rgbButtons[3] = b[2]; s->rgbButtons[5] = b[10];
    if (!race) {                                     // a stick at rest is never quite centred; in the menus, make it so
        if (fabs(Part(o.lX, p.r[X]) - 0.5) < 0.08) s->lX = p.r[X].mid();
        if (fabs(Part(o.lY, p.r[Y]) - 0.5) < 0.08) s->lY = p.r[Y].mid();
    }
    DWORD v = o.rgdwPOV[0];                          // the menus ignore the D-pad, so it acts as the left stick
    if (LOWORD(v) != 0xFFFF) {
        // like a real stick: ramps out (push 0..1) and stops just short of the end, as a jump straight to the
        // lowest value was ignored by the menus
        int x = v > 0 && v < 18000 ? 1 : v > 18000 ? -1 : 0, y = v > 27000 || v < 9000 ? -1 : v > 9000 && v < 27000 ? 1 : 0;
        s->lX = Scale(0.5 + x * 0.48 * push, p.r[X]); s->lY = Scale(0.5 + y * 0.48 * push, p.r[Y]);
    }
    s->rgdwPOV[0] = b[4] & ~b[5] & 0x80 ? 27000 : b[5] & ~b[4] & 0x80 ? 9000 : (DWORD)-1;   // L1 / R1
    return (b[9] & 0x80 ? K_ESC : 0) | (b[8] & 0x80 ? K_CAMERA : 0) | (b[11] & 0x80 ? K_BACK : 0);
}
// The boost meter fills at speed while the nose is held down (stick forward). Holding Cross in a race does that too,
// and letting go boosts. A short press is a plain confirm / boost, as before.
struct Charge { bool held, on; DWORD since, until; };
static void HoldToCharge(Charge& c, const Pad& p, DIJOYSTATE* s, bool cross, bool race, DWORD now) {
    if (!race) { c = {}; c.held = cross; c.since = now; return; }
    if (cross && !c.held) { c.since = now; c.on = false; c.until = 0; }
    if (cross && now - c.since >= 250) c.on = true;
    if (!cross && c.held && c.on) { c.until = now + 150; if (!c.until) c.until = 1; }
    c.held = cross;
    bool fire = !cross && c.until && (int)(c.until - now) > 0;
    if (!cross && !fire) { c.on = false; c.until = 0; return; }
    if (!c.on) return;
    LONG nose = Scale(0.02, p.r[Y]); if (s->lY > nose) s->lY = nose;
    s->rgbButtons[2] = fire ? 0x80 : 0;
}
// The menus ignore the first confirm after the selection has moved up or left. So that press is sent a second time,
// unless the menu reacted to the first: then the game has placed the pointer anew and `moves` has changed.
struct Again { bool armed, held, prev; int moves, phase; DWORD since; };
static void RepeatConfirm(Again& a, const Pad& p, DIJOYSTATE* s, bool race, int moves, DWORD now) {
    bool cross = (s->rgbButtons[0] & 0x80) != 0, prev = Part(s->lY, p.r[Y]) < 0.4 || Part(s->lX, p.r[X]) < 0.4;
    if (race || moves < 0) { a = {}; a.held = cross; a.moves = moves; return; }
    if (moves != a.moves) { a.moves = moves; a.phase = 0; a.armed = prev || a.prev; }
    a.prev = prev;
    if (cross && !a.held && a.armed) { a.armed = false; a.phase = 1; a.since = now; }
    a.held = cross;
    if (!a.phase) return;
    DWORD t = now - a.since;
    if (t >= 170) { a.phase = 0; return; }
    s->rgbButtons[0] = t >= 50 && t < 100 ? 0 : 0x80;
}
static int MenuMoves() {
    typedef int(__cdecl* F)(); static F f; if (!f) { HMODULE m = GetModuleHandleW(L"d3d9.dll"); if (m) f = (F)GetProcAddress(m, "RacerMenuMoves"); }
    return f ? f() : -1;
}
static bool InRace() {                               // our d3d9.dll knows whether the race HUD is on screen
    typedef int(__cdecl* F)(); static F f; if (!f) { HMODULE m = GetModuleHandleW(L"d3d9.dll"); if (m) f = (F)GetProcAddress(m, "RacerHudOn"); }
    return !f || f();
}
static bool InFront() { DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); return p == GetCurrentProcessId(); }
static void PressKeys(int want) {
    static int held; static const struct { int bit; WORD scan; } K[] = { { K_ESC, 0x01 }, { K_CAMERA, 0x1D }, { K_BACK, 0x10 } };   // Esc, Left Ctrl, Q
    if (!InFront()) want = 0;
    for (auto& k : K) if ((want ^ held) & k.bit) {
        INPUT i = {}; i.type = INPUT_KEYBOARD; i.ki.wScan = k.scan; i.ki.dwFlags = KEYEVENTF_SCANCODE | (want & k.bit ? 0 : KEYEVENTF_KEYUP); SendInput(1, &i, sizeof i);
    }
    held = want;
}

// ---- keyboard: Tab is "look back", so Alt+Tab must not leave it held
static void CleanKeys(BYTE* k) { if ((k[DIK_LMENU] | k[DIK_RMENU]) & 0x80) k[DIK_TAB] = 0; }

// ---- device hooks
typedef HRESULT(WINAPI* QI_t)(void*, REFIID, void**);
typedef HRESULT(WINAPI* Simple_t)(void*);
typedef HRESULT(WINAPI* State_t)(void*, DWORD, void*);
typedef HRESULT(WINAPI* Data_t)(void*, DWORD, DIDEVICEOBJECTDATA*, DWORD*, DWORD);
typedef HRESULT(WINAPI* Create_t)(void*, REFGUID, void**, IUnknown*);
struct Vt { void** at; QI_t qi; Simple_t acquire, poll; State_t state; Data_t data; Create_t create; };
struct Dev { void* obj; int kind; bool sony; Pad pad; bool ranged, lost; DWORD tried; bool down[256]; DWORD calls; };
static Vt g_vt[16]; static int g_vts; static Dev g_dev[32]; static int g_devs;
static Vt* VtOf(void* o) { void** v = *(void***)o; for (int i = 0; i < g_vts; i++) if (g_vt[i].at == v) return &g_vt[i]; return nullptr; }
static Dev* DevOf(void* o) { for (int i = g_devs; i-- > 0;) if (g_dev[i].obj == o) return &g_dev[i]; return nullptr; }
static void* Swap(void** v, int i, void* f) { DWORD old; VirtualProtect(&v[i], 4, PAGE_EXECUTE_READWRITE, &old); void* p = v[i]; v[i] = f; VirtualProtect(&v[i], 4, old, &old); return p; }

static void ReadRanges(Dev* d) {
    if (d->ranged) return; auto o = (IDirectInputDeviceA*)d->obj;
    for (int i = 0; i < 6; i++) {
        DIPROPRANGE r = { { sizeof r, sizeof(DIPROPHEADER), (DWORD)(i * 4), DIPH_BYOFFSET }, 0, 0 };
        d->pad.r[i] = SUCCEEDED(o->GetProperty(DIPROP_RANGE, &r.diph)) && r.lMax > r.lMin ? Range{ r.lMin, r.lMax } : Range{ 0, 65535 };
    }
    d->ranged = true; Log("controller ranges X %ld..%ld Z %ld..%ld RX %ld..%ld", d->pad.r[X].lo, d->pad.r[X].hi, d->pad.r[Z].lo, d->pad.r[Z].hi, d->pad.r[RX].lo, d->pad.r[RX].hi);
}
static bool Retry(Dev* d, Vt* v) {                   // try to get a lost device back, at most twice a second
    DWORD n = GetTickCount(); if (n - d->tried < 500) return false; d->tried = n; return SUCCEEDED(v->acquire(d->obj));
}
static void Lost(Dev* d, bool lost, HRESULT hr) { if (d->lost != lost) { d->lost = lost; Log("%s %s (%lx)", d->kind == DIDEVTYPE_JOYSTICK ? "controller" : "keyboard", lost ? "lost" : "back", hr); } }

static HRESULT WINAPI MyState(void* o, DWORD n, void* b) {
    Vt* v = VtOf(o); Dev* d = DevOf(o); HRESULT hr = v->state(o, n, b);
    if (!d || !b) return hr;
    if (d->calls++ == 0) Log("game reads device type %d by state, %lu bytes, hr=%lx", d->kind, n, hr);
    if (d->kind == DIDEVTYPE_JOYSTICK && (n == sizeof(DIJOYSTATE) || n == sizeof(DIJOYSTATE2))) {
        if (FAILED(hr) && Retry(d, v)) hr = v->state(o, n, b);
        auto s = (DIJOYSTATE*)b; 
        if (SUCCEEDED(hr)) ReadRanges(d);
        // a pad that has just been unplugged can briefly read as every axis at its minimum
        bool gone = FAILED(hr) || (d->sony && s->lX == d->pad.r[X].lo && s->lY == d->pad.r[Y].lo && s->lZ == d->pad.r[Z].lo && s->lRz == d->pad.r[RZ].lo);
        Lost(d, gone, hr);
        if (gone) { if (!d->ranged) for (Range& r : d->pad.r) r = { 0, 65535 }; memset(b, 0, n); Neutral(d->pad, s); if (d->sony && g_ps) PressKeys(0); return DI_OK; }
        if (d->sony && g_ps) {
            static DWORD pov = (DWORD)-1, since; DWORD now = GetTickCount(), v = s->rgdwPOV[0]; bool change = v != pov;
            if (change) { pov = v; since = now; }
            static Charge charge; bool race = InRace(), cross = (s->rgbButtons[1] & 0x80) != 0;
            PressKeys(FromPlayStation(d->pad, s, min(1.0, 0.35 + (now - since) / 90.0), race));
            HoldToCharge(charge, d->pad, s, cross, race, now);
            static Again again; RepeatConfirm(again, d->pad, s, race, MenuMoves(), now);
            static BYTE last[32]; for (int i = 0; i < 6; i++) if ((s->rgbButtons[i] ^ last[i]) & 0x80) Log("button %d %s", i + 1, s->rgbButtons[i] & 0x80 ? "down" : "up"); memcpy(last, s->rgbButtons, 32);
            if (change) Log("d-pad %d, sent as X=%ld Y=%ld", (int)v, s->lX, s->lY);
        }
    } else if (d->kind == DIDEVTYPE_KEYBOARD && n == 256) {
        if (FAILED(hr) && Retry(d, v)) hr = v->state(o, n, b);
        Lost(d, FAILED(hr), hr);
        if (FAILED(hr)) { memset(b, 0, n); return DI_OK; }
        CleanKeys((BYTE*)b);
    }
    return hr;
}
static HRESULT WINAPI MyData(void* o, DWORD sz, DIDEVICEOBJECTDATA* e, DWORD* cnt, DWORD fl) {
    Vt* v = VtOf(o); Dev* d = DevOf(o); DWORD room = cnt ? *cnt : 0; HRESULT hr = v->data(o, sz, e, cnt, fl);
    if (!d) return hr;
    if (d->calls++ == 0) Log("game reads device type %d by events, hr=%lx", d->kind, hr);
    if (d->kind != DIDEVTYPE_KEYBOARD || !e || !cnt || (fl & DIGDD_PEEK)) return hr;
    if (FAILED(hr)) { Lost(d, true, hr); Retry(d, v);
        DWORD k = 0; for (int i = 0; i < 256 && k < room; i++) if (d->down[i]) { d->down[i] = false; auto x = (DIDEVICEOBJECTDATA*)((BYTE*)e + sz * k++); memset(x, 0, sz); x->dwOfs = i; x->dwTimeStamp = GetTickCount(); }
        *cnt = k; return DI_OK; }                    // let go of every key the game still thinks is held
    Lost(d, false, hr);
    for (DWORD i = 0; i < *cnt; i++) { auto x = (DIDEVICEOBJECTDATA*)((BYTE*)e + sz * i); if (x->dwOfs > 255) continue;
        if (x->dwOfs == DIK_TAB && (x->dwData & 0x80) && (d->down[DIK_LMENU] || d->down[DIK_RMENU])) x->dwData = 0;
        d->down[x->dwOfs] = (x->dwData & 0x80) != 0; }
    return hr;
}
static HRESULT WINAPI MyAcquire(void* o) { Vt* v = VtOf(o); Dev* d = DevOf(o); HRESULT hr = v->acquire(o); return FAILED(hr) && d && d->kind == DIDEVTYPE_JOYSTICK ? DI_OK : hr; }
static HRESULT WINAPI MyPoll(void* o) { Vt* v = VtOf(o); Dev* d = DevOf(o); HRESULT hr = v->poll(o); return FAILED(hr) && d && d->kind == DIDEVTYPE_JOYSTICK ? DI_OK : hr; }
static void HookDevice(void* o, int kind, bool sony);
static HRESULT WINAPI MyDevQI(void* o, REFIID r, void** out) {
    HRESULT hr = VtOf(o)->qi(o, r, out); Dev* d = DevOf(o);
    if (SUCCEEDED(hr) && out && *out && d && *out != o) { bool two = r == IID_IDirectInputDevice2A; if (two || r == IID_IDirectInputDeviceA) HookDevice(*out, d->kind, d->sony); }
    else if (SUCCEEDED(hr) && r == IID_IDirectInputDevice2A) { Vt* v = VtOf(o); if (!v->poll) v->poll = (Simple_t)Swap(v->at, 25, (void*)MyPoll); }
    return hr;
}
static void HookDevice(void* o, int kind, bool sony) {
    if (!VtOf(o)) {
        if (g_vts == 16) return; Vt& v = g_vt[g_vts]; v = {}; v.at = *(void***)o;
        v.qi = (QI_t)v.at[0]; v.acquire = (Simple_t)v.at[7]; v.state = (State_t)v.at[9]; v.data = (Data_t)v.at[10]; g_vts++;
        Swap(v.at, 0, (void*)MyDevQI); Swap(v.at, 7, (void*)MyAcquire); Swap(v.at, 9, (void*)MyState); Swap(v.at, 10, (void*)MyData);
    }
    Dev* d = DevOf(o); if (!d) { if (g_devs == 32) return; d = &g_dev[g_devs++]; } *d = {}; d->obj = o; d->kind = kind; d->sony = sony;
}
static HRESULT WINAPI MyCreateDevice(void* di, REFGUID g, void** out, IUnknown* u) {
    HRESULT hr = VtOf(di)->create(di, g, out, u);
    if (SUCCEEDED(hr) && out && *out) {
        DIDEVICEINSTANCEA i = { sizeof i }; 
        if (SUCCEEDED(((IDirectInputDeviceA*)*out)->GetDeviceInfo(&i))) { int kind = i.dwDevType & 0xFF; bool sony = LOWORD(i.guidProduct.Data1) == 0x054C;
            Log("game opened device type %d, vendor/product %08lx", kind, i.guidProduct.Data1);
            if (kind == DIDEVTYPE_JOYSTICK || kind == DIDEVTYPE_KEYBOARD) HookDevice(*out, kind, sony); }
    }
    return hr;
}
static HRESULT HookInput(HRESULT hr, void** o) {
    if (SUCCEEDED(hr) && o && *o && !VtOf(*o) && g_vts < 16) { Vt& v = g_vt[g_vts]; v = {}; v.at = *(void***)*o; v.create = (Create_t)v.at[3]; g_vts++; Swap(v.at, 3, (void*)MyCreateDevice); }
    return hr;
}
template <class F> static F Get(const char* n) { Settings(); Load(); return g_real ? (F)GetProcAddress(g_real, n) : nullptr; }
extern "C" HRESULT WINAPI My_DirectInputCreateA(HINSTANCE i, DWORD v, void** o, IUnknown* u) { auto f = Get<HRESULT(WINAPI*)(HINSTANCE, DWORD, void**, IUnknown*)>("DirectInputCreateA"); return f ? HookInput(f(i, v, o, u), o) : E_FAIL; }
extern "C" HRESULT WINAPI My_DirectInputCreateW(HINSTANCE i, DWORD v, void** o, IUnknown* u) { auto f = Get<HRESULT(WINAPI*)(HINSTANCE, DWORD, void**, IUnknown*)>("DirectInputCreateW"); return f ? f(i, v, o, u) : E_FAIL; }
extern "C" HRESULT WINAPI My_DirectInputCreateEx(HINSTANCE i, DWORD v, REFIID r, void** o, IUnknown* u) { auto f = Get<HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*)>("DirectInputCreateEx"); return f ? f(i, v, r, o, u) : E_FAIL; }
