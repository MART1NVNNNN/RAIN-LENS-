// RainLens 1.1.1 by Martin Pham. Rain on the camera lens for GTA VI PC ports. GPL-3.0-or-later.
// A ViceHook/VISE script reads the weather, the camera and the car; sim.h moves the drops. They are drawn by RainLens.fx where
// ReShade runs, and by fx12.h straight on the game's picture where it does not. tables.h (settings, words, shader) comes from gen.py.
#define ImTextureID ImU64
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include "imgui.h"
#include "reshade.hpp"
#include "tables.h"
#include "sim.h"
#include "fx12.h"
#include "own12.h"
#include "input.h"
#include "qr.h"
#include "road.h"
enum { TEST = 6, TABN = 7 };     // the pages: the last one is Test, which is never saved
using namespace reshade::api;
#define VERSION "1.1.1"
extern "C" __declspec(dllexport) const char *NAME = "Rain Lens";
extern "C" __declspec(dllexport) const char *DESCRIPTION = "Rain on the camera lens and really wet roads.";

static HMODULE g_me; static wchar_t g_dir[MAX_PATH];
static double Now() { static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER t; QueryPerformanceCounter(&t); return double(t.QuadPart) / double(f.QuadPart); }
static float Clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
// Nothing here writes or searches on the game's threads (that is what made MTVI hitch): one quiet thread of its own does the log, the
// settings and the look for ReShade
static SRWLOCK g_ll = SRWLOCK_INIT; static char g_lb[16384]; static int g_ln = 0;
static void Log(const char *f, ...) {
    char t[700]; SYSTEMTIME m; GetLocalTime(&m); int n = snprintf(t, sizeof t, "%02d:%02d:%02d ", m.wHour, m.wMinute, m.wSecond); va_list a; va_start(a, f); n += vsnprintf(t + n, sizeof t - n - 2, f, a); va_end(a); if (n > (int)sizeof t - 2) n = sizeof t - 2; t[n++] = '\n';
    AcquireSRWLockExclusive(&g_ll); if (g_ln + n < (int)sizeof g_lb) { memcpy(g_lb + g_ln, t, n); g_ln += n; } ReleaseSRWLockExclusive(&g_ll);
}
static void FlushLog() {
    static char o[16384]; static bool first = true; static int total = 0; AcquireSRWLockExclusive(&g_ll); const int n = g_ln; memcpy(o, g_lb, n); g_ln = 0; ReleaseSRWLockExclusive(&g_ll); if (!n || total > 600000) return; total += n;
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%lsRainLens.log", g_dir); if (FILE *h = _wfopen(p, first ? L"wb" : L"ab")) { first = false; fwrite(o, 1, n, h); fclose(h); }
}

// ---- Settings (RainLens.ini beside this file) ----
static std::atomic<float> V[COUNT]; static std::atomic<int> g_key{VK_OEM_5}, g_vi{0}; static std::atomic<bool> g_dirty{false}; static std::atomic<double> g_dirtyAt{0};
static const wchar_t *SEC = L"RainLens3";
static void IniPath(wchar_t *p) { swprintf(p, MAX_PATH, L"%lsRainLens.ini", g_dir); }
static void Load() {
    wchar_t p[MAX_PATH]; IniPath(p); for (int i = 0; i < COUNT; i++) V[i] = ROWS[i].def;
    const int k = GetPrivateProfileIntW(SEC, L"MenuKey", VK_OEM_5, p); if (k > 0 && k < 255) g_key = k;
    g_vi = GetPrivateProfileIntW(SEC, L"Language", PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_VIETNAMESE ? 1 : 0, p) ? 1 : 0;
    for (int i = 0; i < COUNT; i++) { if (ROWS[i].page == TEST) continue; wchar_t n[32], b[32]; MultiByteToWideChar(CP_UTF8, 0, ROWS[i].key, -1, n, 32); GetPrivateProfileStringW(SEC, n, L"", b, 32, p); if (b[0]) { const float v = (float)_wtof(b); if (v == v) V[i] = Clamp(v, ROWS[i].lo, ROWS[i].hi); } }
    { wchar_t b[8]; GetPrivateProfileStringW(SEC, L"CentreY", L"", b, 8, p); if (!b[0]) V[K_Sway] = ROWS[K_Sway].def; }     // 0.3 pushed the water sideways too much
}
static void Save() {
    wchar_t p[MAX_PATH], b[32]; IniPath(p); swprintf(b, 32, L"%d", g_key.load()); WritePrivateProfileStringW(SEC, L"MenuKey", b, p); WritePrivateProfileStringW(SEC, L"Language", g_vi ? L"1" : L"0", p);
    for (int i = 0; i < COUNT; i++) { if (ROWS[i].page == TEST) continue; wchar_t n[32]; MultiByteToWideChar(CP_UTF8, 0, ROWS[i].key, -1, n, 32); swprintf(b, 32, ROWS[i].kind == 's' ? L"%.0f" : L"%.2f", (double)V[i].load()); WritePrivateProfileStringW(SEC, n, b, p); }
}
static void Changed() { g_dirtyAt = Now(); g_dirty = true; }
static int g_pre = 0; static std::atomic<bool> g_fresh{false};
static void Apply(int n) { g_pre = n; for (int i = 0; i < COUNT; i++) if (ROWS[i].page >= 1 && ROWS[i].page <= 4 && i != K_Classic && i != K_Nfs && i != K_Steady && i != K_SteadyAt) V[i] = ROWS[i].def; for (int i = 0; i < PRESETS[n].n; i++) V[PRESETS[n].set[i].k] = PRESETS[n].set[i].v; g_fresh = true; Changed(); }
static int Mode() { return V[K_Nfs] < 0.5f ? 0 : V[K_Classic] < 0.5f ? 1 : 2; }      // drops, NFS discs, both
static void SetMode(int m) { V[K_Classic] = m != 1 ? 1.f : 0.f; V[K_Nfs] = m != 0 ? 1.f : 0.f; g_fresh = true; Changed(); }
static void Format(char *b, size_t n, int i) { const float v = V[i]; if (ROWS[i].kind == 'k') snprintf(b, n, "%d km/h", (int)(v * 160 + .5f)); else if (ROWS[i].kind == 't') snprintf(b, n, ROWS[i].hi > 60 ? "%.0f s" : "%.1f s", v); else snprintf(b, n, "%d%%", (int)(v * 100 + .5f)); }
static float StepOf(int i) { return ROWS[i].kind == 't' ? (ROWS[i].hi > 60 ? 5.f : 0.5f) : ROWS[i].kind == 'k' ? 0.0625f : 0.05f; }

// ---- The game (ViceHook's functions by name, so VISE's ViceHook.dll does too) ----
struct VhMouse { uint32_t size; float x, y; BOOL inside; uint32_t buttons; int32_t wheel; }; struct V3 { float x, y, z, w; }; struct Ent { uint64_t a, b; };
typedef void (*KeyFn)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL); typedef void (*PresentFn)(const Present12 *, void *);
static struct { void (*reg)(HMODULE, void (*)()); void (*unreg)(HMODULE); void (*wait)(DWORD); void (*init)(uint64_t); void (*push)(uint64_t); uint64_t *(*call)(); BOOL (*exists)(uint64_t); void (*key)(KeyFn); void (*unkey)(KeyFn); void (*note)(const char *);
    void (*rect)(float, float, float, float, uint32_t); void (*text)(const char *, float, float, float, uint32_t, int); float (*width)(const char *, float); void (*poly)(const float *, int, uint32_t); void (*grad)(float, float, float, float, uint32_t, uint32_t, int, float, float); void (*block)(int); void (*blockIn)(uint32_t);
    int (*present)(PresentFn, void *); BOOL (*unpresent)(int); BOOL (*mouse)(VhMouse *); BOOL (*tcGet)(uint32_t, float *); BOOL (*tcSet)(uint32_t, float); void (*tcClear)(uint32_t); int (*own)(HMODULE, const char *, uint32_t); BOOL (*disown)(int); } vh;
static void Push(uint64_t c) { vh.push(c); }
static void Push(float f) { uint64_t c = 0; memcpy(&c, &f, 4); vh.push(c); }
static void Push(int i) { uint64_t c = 0; memcpy(&c, &i, 4); vh.push(c); }
static void Push(const V3 &v) { uint64_t c[2]; memcpy(c, &v, 16); vh.push(c[0]); vh.push(c[1]); }
static void Push(const Ent &e) { vh.push(e.a); vh.push(e.b); }
template <class T, class... A> static T N(uint64_t id, A... a) { T o{}; vh.init(id); (Push(a), ...); uint64_t *r = vh.call(); if (r) memcpy(&o, r, sizeof(T)); return o; }
static constexpr uint64_t kRain = 0x3ECFDDB46CE4A0B3, kCam = 0x13D4BE90ACAD1FDA, kRot = 0x7A22D9359FD97A42, kFirst = 0x6BA55EF6A2A154F5, kPed = 0x6471F11FF69D8A77, kProbe = 0x5CE1AA79C886F927, kHit = 0xAEF704E212175383, kSpeed = 0x5ACC207E04945AEF, kInCar = 0xE2DA35F466854298, kUsing = 0xE5D157829F6B52FE, kProbeA = 0xC22B06F181160A27;
static std::atomic<double> g_drawWorst{0}; static std::atomic<float> g_rain{0}, g_want{0}, g_speed{0}, g_yaw{0}, g_wetNow{0}; static std::atomic<bool> g_roof{false}, g_fp{false}, g_car{false}; static std::atomic<double> g_beat{0};
enum { NONE, RESHADE, OWN }; static std::atomic<int> g_mode{NONE}; static std::atomic<bool> g_found{false}; static std::atomic<double> g_drawn{0}, g_modeAt{0}; static bool g_addon = false; static int g_present = 0; static std::atomic<const char *> g_error{nullptr};

static Road g_road; static std::atomic<int> g_ground{0}; static std::atomic<unsigned char *> g_game{nullptr};      // the ground: 1 this is the game it knows, -1 it is not

// ---- The mod's own menu, drawn by ViceHook. The look follows Suspect's F10 menu: dark blue glass, ice blue for what is on ----
static std::atomic<bool> g_open{false}; static std::atomic<int> g_light{0};      // the exposure: 1 it can be held, -1 this port has no such values
// Measured in pixels of a 1080 lines high screen
static std::atomic<float> g_aspect{16.f / 9}; static constexpr float PX = 16, PY = 16, PW = 540, PITCH = 40, TOP = 150, RT = PX + PW - 24, LF = PX + 24, PH = TOP - PY + 12 * PITCH + 118;
static constexpr uint32_t cGround = 0x091727EC, cLift = 0x132F52F0, cTrack = 0x3A4D68FF, cLine = 0x2A3C55FF, cRim = 0x6F8BA8FF, cBorder = 0x9AE2FF99, cAcc = 0x9AE2FFFF, cWhite = 0xF8FAFFFF, cText = 0xC3D1E4FF, cDim = 0x93A3BBFF, cWarn = 0xF2D29BFF, cErr = 0xF2A0A8FF;
static float X(float x) { return x / (1080 * g_aspect); }
static void Box(float x, float y, float w, float h, float rad, uint32_t c) {
    if (rad <= 0 || !vh.poly) { vh.rect(X(x), y / 1080, X(w), h / 1080, c); return; }
    float p[64]; int n = 0; rad = fminf(rad, fminf(w, h) / 2);
    for (int q = 0; q < 4; q++) for (int i = 0; i < 8; i++) { const float a = (q * 90 + i * 90 / 7.f) * 0.01745329f, cx = q == 0 || q == 3 ? x + w - rad : x + rad, cy = q < 2 ? y + h - rad : y + rad; p[n++] = X(cx + cosf(a) * rad); p[n++] = (cy + sinf(a) * rad) / 1080; }
    vh.poly(p, 32, c);
}
static void Rim(float x, float y, float w, float h, float rad, uint32_t c) {
    if (vh.grad) { vh.grad(X(x), y / 1080, X(w), h / 1080, c, c, 0, rad / 1080, 1.f / 1080); return; }
    vh.rect(X(x + rad), y / 1080, X(w - 2 * rad), 1.f / 1080, c); vh.rect(X(x + rad), (y + h - 1) / 1080, X(w - 2 * rad), 1.f / 1080, c); vh.rect(X(x), (y + rad) / 1080, X(1), (h - 2 * rad) / 1080, c); vh.rect(X(x + w - 1), (y + rad) / 1080, X(1), (h - 2 * rad) / 1080, c);
}
static void Txt(const char *t, float x, float mid, float size, uint32_t c, int al = 0) { vh.text(t, X(x), (mid - size * 0.97f) / 1080, size * 1.33f / 1080, c, al); }   // size as in a font, mid the middle of the line
static float Wide(const char *t, float size) { return vh.width ? vh.width(t, size * 1.33f / 1080) * 1080 * g_aspect : (float)strlen(t) * size * 0.52f; }
static void Tip(const char *t, float x, float mid, float w) {      // one line, or two when it is longer than the panel
    float z = 14; if (Wide(t, z) <= w) { Txt(t, x, mid, z, cText); return; } char b[400];
    for (;; z -= 0.5f) { int cut = 0; for (int i = 0; t[i] && i < 399; i++) if (t[i] == ' ') { memcpy(b, t, i); b[i] = 0; if (Wide(b, z) > w) break; cut = i; } if (!cut || (Wide(t + cut + 1, z) > w && z > 10)) { if (z > 10) continue; } memcpy(b, t, cut); b[cut] = 0; Txt(b, x, mid - 9, z, cText); Txt(t + cut + (cut > 0), x, mid + 10, z, cText); return; } }
enum { iTabs = -1, iPreset = -2, iLanguage = -3, iMode = -4, iDiscord = -5, iKofi = -6, iQr = -7 }; static std::atomic<bool> g_qr{false}; static constexpr float QX = PX + PW + 12, QM = 9, QW = 41 * QM + 48, QH = QW + 118;      // the QR code: for supporters in Vietnam, so only in Vietnamese
static DWORD WINAPI OpenThread(LPVOID u) { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); ShellExecuteW(nullptr, L"open", (LPCWSTR)u, nullptr, nullptr, SW_SHOWNORMAL); CoUninitialize(); return 0; }
static void Open(int i) {      // only when the player presses Enter on the row; the page opens in the browser, behind the game
    if (i == iQr) { g_qr = !g_qr; return; } static double last = -9; if (Now() - last < 2) return; last = Now(); if (HANDLE h = CreateThread(nullptr, 0, OpenThread, (LPVOID)(i == iDiscord ? L"https://discord.gg/yZSrn2qQXQ" : L"https://ko-fi.com/mart1nvn"), 0, nullptr)) CloseHandle(h);
    if (vh.note) vh.note(g_vi ? "Đã mở trong trình duyệt, bấm Alt+Tab để xem" : "Opened in your browser, press Alt+Tab to see it");
}
static int g_tab = 0, g_sel = 1, g_n = 0, g_items[20]; static std::atomic<int> g_hold{0}; static double g_rep = 0;
static void Items() { g_n = 0; g_items[g_n++] = iTabs; if (g_tab == 0) g_items[g_n++] = iMode, g_items[g_n++] = iPreset; for (int i = 0; i < COUNT; i++) if (ROWS[i].page == g_tab) g_items[g_n++] = i; if (g_tab == 0) g_items[g_n++] = iLanguage, g_items[g_n++] = iDiscord, g_items[g_n++] = iKofi; if (g_tab == 0 && g_vi) g_items[g_n++] = iQr; }
static void Tab(int d) { g_tab = (g_tab + d + TABN) % TABN; Items(); if (g_sel >= g_n) g_sel = g_n - 1; }
static int KeyDir(DWORD k) { return k == VK_LEFT || k == 0xCD ? -1 : k == VK_RIGHT || k == 0xCE ? 1 : k == VK_UP || k == 0xCB ? -2 : k == VK_DOWN || k == 0xCC ? 2 : 0; }
static void Move(int d, bool held) {
    Items(); if (d == 2 || d == -2) { g_sel = (g_sel + d / 2 + g_n) % g_n; return; }
    const int i = g_items[g_sel]; if (i < 0) { if (held) return; if (i == iTabs) Tab(d); else if (i == iMode) SetMode((Mode() + d + 3) % 3); else if (i == iPreset) Apply((g_pre + d + 4) % 4); else if (i == iLanguage) { g_vi = !g_vi; Changed(); } return; }
    if (ROWS[i].kind == 's') { if (!held) V[i] = d > 0 ? 1.f : 0.f; } else { const float s = StepOf(i); V[i] = Clamp(roundf((V[i] + d * s) / s) * s, ROWS[i].lo, ROWS[i].hi); }
    if (ROWS[i].page != TEST) Changed();
}
static void OnKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL was, BOOL up) {
    const int d = KeyDir(key); if (up) { if (d && d == g_hold) g_hold = 0; return; } if (was) return;
    if ((int)key == g_key) {
        if (GetAsyncKeyState(VK_CONTROL) < 0) { const bool on = V[K_TestRain] > 0; V[K_TestRain] = on ? 0.f : 1.f; if (vh.note) vh.note(g_vi ? (on ? "Rain Lens: tắt mưa thử" : "Rain Lens: bật mưa thử") : (on ? "Rain Lens: test rain off" : "Rain Lens: test rain on")); return; }
        g_open = !g_open; g_hold = 0; return; }
    if (!g_open) return; Items();
    if (d) { g_hold = d; g_rep = Now() + 0.35; Move(d, false); return; }
    if (key == VK_BACK || key == 0xC4) { g_open = false; return; }
    if (key == VK_TAB) { Tab(1); return; }
    if (key == VK_RETURN || key == 0xC3) { const int i = g_items[g_sel]; if (i <= iDiscord) Open(i); else if (i < 0) Move(1, false); else { V[i] = ROWS[i].kind == 's' ? (V[i] > 0.5f ? 0.f : 1.f) : ROWS[i].def; if (ROWS[i].page != TEST) Changed(); } }
}
// The pointer, in pixels of a 1080 lines high screen
static struct { float x, y, lx, ly; bool dn, hit, held, moved, raw; int wheel; } mo; static int g_drag = -1;
static void Mouse(bool fresh) {
    static LONG rx, ry, hits, wheel, sum; static int vwheel; VhMouse m = {sizeof m}; const bool have = vh.mouse && vh.mouse(&m); const float w = 1080 * g_aspect; const bool was = mo.dn; float x = m.x * w, y = m.y * 1080; bool dn = have && (m.buttons & 1); int wh = 0;
    if (fresh) { mo.raw = false; mo.lx = mo.ly = -9; sum = rm_sum; hits = rm_hits; wheel = rm_wheel; vwheel = m.wheel; mo.dn = true; g_drag = -1; if (!have) x = w * 0.35f, y = 400; }
    if (!mo.raw && have && fabsf(x - mo.lx) + fabsf(y - mo.ly) > 1) sum = rm_sum;                  // the pointer moves: all well
    if (!mo.raw && !fresh && rm_sum - sum > 200) { mo.raw = true; rx = rm_x; ry = rm_y; hits = rm_hits; wheel = rm_wheel; Log("the pointer stands still: Rain Lens moves its own"); }
    if (mo.raw) { const LONG a = rm_x, b = rm_y; x = Clamp(mo.x + (a - rx) * 0.75f, 0, w); y = Clamp(mo.y + (b - ry) * 0.75f, 0, 1080); rx = a; ry = b; const LONG n = rm_hits; dn = rm_btn || n != hits; hits = n; wh = (rm_wheel - wheel) / 120; wheel += wh * 120; }
    else if (have) { wh = (m.wheel - vwheel) / 120; vwheel += wh * 120; }
    mo.moved = !fresh && fabsf(x - mo.lx) + fabsf(y - mo.ly) > 1; mo.x = mo.lx = x; mo.y = mo.ly = y; if (!fresh) { mo.hit = dn && !was; mo.dn = dn; } else mo.hit = false; mo.wheel = wh; if (!mo.dn) g_drag = -1; }
static bool In(float x, float y, float w, float h) { return mo.x >= x && mo.x < x + w && mo.y >= y && mo.y < y + h; }
static void Pointer() { if (!mo.raw && !InPinned()) return; const float a = mo.x, b = mo.y; if (!vh.poly) { Box(a - 3, b - 3, 6, 6, 0, cWhite); return; }
    static const float P[14] = {0, 0, 0, 20, 5, 15.5f, 8.2f, 23, 11.4f, 21.6f, 8.2f, 14.4f, 14.4f, 14.4f}; float p[14], q[14]; for (int i = 0; i < 7; i++) { p[i * 2] = X(a + P[i * 2]); p[i * 2 + 1] = (b + P[i * 2 + 1]) / 1080; q[i * 2] = X(a + (P[i * 2] - 5) * 1.28f + 5); q[i * 2 + 1] = (b + (P[i * 2 + 1] - 11) * 1.14f + 11) / 1080; } vh.poly(q, 7, 0x020307FF); vh.poly(p, 7, cWhite); }
static void Menu() {
    static bool shown = false; static int owner = 0; const bool open = g_open && vh.rect && vh.text && (r_gaks(VK_MENU) >= 0 || shown);
    if (open != shown) { shown = open; g_qr = false; if (open) { const int n = InStart(); static bool once = false; if (!once) { once = true; Log("menu: %d of the port's keyboard and mouse reads covered, window %s, owner %s", n, in_wnd ? "ok" : "not found", vh.own ? "yes" : "no"); } InSet(true); if (vh.own && vh.disown) owner = vh.own(g_me, "Rain Lens", 1 | 2 | 8); Mouse(true); } else { InSet(false); if (owner) vh.disown(owner); owner = 0; g_hold = 0; } }
    if (!open) return; if (vh.blockIn && !owner) vh.blockIn(1 | 2 | 8); Mouse(false);
    if (g_hold && Now() > g_rep) { g_rep = Now() + 0.05; Move(g_hold, true); }
    Items(); const int L = g_vi; char b[160]; const double now = Now();
    Box(PX, PY, PW, PH, 16, cGround); if (vh.grad) vh.grad(X(PX), PY / 1080, X(PW), PH * 0.4f / 1080, 0x1A3A62A0, 0x0E223B00, 0, 16.f / 1080, 0); Rim(PX, PY, PW, PH, 16, cBorder);
    Txt("RAIN LENS", LF, PY + 30, 23, cWhite); Txt("by Martin Pham", RT - 42, PY + 31, 13.5f, cDim, 2);
    { const bool h = In(RT - 28, PY + 14, 32, 32); Box(RT - 28, PY + 14, 32, 32, 8, h ? cLift : 0x3A4D6880); Txt("X", RT - 12, PY + 30, 14, h ? cWhite : cText, 1); if (h && mo.hit) { g_open = false; return; } }
    const char *err = g_error; const int mode = g_mode;
    if (err) { snprintf(b, sizeof b, "%s%.90s", L ? "Không vẽ được: " : "Can't draw: ", err); Txt(b, LF, PY + 58, 13.5f, cErr); }
    else if (mode != NONE && now - g_drawn > 3 && now - g_modeAt > 8) Txt(L ? "Bản game này không cho vẽ lên khung hình" : "This port does not let Rain Lens reach its picture", LF, PY + 58, 13.5f, cErr);
    else { snprintf(b, sizeof b, L ? "Mưa %d%%     Kính ướt %d%%     %d km/h%s" : "Rain %d%%     Lens %d%%     %d km/h%s", (int)(g_rain * 100 + .5f), (int)(g_wetNow * 100 + .5f), (int)(g_speed * 160), g_roof ? (L ? "     Có mái che" : "     Under a roof") : g_fp ? (L ? "     Góc nhìn thứ nhất" : "     First person") : ""); Txt(b, LF, PY + 58, 13.5f, cText); }
    float x = LF - 8, all = 0; for (auto &t : TABS) all += Wide(t[L], 14.5f); const float gap = Clamp((PW - 32 - all) / TABN - 2, 4, 22);      // both rows shrink their gaps to stay inside the panel
    for (int t = 0; t < TABN; t++) { const float w = Wide(TABS[t][L], 14.5f) + gap; const bool h = In(x, PY + 78, w, 30); if (h && mo.hit) { g_tab = t; g_sel = 1; Items(); } if (h && t != g_tab) Box(x, PY + 78, w, 30, 15, 0xF8FAFF14); if (t == g_tab) { Box(x, PY + 78, w, 30, 15, 0xF8FAFF26); Rim(x, PY + 78, w, 30, 15, g_items[g_sel] == iTabs ? cAcc : 0xF8FAFF66); } Txt(TABS[t][L], x + w / 2, PY + 93, 14.5f, t == g_tab ? cWhite : cDim, 1); x += w + 2; }
    Box(PX, TOP - 14, PW, 1, 0, cLine); float y = TOP - 4;
    for (int n = 1; n < g_n; n++, y += PITCH) {
        const int i = g_items[n]; const bool sel = n == g_sel; const float mid = y + PITCH / 2;
        if (In(PX + 10, y, PW - 20, PITCH)) {
            if (mo.moved && g_drag < 0) g_sel = n;
            if (mo.hit) { g_sel = n; if (i <= iDiscord) { if (mo.x > RT - 220) Open(i); } else if (i < 0) { if (mo.x > RT - 220) { if (i == iPreset || i == iMode) Move(mo.x > RT - 110 ? 1 : -1, false); else Move(1, false); } } else if (ROWS[i].kind == 's') { V[i] = V[i] > 0.5f ? 0.f : 1.f; Changed(); } else if (mo.x > LF + 212) g_drag = i; }
            if (mo.wheel && i >= 0 && ROWS[i].kind != 's') { g_sel = n; Move(mo.wheel > 0 ? 1 : -1, true); } }
        if (i >= 0 && g_drag == i) { const Row &r = ROWS[i]; const float u = r.kind == 't' ? (r.hi > 60 ? 1.f : 0.1f) : 0.01f; V[i] = Clamp(roundf((r.lo + Clamp((mo.x - LF - 226) / 186, 0, 1) * (r.hi - r.lo)) / u) * u, r.lo, r.hi); g_sel = n; if (r.page != TEST) Changed(); }
        if (sel) { Box(PX + 10, y + 1, PW - 20, PITCH - 2, 10, cLift); Box(PX + 10, y + 10, 3, PITCH - 20, 1.5f, cAcc); } else if (n + 1 < g_n && n + 1 != g_sel) Box(LF, y + PITCH, RT - LF, 1, 0, cLine);
        if (i <= iDiscord) { const bool dc = i == iDiscord, qr = i == iQr; Txt(qr ? "Ủng hộ từ Việt Nam" : dc ? (L ? "Cộng đồng MTVI" : "MTVI community") : (L ? "Ủng hộ tác giả" : "Support the author"), LF, mid, 16, cWhite); const float w = 220, q = RT - w; Box(q, mid - 15, w, 30, 15, qr ? 0x0E8F6BFF : dc ? 0x5865F2FF : 0xFF5E5BFF); if (sel) Rim(q - 2, mid - 17, w + 4, 34, 17, cWhite); Txt(qr ? (g_qr ? "Đóng mã QR" : "Xem mã QR") : dc ? (L ? "Vào Discord" : "Join Discord") : (L ? "Ủng hộ qua Ko-fi" : "Support on Ko-fi"), q + w / 2, mid, 15, 0xFFFFFFFF, 1); continue; }
        if (i < 0) { static const char *MN[3][2] = {{"Drops (Classic)", "Giọt thường (Classic)"}, {"NFS style", "NFS style"}, {"Both together", "Cả hai chung"}}; Txt(i == iMode ? (L ? "Kiểu mưa" : "Rain style") : i == iPreset ? (L ? "Mức mưa có sẵn" : "Preset") : (L ? "Ngôn ngữ" : "Language"), LF, mid, 16, cWhite); const float w = 220, q = RT - w; if (sel) { Box(q, mid - 14, w, 28, 14, 0x050C16FF); Rim(q, mid - 14, w, 28, 14, cAcc); }
            Txt(i == iMode ? MN[Mode()][L] : i == iPreset ? (L ? PRESETS[g_pre].vi : PRESETS[g_pre].en) : (L ? "Tiếng Việt" : "English"), q + w / 2, mid, 16, sel ? cAcc : cWhite, 1); Txt("<", q + 20, mid, 16, sel ? cAcc : cDim, 1); Txt(">", q + w - 20, mid, 16, sel ? cAcc : cDim, 1); continue; }
        const Row &r = ROWS[i]; const float v = V[i]; const bool own = i == K_Classic || i == K_Nfs || i == K_Streaks, streak = i >= K_StreakAmount && i <= K_StreakPower;
        const bool off = i != K_Enabled && ((V[K_Enabled] < 0.5f && r.page != 5) || (!own && ((r.page == 1 && V[K_Classic] < 0.5f) || (r.page == 3 && V[K_Nfs] < 0.5f) || (streak && V[K_Streaks] < 0.5f) || (i == K_SteadyAt && V[K_Steady] < 0.01f) || (r.page == 5 && (g_ground == -1 || (i != K_Road && V[K_Road] < 0.5f))))));
        Txt(L ? r.vi : r.en, LF, mid, 16, off ? cDim : cWhite);
        if (r.kind == 's') { const bool z = v > 0.5f; const float q = RT - 40; Box(q, mid - 11, 40, 22, 11, z ? (off ? 0x5FA9D699 : cAcc) : cTrack); if (!z) Rim(q, mid - 11, 40, 22, 11, cRim); Box(z ? q + 21 : q + 3, mid - 8, 16, 16, 8, off ? cDim : z ? 0x132F52FF : cWhite); if (sel) Txt(z ? (L ? "Bật" : "On") : (L ? "Tắt" : "Off"), q - 12, mid, 14, cText, 2); continue; }
        const float q = LF + 226, w = 186, k = (v - r.lo) / (r.hi - r.lo); Box(q, mid - 2, w, 4, 2, cTrack); if (k > 0.01f) Box(q, mid - 2, w * k, 4, 2, off ? 0x5FA9D699 : cAcc); Box(q + w * k - 8, mid - 8, 16, 16, 8, 0x132F52FF); Box(q + w * k - 7, mid - 7, 14, 14, 7, off ? cDim : cWhite);
        Format(b, sizeof b, i); Txt(b, RT, mid, r.kind == 'k' ? 14 : 16, off ? cDim : sel ? cAcc : cWhite, 2);
    }
    y = PY + PH - 104; const int i = g_items[g_sel]; Box(PX, y, PW, 1, 0, cLine);
    Tip(i == iTabs ? (L ? "Trái, phải để đổi trang. Phím Tab cũng được." : "Left and right change the page. So does the Tab key.") : i == iMode ? (L ? "Chỉ giọt nước, chỉ đĩa tròn NFS, hoặc cả hai cùng lúc." : "Only drops, only the round NFS discs, or both at once.") : i == iPreset ? (L ? "Bốn kiểu pha sẵn, chọn xong vẫn chỉnh tiếp được." : "Four ready mixes. Every slider can be changed after.") : i == iLanguage ? "English / Tiếng Việt" : i == iDiscord ? (L ? "Hỏi đáp, báo lỗi, bản mới. Mở trong trình duyệt." : "Help, bug reports and new versions. Opens in your browser.") : i == iQr ? "Chuyển khoản bằng app ngân hàng. Dành cho người Việt Nam." : i == iKofi ? (L ? "Mod miễn phí. Ủng hộ một ly cà phê nếu bạn thích." : "The mod is free. Buy me a coffee if you like it.") : ((i == K_Steady || i == K_SteadyAt) && g_light == -1) || (i >= 0 && ROWS[i].page == 5 && g_ground == -1) ? (L ? "Bản game này không cho chỉnh phần này." : "This port does not allow it.") : L ? ROWS[i].tipVi : ROWS[i].tipEn, LF, y + 26, RT - LF);
    const char *act = i <= iDiscord ? (L ? "mở" : "open") : i < 0 ? (L ? "tiếp" : "next") : ROWS[i].kind == 's' ? (L ? "bật tắt" : "switch") : (L ? "mặc định" : "default"); const char *K[4] = {L ? "Chuột, phím" : "Mouse, arrows", "Enter", "Tab", "Backspace"}, *D[4] = {L ? "chỉnh" : "change", act, L ? "trang" : "page", L ? "đóng" : "close"};
    x = LF; float fz = 13, sum; for (;; fz -= 0.5f) { sum = 0; for (int n = 0; n < 4; n++) sum += Wide(K[n], fz) + Wide(D[n], fz); if (sum + 4 * 14 + 4 * 6 + 3 * 9 <= RT - LF || fz <= 9) break; }
    for (int n = 0; n < 4; n++) { const float w = Wide(K[n], fz) + 14; Box(x, y + 52, w, 26, 7, cTrack); Txt(K[n], x + w / 2, y + 65, fz, cWhite, 1); x += w + 6; Txt(D[n], x, y + 65, fz, cDim); x += Wide(D[n], fz) + 9; }
    if (g_qr && L) {
        const float qx = QX, qy = PY, wx = qx + 24, wy = qy + 62; Box(qx, qy, QW, QH, 16, cGround); Rim(qx, qy, QW, QH, 16, cBorder); Txt("Ủng hộ tác giả", wx, qy + 32, 19, cWhite);
        { const bool h = In(qx + QW - 52, qy + 14, 32, 32); Box(qx + QW - 52, qy + 14, 32, 32, 8, h ? cLift : 0x3A4D6880); Txt("X", qx + QW - 36, qy + 30, 14, h ? cWhite : cText, 1); if (h && mo.hit) g_qr = false; }
        Box(wx, wy, 41 * QM, 41 * QM, 0, 0xFFFFFFFF);
        for (int a = 0; a < 33; a++) for (int c = 0; c < 33;) { if (!(DON_QR[a] >> c & 1)) { c++; continue; } int e = c; while (e < 33 && (DON_QR[a] >> e & 1)) e++; const bool dn = a < 32 && ((DON_QR[a + 1] ^ DON_QR[a]) >> c & ((1ull << (e - c)) - 1)) == 0; Box(wx + (4 + c) * QM, wy + (4 + a) * QM, (e - c) * QM, QM + (dn ? 0.6f : 0), 0, 0x000000FF); c = e; }
        Txt("Mở app ngân hàng, quét mã này để chuyển khoản.", qx + QW / 2, wy + 41 * QM + 26, 14, cText, 1); Txt("Cảm ơn bạn đã ủng hộ!", qx + QW / 2, wy + 41 * QM + 50, 14, cAcc, 1);
    } else if (!L) g_qr = false;
    Pointer();
}
// The game's automatic exposure moves between two limits that change with the hour and the weather. "Steady brightness" brings them together.
static constexpr uint32_t Joaat(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static void Exposure() {
    static constexpr uint32_t MIN = Joaat("postfx_exposure_min"), MAX = Joaat("postfx_exposure_max"); static bool held = false, wait = false; static double next = 0, logged = -99; static float lo = 0, hi = 0; static int skip = 0; const double t = Now();
    const float s = V[K_Enabled] > 0.5f ? V[K_Steady].load() : 0.f; if (!vh.tcGet || !vh.tcSet || !vh.tcClear) { g_light = -1; return; }
    if (s < 0.01f) { if (held) { vh.tcClear(MIN); vh.tcClear(MAX); held = false; } wait = false; next = 0; return; }
    if (t > next) {                                       // the game's own limits, read anew every few seconds with ours let go for a moment
        if (!wait) { if (held) { vh.tcClear(MIN); vh.tcClear(MAX); held = false; } wait = true; skip = 2; return; } if (skip-- > 0) return; wait = false; next = t + 45; float a = 0, b = 0;
        if (!vh.tcGet(MIN, &a) || !vh.tcGet(MAX, &b)) { if (g_light != -1) Log("the game has no exposure limits to hold"); g_light = -1; next = t + 60; hi = lo; return; } lo = fminf(a, b); hi = fmaxf(a, b); g_light = 1; }
    if (wait || hi - lo < 0.01f) return;
    const float at = lo + (hi - lo) * V[K_SteadyAt], a = lo + (at - lo) * s, b = hi + (at - hi) * s; static float la = 0, lb = 0; if (!held || a != la || b != lb) { la = a; lb = b; vh.tcSet(MIN, a); vh.tcSet(MAX, b); } held = true; if (t - logged > 60) { logged = t; Log("exposure: the game's %.2f to %.2f, held to %.2f to %.2f", lo, hi, a, b); }
}
static bool AddonStart(); static bool OnFrame(const Present12 *);
static void ViseLook(); static std::atomic<int> g_vise{0};      // VISE: 1 waiting to stand in front of Present, 2 in place, -1 no way
static std::atomic<int> g_reshade{0};      // 0 still looking, 1 it is here, -1 it is not
static bool Hook(); static std::atomic<bool> g_hooked{false}, g_down{false};
static DWORD WINAPI Quiet(void *) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    // Some launchers (VODKA with VISE) load the mods before ViceHook.dll is in the game: wait for it, however long the start takes
    for (int n = 0; !g_hooked; n++) { if (GetModuleHandleW(L"ViceHook.dll")) { Sleep(300); Hook(); } FlushLog(); if (!g_hooked) { if (n == 240) Log("still no ViceHook.dll in this game: Rain Lens needs ViceHook or VISE"); Sleep(n < 2400 ? 250 : 2000); } }
    for (int n = 0;; n++) { if (!g_reshade) { if (reshade::internal::get_reshade_module_handle()) g_reshade = 1; else if (n > 40) g_reshade = -1; } if (!g_ground && n % 8 == 7) { if (unsigned char *p = Road::Find()) { g_game = p; g_ground = 1; } else if (n > 240) { g_ground = -1; Log("wet roads: this is not GTA VI 1.0.2.1, left alone"); } }
        if (g_vise == 1 && n % 5 == 0) ViseLook();
        if (g_dirty && Now() - g_dirtyAt > 0.8) { g_dirty = false; Save(); } FlushLog(); Sleep(g_reshade ? 400 : 250); }
}
static void OnPresent12(const Present12 *p, void *) { OnFrame(p); }
static void Own() {
    if (vh.present) g_present = vh.present(OnPresent12, nullptr); g_mode = OWN; g_modeAt = Now(); if (g_present) { Log("drawing by itself on the game's picture (no ReShade)"); return; }
    if (GetModuleHandleW(L"vise_core.dll")) { if (Own12::o_present) { Own12::off = false; g_vise = 2; } else { g_vise = 1; Log("VISE's ViceHook does not hand out the picture: Rain Lens takes it itself once VISE draws"); } return; }
    g_error = "this ViceHook has no way to the game's picture"; Log("presentRegister %s", vh.present ? "refused" : "missing"); }
static void ViseLook() {
    static int n = 0; const int k = Own12::Start(OnFrame); if (k == 1) { g_vise = 2; Log("VISE: in front of Present, drawing by itself (no ReShade)"); return; } if (k == 0 && ++n < 60) return;
    g_vise = -1; g_error = k < 0 ? "no way to the game's picture with VISE" : "set frame_gen_compat = auto in vise.ini"; Log("VISE: %s", k < 0 ? "the tables of Direct3D were not found" : "it keeps away from the picture (frame_gen_compat = safe, or its overlay is off), so the drops cannot be drawn"); }

static void Script() {
    const bool ok = vh.exists(kRain) && vh.exists(kCam) && vh.exists(kRot), probe = vh.exists(kProbe) && vh.exists(kHit) && vh.exists(kPed), first = vh.exists(kFirst), car = vh.exists(kSpeed) && vh.exists(kInCar) && vh.exists(kPed), use = vh.exists(kUsing); const uint64_t probeId = vh.exists(kProbeA) ? kProbeA : kProbe; int probing = 0; double worst = 0, sum = 0; int frames = 0; InStart();
    Log("script running: rain and camera %s, roof probe %s, first person %s, car %s", ok ? "ok" : "MISSING", probe ? "ok" : "missing", first ? "ok" : "missing", car ? "ok" : "missing");
    V3 last{}; float lastZ = 0; bool have = false; double t0 = Now(), start = t0, nextProbe = 0, nextLog = 0; float sp = 0, yaw = 0, loggedR = -1;
    for (;;) {
        vh.wait(0); Menu(); Exposure(); const double t = Now(); float dt = (float)(t - t0); t0 = t;
        if (g_mode == NONE) { if (g_reshade == 1) { g_addon = AddonStart(); if (g_addon) { g_mode = RESHADE; g_modeAt = t; Log("ReShade is here: it draws the lens"); } else Own(); } else if (g_reshade == -1) Own(); }
        else if (g_mode == RESHADE && !g_found && t - g_modeAt > 45) { Log("ReShade does not load RainLens.fx"); Own(); }
        if (!ok) continue;
        if (dt > 0.5f || dt <= 0) { have = false; g_beat = t; continue; }
        float rain = N<float>(kRain); if (!(rain >= 0)) rain = 0; rain = Clamp(rain, 0, 1);
        if (g_ground == 1) { g_road.game = g_game; const float now = g_road.Get(Road::NOW), seen = g_road.Get(Road::SEEN); const int e = g_road.Step(dt, V[K_Road] > 0.5f, fmaxf(rain, V[K_TestRain]), V[K_RoadWet], V[K_RoadPuddles], V[K_RoadIn], V[K_RoadOut]);
            if (e == 1) Log("wet roads: it rains. The game's own: wet %.2f of %.2f, puddles %.2f of %.2f, %.5f a second", now, g_road.Get(Road::MOST), seen, g_road.Get(Road::PMOST), g_road.Get(Road::RATE)); else if (e) Log(e == 2 ? "wet roads: dry again, handed back to the game" : "wet roads: a mission or another menu sets the ground now"); }
        const V3 c = N<V3>(kCam), r = N<V3>(kRot, 2); const Ent me = car || probe ? N<Ent>(kPed) : Ent{}; float cam = 0, own = 0; bool in = false;
        if (car) { in = N<int>(kInCar, me, 0, 0, 0) & 0xFF; if (in) { const Ent c = use ? N<Ent>(kUsing, me, 0) : Ent{}; own = N<float>(kSpeed, c.a ? c : me); } if (!(own >= 0 && own < 200)) own = 0; }
        if (have) {
            const V3 v{(c.x - last.x) / dt, (c.y - last.y) / dt, (c.z - last.z) / dt, 0}; const float len = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
            if (len < 150.f) {                                   // more is a camera cut
                const float d = 0.01745329f, cx = cosf(r.x * d), sx = sinf(r.x * d), cz = cosf(r.z * d), sz = sinf(r.z * d);
                const float f = -sz * cx * v.x + cz * cx * v.y + sx * v.z, s = cz * v.x + sz * v.y, u = sz * sx * v.x - cz * sx * v.y + cx * v.z; cam = len; (void)s;
                const float k = Clamp(dt * 3.5f, 0, 1), go = !in ? fabsf(f) : own > 0.3f ? own : len; sp += (Clamp(go / 44.4f, 0, 1.5f) - sp) * k;
                float dz = r.z - lastZ; if (dz > 180) dz -= 360; if (dz < -180) dz += 360; yaw += (Clamp(dz / dt * d, -3, 3) - yaw) * Clamp(dt * 6, 0, 1);
            }
        }
        last = c; lastZ = r.z; have = true;
        if (probe) {                                             // is there a roof? Asked only while it rains; the answer comes a frame or more later
            if (probing > 0) { alignas(16) uint64_t hit[2] = {}, end[2] = {}, nor[2] = {}, ent[2] = {}; const uint32_t st = N<uint32_t>(kHit, probing, (uint64_t)hit, (uint64_t)end, (uint64_t)nor, (uint64_t)ent, 0); if (st != 1) { probing = 0; if (st == 2) g_roof = (hit[0] & 0xFF) != 0; } }
            else if (rain > 0.02f && t > nextProbe) { nextProbe = t + 0.4; probing = N<int>(probeId, c, V3{c.x, c.y, c.z + 45.f, 0}, 1 | 16, me, 7); } }
        g_fp = first && (N<int>(kFirst) & 0xFF); g_car = in; g_rain = rain; g_speed = sp; g_yaw = yaw; g_beat = t;
        g_want = (g_roof && V[K_Shelter] > 0.5f) || rain <= 0.02f ? 0.f : 0.35f + 0.65f * rain;
        const double took = Now() - t; sum += took; frames++; if (took > worst) worst = took;
        if (t > nextLog && (fabsf(rain - loggedR) > 0.2f || t > nextLog + 55)) { nextLog = t + 5; loggedR = rain; const double dw = g_drawWorst.exchange(0); Log("rain %.2f lens %.2f road %.2f puddles %.2f | speed %.0f, car %.0f, camera %.0f km/h | in car %d roof %d first person %d | own time a frame: script %.3f ms, worst %.2f; picture worst %.2f", rain, g_wetNow.load(), g_ground == 1 ? g_road.Get(Road::NOW) : -1.f, g_ground == 1 ? g_road.Get(Road::SEEN) : -1.f, sp * 160.f, own * 3.6f, cam * 3.6f, (int)in, (int)g_roof, (int)g_fp, sum * 1000 / frames, worst * 1000, dw * 1000); worst = sum = 0; frames = 0; }
    }
}

// ---- One picture: move the drops and gather the shader's values. Render thread ----
static Sim g_sim; static float g_cb[64]; static float g_show = 0;
static bool Frame(float aspect) {
    static double last = 0; static float wet = 0; const double t = Now(); const float dt = Clamp((float)(t - last), 0, 0.1f); last = t; g_drawn = t; g_aspect = aspect;
    if (g_fresh.exchange(false)) g_sim.Clear();
    const bool live = t - g_beat < 0.4, hidden = (V[K_VehicleOnly] > 0.5f && !g_car) || (V[K_FirstPerson] < 0.5f && g_fp) || V[K_Enabled] < 0.5f;
    g_show = Clamp(g_show + (live && !hidden ? 5 : -5) * dt, 0, 1);                             // the pause menu stops the script: clear the screen for it
    const float want = live ? fmaxf(g_want, V[K_TestRain]) : 0.f, sp = fmaxf(live ? g_speed.load() : 0.f, V[K_TestSpeed]);
    if (live) wet += Clamp(want - wet, -V[K_DrySpeed] * 0.4f * dt, V[K_WetSpeed] * dt); g_wetNow = wet;
    const float ex = 0, ey = 0.48f - V[K_CentreY];    // always straight behind the car: the camera's own heading came out wrong (0.3: a quarter of the screen to the left)
    if (live && (want > 0 || g_sim.count > 0)) {
        SimIn s = {aspect, want > 0 ? wet : 0.f, sp, ex, ey, g_yaw, V[K_Classic] > 0.5f, V[K_Nfs] > 0.5f, V[K_Streaks] > 0.5f, V[K_Amount], V[K_DropSize], V[K_Variety], V[K_Space], V[K_Runs], V[K_Life], V[K_Pull], V[K_Stretch], V[K_Trails], V[K_Sway], V[K_StreakAmount], V[K_StreakLength], V[K_StreakPower], V[K_DotAmount], V[K_DotSize], V[K_DotTime], V[K_DotPower], V[K_DrySpeed]};
        g_sim.Step(dt, s); }
    if (g_show < 0.004f || (g_sim.count == 0 && (wet < 0.004f || (V[K_Mist] < 0.01f && V[K_EdgeBlur] < 0.01f)))) return false;
    int at = 0; const bool m = g_open && live;
    for (size_t n = 0; n < sizeof CB_SIZES; n++) { const char *k = CB_NAMES[n]; float *o = g_cb + at; at += CB_SIZES[n];
        if (!strcmp(k, "RL_Menu")) { o[0] = m ? X(PX) : 2; o[1] = m ? PY / 1080 : 2; o[2] = m ? X(g_qr ? QX + QW : PX + PW) : 2; o[3] = m ? (PY + PH) / 1080 : 2; } else if (!strcmp(k, "RL_Foe")) o[0] = ex, o[1] = ey; else if (!strcmp(k, "RL_Wet")) *o = wet; else if (!strcmp(k, "RL_Show")) *o = g_show; else if (!strcmp(k, "RL_Speed")) *o = sp;
        else for (int i = 0; i < COUNT; i++) if (!strcmp(k, ROWS[i].key)) *o = V[i]; }
    return true;
}
// The renderer is made on a thread of its own as soon as the first picture is seen (while the game still loads), never in the middle of the drive
static std::atomic<Fx12 *> g_ready{nullptr}; static std::atomic<bool> g_making{false};
static DWORD WINAPI MakeFx(void *v) { auto p = (Present12 *)v; auto f = new Fx12; const double t = Now(); if (f->Make(*p)) { Log("renderer ready after %.0f ms on its own thread, colour space %d (1 SDR, 2 scRGB, 3 HDR10)", (Now() - t) * 1000, f->space); g_ready = f; } else { g_error = f->error; Log("can't draw: %s", f->error); } p->device->Release(); if (p->swapChain) p->swapChain->Release(); delete p; g_making = false; return 0; }
static bool OnFrame(const Present12 *p) {
    if (!p || p->size < sizeof(Present12) || p->height < 200) return false; bool drew = false; const double t = Now(); static Fx12 *cur = nullptr; const bool on = Frame((float)p->width / p->height);
    if (!g_error && !(cur && cur->Fits(*p))) {
        Fx12 *f = g_ready; if (f && f->Fits(*p)) cur = f;
        else if (!g_making) { g_making = true; Log("the game's picture: %d x %d, format %u", p->width, p->height, p->format); auto c = new Present12(*p); c->device->AddRef(); if (c->swapChain) c->swapChain->AddRef(); if (HANDLE h = CreateThread(nullptr, 0, MakeFx, c, 0, nullptr)) CloseHandle(h); } }
    if (on && cur && cur->Fits(*p) && !g_error) { drew = true; int n = 0; for (auto s : CB_SIZES) n += s; cur->Draw(*p, g_cb, n, g_sim.out); static bool drawn = false; if (!drawn) { drawn = true; Log("first drops drawn"); } }
    const double d = Now() - t; if (d > g_drawWorst) g_drawWorst = d; return drew;
}

// ---- ReShade ----
// ReShade is built with MSVC, whose methods hand a struct back through a hidden pointer after `this`
template <class Ret, class M, class... A> static Ret Ask(effect_runtime *rt, M m, A... a) { uintptr_t off; memcpy(&off, &m, sizeof off); void **vt = *(void ***)rt; auto f = (Ret * (*)(effect_runtime *, Ret *, A...))vt[(off - 1) / 8]; Ret r{}; f(rt, &r, a...); return r; }
struct Bound { effect_runtime *rt; bool looked; effect_technique tech; effect_uniform_variable u[sizeof CB_SIZES], drops; };
static Bound g_b[4];
static effect_uniform_variable Var(effect_runtime *rt, const char *n) { return Ask<effect_uniform_variable>(rt, &effect_runtime::find_uniform_variable, (const char *)"RainLens.fx", n); }
static Bound *Bind(effect_runtime *rt) {
    Bound *b = nullptr; for (auto &x : g_b) if (x.rt == rt) b = &x; if (!b) for (auto &x : g_b) if (!x.rt) { b = &x; memset(b, 0, sizeof *b); b->rt = rt; break; } if (!b) return nullptr;
    if (!b->looked || !b->tech.handle) {
        static double next = 0; const double t = Now(); if (b->looked && t < next) return b; next = t + 1; b->looked = true;
        b->tech = Ask<effect_technique>(rt, &effect_runtime::find_technique, (const char *)"RainLens.fx", (const char *)"RainLens"); if (!b->tech.handle) return b;
        int miss = 0; for (size_t i = 0; i < sizeof CB_SIZES; i++) { b->u[i] = Var(rt, CB_NAMES[i]); if (!b->u[i].handle) miss++; } b->drops = Var(rt, "RL_D"); g_found = b->drops.handle != 0; Log("RainLens.fx found, drops %s, %d values missing", b->drops.handle ? "ok" : "MISSING", miss);
    }
    return b;
}
static void OnReload(effect_runtime *rt) { for (auto &x : g_b) if (x.rt == rt) x.looked = false, x.tech = {}; }
static void OnGone(effect_runtime *rt) { for (auto &x : g_b) if (x.rt == rt) x = Bound{}; }
static void OnPresent(effect_runtime *rt) {
    if (g_mode != RESHADE) return; const double t0 = Now(); struct Tm { double t; ~Tm() { const double d = Now() - t; if (d > g_drawWorst) g_drawWorst = d; } } tm{t0}; Bound *b = Bind(rt); if (!b || !b->tech.handle) return;
    uint32_t w = 0, h = 0; rt->get_screenshot_width_and_height(&w, &h); if (h < 200) return; const bool on = Frame((float)w / h);
    if (rt->get_technique_state(b->tech) != on) rt->set_technique_state(b->tech, on);
    if (!on) return; int at = 0;
    for (size_t i = 0; i < sizeof CB_SIZES; i++) { if (b->u[i].handle) { if (!strcmp(CB_NAMES[i], "KeepMap")) { const bool z = g_cb[at] > 0.5f; rt->set_uniform_value_bool(b->u[i], &z, 1, 0); } else rt->set_uniform_value_float(b->u[i], g_cb + at, CB_SIZES[i], 0); } at += CB_SIZES[i]; }
    rt->set_uniform_value_float(b->drops, g_sim.out, Sim::N * 8, 0); static bool once = false; if (!once) { once = true; Log("first drops drawn"); }
}
static void Panel(effect_runtime *) {
    ImGui::TextUnformatted("The same settings are in the mod's own menu: \\ in the game."); if (!g_found) ImGui::TextUnformatted("RainLens.fx was not found in reshade-shaders\\Shaders.");
    for (int i = 0; i < 4; i++) { if (i) ImGui::SameLine(0, 8); if (ImGui::Button(PRESETS[i].en, ImVec2(100, 0))) Apply(i); }
    for (int i = 0, page = -1; i < COUNT; i++) {
        const Row &r = ROWS[i]; if (r.page != page) { page = r.page; ImGui::Separator(); ImGui::TextUnformatted(TABS[page][0]); } float v = V[i]; bool ch; char id[96]; snprintf(id, sizeof id, "%s##%s", r.en, r.key);
        if (r.kind == 's') { bool z = v > 0.5f; ch = ImGui::Checkbox(id, &z); v = z ? 1.f : 0.f; } else ch = ImGui::SliderFloat(id, &v, r.lo, r.hi, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (ch) { V[i] = v; if (r.page != TEST) Changed(); } }
}
static bool AddonStart() {
    if (!reshade::register_addon(g_me)) return false;
    reshade::register_event<reshade::addon_event::reshade_present>(OnPresent); reshade::register_event<reshade::addon_event::reshade_reloaded_effects>(OnReload); reshade::register_event<reshade::addon_event::destroy_effect_runtime>(OnGone);
    reshade::register_overlay("Rain Lens", Panel); return true;
}
// ViceHook's reload key lets go of the mods and loads them again. The file stays in memory (the game still calls into it), so this only
// puts everything to rest. The next load wakes it up, or a fresh copy takes over
static void Down() {
    if (g_down) return; g_down = true; Own12::off = true; if (g_vise == 1) g_vise = 0; if (g_present && vh.unpresent) vh.unpresent(g_present); g_present = 0;
    if (vh.tcClear && g_light == 1) { vh.tcClear(Joaat("postfx_exposure_min")); vh.tcClear(Joaat("postfx_exposure_max")); } InSet(false); g_open = false; g_road.Back(); if (vh.unkey) vh.unkey(OnKey); if (vh.unreg) vh.unreg(g_me);
    if (g_addon) { reshade::unregister_overlay("Rain Lens", Panel); reshade::unregister_addon(g_me); g_addon = false; } g_mode = NONE; Log("put to rest by a reload");
}
static bool HookNow() {
    HMODULE v = GetModuleHandleW(L"ViceHook.dll"); if (!v) return false;
    auto g = [&](auto &f, const char *n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void *>(GetProcAddress(v, n))); return f != nullptr; };
    if (!(g(vh.reg, "scriptRegister") & g(vh.unreg, "scriptUnregister") & g(vh.wait, "scriptWait") & g(vh.init, "nativeInit") & g(vh.push, "nativePush64") & g(vh.call, "nativeCall") & g(vh.exists, "nativeExists"))) { Log("this ViceHook.dll lacks a function that Rain Lens needs"); return true; }
    if (g(vh.key, "keyboardHandlerRegister")) vh.key(OnKey); g(vh.unkey, "keyboardHandlerUnregister"); g(vh.note, "showNotification"); g(vh.rect, "drawRect"); g(vh.text, "drawText"); g(vh.width, "getTextWidth"); g(vh.poly, "drawPoly"); g(vh.grad, "drawGradient"); g(vh.block, "blockGameKey"); g(vh.blockIn, "blockGameInput"); g(vh.present, "presentRegister"); g(vh.unpresent, "presentUnregister"); g(vh.mouse, "getMouseState"); g(vh.tcGet, "timecycleVarGet"); g(vh.tcSet, "timecycleVarSet"); g(vh.tcClear, "timecycleVarClear"); g(vh.own, "inputOwnerPush"); g(vh.disown, "inputOwnerPop");
    void (*gone)(HMODULE, void (*)()) = nullptr; if (g(gone, "unloadHandlerRegister")) gone(g_me, Down);
    vh.reg(g_me, Script); wchar_t w[MAX_PATH] = L""; char u[700] = ""; GetModuleFileNameW(v, w, MAX_PATH); WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, nullptr, nullptr);
    Log("Rain Lens " VERSION " joined %.500s, menu key %d", u, g_key.load()); void (*say)(const char *) = nullptr; if (g(say, "logLine")) say("Rain Lens " VERSION " is ready"); return true;
}
// Once only, whoever comes first: the load itself, the quiet thread or ViceHookOnLoad
static bool Hook() { static SRWLOCK l = SRWLOCK_INIT; AcquireSRWLockExclusive(&l); if (!g_hooked && HookNow()) g_hooked = true; const bool ok = g_hooked; ReleaseSRWLockExclusive(&l); return ok; }
// Where the mod was installed. A reload may run a copy out of a temporary folder; the settings stay with the original
static void Home() {
    GetModuleFileNameW(g_me, g_dir, MAX_PATH); if (wchar_t *e = wcsrchr(g_dir, L'\\')) e[1] = 0; wchar_t *hot = wcsstr(g_dir, L"\\.vise-hot"); if (hot) { hot[1] = 0; return; } if (!wcsstr(g_dir, L"\\Temp\\")) return;
    for (int i = 0; i < 2; i++) { wchar_t d[MAX_PATH], t[MAX_PATH]; if (!GetModuleFileNameW(i ? nullptr : GetModuleHandleW(L"ViceHook.dll"), d, MAX_PATH)) continue; if (wchar_t *e = wcsrchr(d, L'\\')) e[1] = 0;
        for (const wchar_t *sub : {L"", L"mods\\"}) { swprintf(t, MAX_PATH, L"%ls%lsRainLens.asi", d, sub); if (GetFileAttributesW(t) != INVALID_FILE_ATTRIBUTES) { swprintf(g_dir, MAX_PATH, L"%ls%ls", d, sub); return; } } } }
// VISE looks for this name to know that a mod draws through ViceHook. Without it VISE skips that drawing next to frame generation
extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    static bool seen = false; if (seen && g_hooked && !g_down) Down();      // loaded again without a word before it: start clean
    seen = true; if (g_down) { g_down = false; g_hooked = false; Log("awake again"); } Hook(); }
BOOL WINAPI DllMain(HMODULE m, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { HMODULE me; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)(void *)Home, &me);
        g_me = m; DisableThreadLibraryCalls(m); Home(); Load();
        if (!Hook()) Log("Rain Lens " VERSION " is loaded before ViceHook.dll: waiting for it"); if (HANDLE h = CreateThread(nullptr, 0, Quiet, nullptr, 0, nullptr)) CloseHandle(h); }
    return TRUE;
}
