// Wet roads. The game wets the ground so slowly that a shower leaves the road nearly dry. It has two override values of its own for that
// (GTA VI 1.0.2.1; below 0 = off). Rain Lens fills them in while it rains and hands them back when the road is dry. No code is changed.
// The puddle override alone does nothing on screen: the game then skips the step that copies it to the value the picture and the tyres read.
// Rain Lens writes that one too. The addresses are used only when the game's own code around them is what it must be.
struct Road {
    enum : unsigned { WET = 0xAB46410, PUD = 0xAB46414, NOW = 0xAB46224, SEEN = 0xAB46230, RATE = 0xAB46248, MOST = 0xAB49F80, PMOST = 0xAB49F88 };
    unsigned char *game = nullptr; bool mine = false; float wet = 0, pud = 0, setW = 0, setP = 0;
    static bool Range(unsigned char *a, size_t n, bool write) {
        for (unsigned char *e = a + n; a < e;) { MEMORY_BASIC_INFORMATION q; if (!VirtualQuery(a, &q, sizeof q) || q.State != MEM_COMMIT || (q.Protect & (PAGE_NOACCESS | PAGE_GUARD | (write ? 0 : PAGE_EXECUTE))) || (write && !(q.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))) return false; a = (unsigned char *)q.BaseAddress + q.RegionSize; }
        return true; }
    static bool Fits(unsigned char *m) {
        static const struct { unsigned at; unsigned char b[8]; } C[] = {{0xD74C1B, {0xC5, 0xFA, 0x10, 0x3D, 0xED, 0x17, 0xDD, 0x09}}, {0xD74D76, {0xC5, 0xFA, 0x10, 0x05, 0x96, 0x16, 0xDD, 0x09}}, {0xD74DDC, {0xC5, 0xFA, 0x11, 0x05, 0x4C, 0x14, 0xDD, 0x09}}, {0xD74DFB, {0xC5, 0xFA, 0x11, 0x05, 0x29, 0x14, 0xDD, 0x09}}, {0x52155B0, {0xC5, 0xFA, 0x10, 0x05, 0x78, 0x0C, 0x93, 0x05}}};
        for (auto &c : C) if (!Range(m + c.at, 8, false) || memcmp(m + c.at, c.b, 8)) return false; return Range(m + NOW, PMOST + 4 - NOW, true); }
    // The game is the main program on most ports and a copy put elsewhere on VODKA. Asks Windows for the list of loaded areas; reads no more than the 40 bytes above
    static unsigned char *Find() {
        auto p = (unsigned char *)GetModuleHandleW(nullptr); if (Fits(p)) return p; MEMORY_BASIC_INFORMATION q; void *seen = nullptr;
        for (p = (unsigned char *)0x10000; VirtualQuery(p, &q, sizeof q) == sizeof q;) { if (q.State == MEM_COMMIT && q.AllocationBase != seen) { seen = q.AllocationBase; if (Fits((unsigned char *)seen)) return (unsigned char *)seen; } auto n = (unsigned char *)q.BaseAddress + q.RegionSize; if (n <= p) break; p = n; }
        return nullptr; }
    float Get(unsigned a) const { const float v = *(volatile float *)(game + a); return v == v ? v : 0; }
    void Put(unsigned a, float v) { *(volatile float *)(game + a) = v; }
    void Back() { if (game && mine) { if (Get(WET) == setW) Put(WET, -1); if (Get(PUD) == setP) Put(PUD, -1); } mine = false; }
    // One frame. 1: the road starts to get wet, 2: dry again and handed back, 3: a mission or another menu has set the ground, which stays theirs
    int Step(float dt, bool on, float rain, float strength, float puddles, float wetS, float dryS) {
        if (!game) return 0; const float ow = Get(WET), op = Get(PUD); int r = 0;
        if (mine) { if (ow != setW || op != setP) { Back(); return 3; } } else if (ow >= 0 || op >= 0) return 0;
        const bool falls = on && rain > 0.02f; if (!mine) { if (!falls) return 0; mine = true; r = 1; wet = C(Get(NOW)); pud = C(Get(SEEN)); }
        if (falls) { const float a = C(0.55f + rain), b = C(0.25f + rain); if (wet < a) wet = fminf(a, wet + dt / wetS); if (pud < b) pud = fminf(b, pud + dt / (wetS * 1.6f)); }   // light rain: a damp road with few puddles
        else { const float k = on ? dt / dryS : dt / 3; wet -= k; pud -= k; if (wet < 0) wet = 0; if (pud < 0) pud = 0; if (wet <= 0 && pud <= 0) { Back(); return 2; } }
        setW = wet * strength; setP = pud * puddles; Put(WET, setW); Put(PUD, setP); Put(SEEN, setP); return r; }
    static float C(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
};
