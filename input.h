// Keeps the keyboard and the mouse from the game while the menu is open, on every path a port reads them by: the way MTVI's panel
// does it. The port's own calls (its .exe, and its DLL where the reading is done there), the raw data, and the game window's messages.
#pragma once
#include <windows.h>
#include <atomic>
static std::atomic<bool> in_on{false}; static std::atomic<ULONGLONG> in_off{0}; static volatile BYTE in_late[256];
static bool InBlock() { return in_on || GetTickCount64() < in_off; }
static UINT (WINAPI *r_grid)(HRAWINPUT, UINT, LPVOID, PUINT, UINT) = GetRawInputData; static UINT (WINAPI *r_grib)(PRAWINPUT, PUINT, UINT) = GetRawInputBuffer; static SHORT (WINAPI *r_gaks)(int) = GetAsyncKeyState; static SHORT (WINAPI *r_gks)(int) = GetKeyState; static BOOL (WINAPI *r_gkbs)(PBYTE) = GetKeyboardState;
static bool InSys(int k) { return k == VK_LWIN || k == VK_RWIN || k == VK_SNAPSHOT || k == VK_MENU || k == VK_LMENU || k == VK_RMENU; }
static std::atomic<LONG> rm_x{0}, rm_y{0}, rm_btn{0}, rm_hits{0}, rm_wheel{0}, rm_sum{0};   // the mouse out of the raw data the port asks for, where nothing else moves a pointer
static void InMask(RAWINPUT *r) {
    if (r->header.dwType == RIM_TYPEMOUSE) { RAWMOUSE &m = r->data.mouse; if (in_on) { if (!(m.usFlags & MOUSE_MOVE_ABSOLUTE)) { rm_x += m.lLastX; rm_y += m.lLastY; rm_sum += labs(m.lLastX) + labs(m.lLastY); } if (m.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) { rm_btn = 1; rm_hits++; } if (m.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP) rm_btn = 0; if (m.usButtonFlags & RI_MOUSE_WHEEL) rm_wheel += (SHORT)m.usButtonData; }
        m.lLastX = m.lLastY = 0; m.usButtonFlags &= 0x0002 | 0x0008 | 0x0020 | 0x0080 | 0x0200; }   // releases go through
    else if (r->header.dwType == RIM_TYPEKEYBOARD && !(r->data.keyboard.Flags & RI_KEY_BREAK) && !InSys(r->data.keyboard.VKey)) { r->data.keyboard.VKey = 0xFF; r->data.keyboard.MakeCode = 0; r->data.keyboard.Message = WM_NULL; } }
static UINT WINAPI h_grid(HRAWINPUT h, UINT c, LPVOID d, PUINT s, UINT hs) { const UINT r = r_grid(h, c, d, s, hs); if (d && c == RID_INPUT && r != (UINT)-1 && r >= sizeof(RAWINPUTHEADER) + 16 && InBlock()) InMask((RAWINPUT *)d); return r; }
static UINT WINAPI h_grib(PRAWINPUT d, PUINT s, UINT hs) { const UINT n = r_grib(d, s, hs); if (d && n != (UINT)-1 && InBlock()) { RAWINPUT *r = d; for (UINT i = 0; i < n && r->header.dwSize >= sizeof(RAWINPUTHEADER); i++) { InMask(r); r = (RAWINPUT *)(((ULONG_PTR)r + r->header.dwSize + 7) & ~(ULONG_PTR)7); } } return n; }
static bool InKept(int k, bool down) { k &= 255; if (InSys(k)) return false; if (InBlock()) return true; if (!in_late[k]) return false; if (!down) in_late[k] = 0; return down; }  // the key that closed the menu stays out until it is let go
static SHORT WINAPI h_gaks(int k) { const SHORT s = r_gaks(k); return InKept(k, s < 0) ? 0 : s; }
static SHORT WINAPI h_gks(int k) { const SHORT s = r_gks(k); return InKept(k, s < 0) ? (SHORT)(s & 1) : s; }
static BOOL WINAPI h_gkbs(PBYTE b) { const BOOL r = r_gkbs(b); if (r && b) for (int i = 0; i < 256; i++) if (InKept(i, b[i] & 0x80)) b[i] &= 1; return r; }
static int InIat(HMODULE mod, const char *fn, void *to, void **from) {
    BYTE *b = (BYTE *)mod; auto nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); auto dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (!dd.VirtualAddress) return 0; int n = 0;
    for (auto d = (IMAGE_IMPORT_DESCRIPTOR *)(b + dd.VirtualAddress); d->Name; d++) { if (_stricmp((char *)(b + d->Name), "user32.dll")) continue; auto a = (IMAGE_THUNK_DATA *)(b + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk)), i = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; a->u1.AddressOfData; a++, i++) { if (IMAGE_SNAP_BY_ORDINAL(a->u1.Ordinal) || strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + a->u1.AddressOfData))->Name, fn) || (void *)i->u1.Function == to) continue; DWORD o; if (!VirtualProtect(&i->u1.Function, 8, PAGE_READWRITE, &o)) continue; if (!n) *from = (void *)i->u1.Function; i->u1.Function = (ULONGLONG)to; VirtualProtect(&i->u1.Function, 8, o, &o); n++; } }
    return n; }
static int InHook(HMODULE m) { return InIat(m, "GetRawInputData", (void *)h_grid, (void **)&r_grid) + InIat(m, "GetRawInputBuffer", (void *)h_grib, (void **)&r_grib) + InIat(m, "GetAsyncKeyState", (void *)h_gaks, (void **)&r_gaks) + InIat(m, "GetKeyState", (void *)h_gks, (void **)&r_gks) + InIat(m, "GetKeyboardState", (void *)h_gkbs, (void **)&r_gkbs); }
// The window's own messages: some native ports set a bit for each key they hear of there
static WNDPROC in_prev; static HWND in_wnd; static bool in_ansi; static volatile BYTE in_ate[256];
static LRESULT CALLBACK InProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static thread_local int deep = 0;
    if (m == WM_KEYDOWN || (m == WM_SYSKEYDOWN && !(l & (1 << 29)))) { const int k = (int)(w & 255); if (in_ate[k] || (InBlock() && !InSys(k))) { in_ate[k] = 1; return 0; } } else if (m == WM_KEYUP || m == WM_SYSKEYUP) in_ate[w & 255] = 0;
    else if (m == WM_KILLFOCUS) { for (int i = 0; i < 256; i++) in_ate[i] = 0; } else if (InBlock() && (m == WM_CHAR || m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN || m == WM_XBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_MOUSEWHEEL || m == WM_MOUSEMOVE)) return 0;
    WNDPROC p = in_prev; if (!p || deep > 16) return in_ansi ? DefWindowProcA(h, m, w, l) : DefWindowProcW(h, m, w, l);
    deep++; const LRESULT r = in_ansi ? CallWindowProcA(p, h, m, w, l) : CallWindowProcW(p, h, m, w, l); deep--; return r; }
static BOOL CALLBACK InFind(HWND h, LPARAM p) { DWORD pid = 0; char c[64] = ""; GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || !GetClassNameA(h, c, 64) || strcmp(c, "sgaWindowClass")) return TRUE; *(HWND *)p = h; return FALSE; }
static int InStart() {   // once, from the script; returns how many of the port's reads are covered
    static int n = -1; if (n < 0) { n = InHook(GetModuleHandleW(nullptr)); for (const char *d : {"tequila_native.dll", "larp_runtime.dll", "darner_native.dll", "suspect_native.dll", "rinphetamin_native.dll"}) if (HMODULE m = GetModuleHandleA(d)) n += InHook(m); }
    if (in_wnd) return n;
    HWND w = nullptr; EnumWindows(InFind, (LPARAM)&w); if (w) { in_ansi = !IsWindowUnicode(w); in_wnd = w; in_prev = (WNDPROC)(in_ansi ? GetWindowLongPtrA(w, GWLP_WNDPROC) : GetWindowLongPtrW(w, GWLP_WNDPROC)); const LONG_PTR was = in_ansi ? SetWindowLongPtrA(w, GWLP_WNDPROC, (LONG_PTR)InProc) : SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)InProc); if (was) in_prev = (WNDPROC)was; else in_wnd = nullptr; }
    return n; }
static void InSet(bool on) { if (on) { rm_btn = 0; in_on = true; return; } if (!in_on) return; for (int i = 7; i < 256; i++) in_late[i] = r_gaks(i) < 0; for (int i = 1; i < 7; i++) in_late[i] = r_gaks(i) < 0; in_off = GetTickCount64() + 150; in_on = false; }
static bool InPinned() { RECT c; CURSORINFO ci = {sizeof ci}; if (GetClipCursor(&c) && c.right - c.left <= 4 && c.bottom - c.top <= 4) return true; return GetCursorInfo(&ci) && !(ci.flags & CURSOR_SHOWING); }
