// the real game file laid out in memory, and its own two functions run on it
#include <windows.h>
#include <cstdio>
#include <cmath>
#include <cstring>
#include "road.h"
#define A(x) do{if(!(x)){printf("BAD line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(int, char **av) {
    HANDLE f = CreateFileA(av[1], GENERIC_READ, 1, 0, 3, 0, 0); LARGE_INTEGER z; GetFileSizeEx(f, &z); auto q = (unsigned char *)MapViewOfFile(CreateFileMappingA(f, 0, PAGE_READONLY, 0, 0, 0), FILE_MAP_READ, 0, 0, 0); A(q);
    auto h = (IMAGE_NT_HEADERS *)(q + *(int *)(q + 60)); auto b = (unsigned char *)VirtualAlloc(0, h->OptionalHeader.SizeOfImage, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); auto s = IMAGE_FIRST_SECTION(h); DWORD o;
    for (int i = 0; i < h->FileHeader.NumberOfSections; i++) { memcpy(b + s[i].VirtualAddress, q + s[i].PointerToRawData, s[i].SizeOfRawData); if (s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) VirtualProtect(b + s[i].VirtualAddress, s[i].Misc.VirtualSize, PAGE_EXECUTE_READ, &o); }
    LARGE_INTEGER t0, t1, fr; QueryPerformanceFrequency(&fr); QueryPerformanceCounter(&t0); A(Road::Find() == b); QueryPerformanceCounter(&t1); printf("found, %.2f ms\n", (t1.QuadPart - t0.QuadPart) * 1000. / fr.QuadPart);
    auto Game = (void (*)())(b + 0xD74BF0); auto Seen = (float (*)())(b + 0x52155B0);
    Road r; r.game = b; r.Put(Road::WET, -0.01f); r.Put(Road::PUD, -0.01f); r.Put(Road::NOW, 0.05f); r.Put(Road::SEEN, 0.02f);
    for (int i = 0; i < 100; i++) A(!r.Step(0.02f, true, 0, 1, 0.85f, 20, 180)); A(r.Get(Road::WET) < 0);
    // the override alone, as a trainer sets it: the game's own reader still says 0.02
    r.Put(Road::WET, 1); r.Put(Road::PUD, 1); Game(); printf("puddle override alone: the game reads %.2f\n", Seen()); A(Seen() < 0.03f); A(!r.Step(0.02f, true, 1, 1, 1, 20, 180)); r.Put(Road::WET, -1); r.Put(Road::PUD, -1); r.Put(Road::NOW, 0.05f);
    A(r.Step(0.02f, true, 1, 1, 0.85f, 20, 180) == 1); float l = 0, m = 0; int i = 0; for (; i < 1800; i++) { A(!r.Step(0.02f, true, 1, 1, 0.85f, 20, 180)); Game(); const float w = r.Get(Road::NOW), p = Seen(); A(w >= l && w - l < 0.06f && p >= m); l = w; m = p; if (i == 1000) printf("20 s: wet %.2f puddles %.2f\n", w, p); } printf("36 s: wet %.2f puddles %.2f\n", l, m); A(l > 0.99f && fabsf(m - 0.85f) < 0.001f);
    int e = 0; for (i = 0; !(e = r.Step(0.02f, true, 0, 1, 0.85f, 20, 180)); i++) A(i < 10000); printf("dry after %.0f s\n", i * 0.02); A(e == 2 && r.Get(Road::WET) == -1 && r.Get(Road::PUD) == -1);
    A(r.Step(0.02f, true, 1, 1, 0.85f, 20, 180) == 1); r.Put(Road::WET, 0.3f); A(r.Step(0.02f, true, 1, 1, 0.85f, 20, 180) == 3); A(r.Get(Road::WET) == 0.3f && r.Get(Road::PUD) == -1); A(!r.Step(0.02f, true, 1, 1, 0.85f, 20, 180)); r.Put(Road::WET, -1);
    A(r.Step(0.02f, true, 1, 1, 0.85f, 20, 180) == 1); for (i = 0; !(e = r.Step(0.02f, false, 1, 1, 0.85f, 20, 180)); i++) A(i < 300); A(e == 2);
    DWORD x; VirtualProtect(b + 0xD74000, 0x2000, PAGE_EXECUTE_READWRITE, &x); b[0xD74DDC] ^= 1; A(!Road::Fits(b)); puts("ALL OK"); return 0; }
