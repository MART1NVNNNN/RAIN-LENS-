// VISE brings a ViceHook of its own that never hands out the game's picture. With it Rain Lens takes the picture itself, the way VISE
// does: it stands in front of Present in the table of the swap chain. Only where VISE already stands there, so a VISE that was told to
// keep out of the way (frame_gen_compat = safe) is never gone behind.
#pragma once
struct Own12 {
    typedef HRESULT (WINAPI *PresentFn)(IDXGISwapChain *, UINT, UINT); typedef HRESULT (WINAPI *Present1Fn)(IDXGISwapChain1 *, UINT, UINT, const DXGI_PRESENT_PARAMETERS *); typedef void (WINAPI *RunFn)(ID3D12CommandQueue *, UINT, ID3D12CommandList *const *);
    typedef bool (*FrameFn)(const Present12 *);      // true: something was drawn
    static inline PresentFn o_present; static inline Present1Fn o_present1; static inline RunFn o_run; static inline FrameFn frame; static inline std::atomic<bool> off{false}; static inline thread_local int deep = 0; static inline thread_local ID3D12CommandQueue *mine = nullptr;
    static inline std::atomic<ID3D12CommandQueue *> last{nullptr}; static inline std::atomic<int> queues{0};
    enum { N = 8 }; static inline ID3D12Device *dev; static inline ID3D12CommandQueue *queue; static inline ID3D12CommandAllocator *al[N]; static inline ID3D12GraphicsCommandList *list; static inline ID3D12Fence *fence; static inline ID3D12DescriptorHeap *rtv; static inline UINT64 value, used[N]; static inline int slot; static inline const char *error;

    static bool Put(void **at, void *to, void **was) { DWORD o; if (!VirtualProtect(at, 8, PAGE_READWRITE, &o)) return false; *was = *at; MemoryBarrier(); InterlockedExchangePointer(at, to); VirtualProtect(at, 8, o, &o); return true; }
    static void WINAPI Run(ID3D12CommandQueue *q, UINT n, ID3D12CommandList *const *l) { if (q != mine && !off) { D3D12_COMMAND_QUEUE_DESC d; Desc(q, &d); if (d.Type == D3D12_COMMAND_LIST_TYPE_DIRECT) { mine = q; if (last.exchange(q) != q) queues++; } } o_run(q, n, l); }
    static void Desc(ID3D12CommandQueue *q, D3D12_COMMAND_QUEUE_DESC *d) { typedef D3D12_COMMAND_QUEUE_DESC *(WINAPI *F)(ID3D12CommandQueue *, D3D12_COMMAND_QUEUE_DESC *); (*(F **)q)[18](q, d); }   // a struct handed back goes through a pointer in this ABI
    static HRESULT WINAPI Present(IDXGISwapChain *s, UINT i, UINT f) { if (!deep && !(f & DXGI_PRESENT_TEST) && !off) { deep++; Take(s); deep--; } deep++; const HRESULT r = o_present(s, i, f); deep--; return r; }
    static HRESULT WINAPI Present1(IDXGISwapChain1 *s, UINT i, UINT f, const DXGI_PRESENT_PARAMETERS *p) { if (!deep && !(f & DXGI_PRESENT_TEST) && !off) { deep++; Take(s); deep--; } deep++; const HRESULT r = o_present1(s, i, f, p); deep--; return r; }

    static void Drop() { for (auto &a : al) { if (a) a->Release(); a = nullptr; } if (list) list->Release(); list = nullptr; if (fence) fence->Release(); fence = nullptr; if (rtv) rtv->Release(); rtv = nullptr; if (queue) queue->Release(); queue = nullptr; if (dev) dev->Release(); dev = nullptr; }
    static bool Ready(ID3D12Device *d, ID3D12CommandQueue *q) {
        if (dev == d && queue == q) return true; if (fence && value && fence->GetCompletedValue() < value) return false; Drop(); dev = d; dev->AddRef(); queue = q; queue->AddRef(); value = 0; slot = 0; for (auto &u : used) u = 0;
        D3D12_DESCRIPTOR_HEAP_DESC h = {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, N, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0}; bool ok = SUCCEEDED(d->CreateDescriptorHeap(&h, IID_ID3D12DescriptorHeap, (void **)&rtv)) && SUCCEEDED(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_ID3D12Fence, (void **)&fence));
        for (auto &a : al) ok = ok && SUCCEEDED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_ID3D12CommandAllocator, (void **)&a)); ok = ok && SUCCEEDED(d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, al[0], nullptr, IID_ID3D12GraphicsCommandList, (void **)&list)) && SUCCEEDED(list->Close());
        if (!ok) { error = "no command list"; off = true; } return ok; }
    static void Take(IDXGISwapChain *s) {
        static SRWLOCK lock = SRWLOCK_INIT; if (!TryAcquireSRWLockExclusive(&lock)) return; IDXGISwapChain3 *s3 = nullptr; ID3D12Device *d = nullptr, *qd = nullptr; ID3D12Resource *b = nullptr; static int alone = 0;
        // The picture belongs to the queue that the game presents with: the one this thread ran last. From another thread only if the game has no second one
        ID3D12CommandQueue *q = mine; if (!q && queues == 1 && ++alone > 120) q = last;
        if (q && SUCCEEDED(s->GetDevice(IID_ID3D12Device, (void **)&d)) && SUCCEEDED(q->GetDevice(IID_ID3D12Device, (void **)&qd)) && d == qd && SUCCEEDED(s->QueryInterface(IID_IDXGISwapChain3, (void **)&s3)) && SUCCEEDED(s3->GetBuffer(s3->GetCurrentBackBufferIndex(), IID_ID3D12Resource, (void **)&b)) && Ready(d, q)) {
            DXGI_SWAP_CHAIN_DESC1 sd = {}; s3->GetDesc1(&sd); const UINT64 done = fence->GetCompletedValue(); if (done == ~0ull) { error = "the graphics card was lost"; off = true; }
            else if (sd.Height >= 200 && used[slot] <= done && SUCCEEDED(al[slot]->Reset()) && SUCCEEDED(list->Reset(al[slot], nullptr))) {
                D3D12_CPU_DESCRIPTOR_HANDLE h; rtv->GetCPUDescriptorHandleForHeapStart(&h); h.ptr += (SIZE_T)slot * d->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV); d->CreateRenderTargetView(b, nullptr, h);
                auto bar = [&](D3D12_RESOURCE_STATES x, D3D12_RESOURCE_STATES y) { D3D12_RESOURCE_BARRIER r = {}; r.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; r.Transition = {b, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, x, y}; list->ResourceBarrier(1, &r); };
                bar(D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET); const Present12 p = {sizeof(Present12), s3, q, d, list, b, h.ptr, (int)sd.Width, (int)sd.Height, (uint32_t)sd.Format}; const bool drew = frame(&p); bar(D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
                if (SUCCEEDED(list->Close()) && drew) { ID3D12CommandList *l = list; q->ExecuteCommandLists(1, &l); q->Signal(fence, ++value); used[slot] = value; slot = (slot + 1) % N; } } }
        if (b) b->Release(); if (s3) s3->Release(); if (qd) qd->Release(); if (d) d->Release(); ReleaseSRWLockExclusive(&lock); }

    // Where are the tables? VISE has left a pointer of its own in each, between pointers of the module that the table belongs to: that
    // finds them by looking through dxgi.dll and d3d12.dll alone. No Direct3D device or window is made for it
    struct Mod { BYTE *a, *e; bool Has(const void *p) const { return (BYTE *)p >= a && (BYTE *)p < e; } };
    static Mod Span(HMODULE m) { auto b = (BYTE *)m; return {b, b + ((IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew))->OptionalHeader.SizeOfImage}; }
    static void **Table(HMODULE m, const Mod &vise, int at, int before, int after) {
        const Mod s = Span(m); auto nt = (IMAGE_NT_HEADERS *)(s.a + ((IMAGE_DOS_HEADER *)s.a)->e_lfanew); auto sec = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) { if (sec[i].Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_DISCARDABLE) || !(sec[i].Characteristics & IMAGE_SCN_MEM_READ)) continue;
            BYTE *p = s.a + sec[i].VirtualAddress, *end = p + sec[i].Misc.VirtualSize;
            while (p < end) { MEMORY_BASIC_INFORMATION q; if (!VirtualQuery(p, &q, sizeof q)) break; BYTE *e = (BYTE *)q.BaseAddress + q.RegionSize; if (e > end) e = end; if (q.State == MEM_COMMIT && !(q.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                for (void **v = (void **)p; (BYTE *)(v + 1) <= e; v++) if (vise.Has(*v) && (BYTE *)(v - before) >= s.a + sec[i].VirtualAddress && (BYTE *)(v + after + 1) <= end) { int odd = 0; for (int k = 1; k <= before; k++) odd += !s.Has(v[-k]); for (int k = 1; k <= after; k++) odd += !s.Has(v[k]); if (odd <= 2) return v - at; }   // another overlay may have taken a place or two
                p = e; } }
        return nullptr; }
    // 1 in place, 0 VISE is not there (yet), -1 no way
    static int Start(FrameFn fn) {
        HMODULE vise = GetModuleHandleW(L"vise_core.dll"); if (!vise) return 0; const Mod vm = Span(vise); static HMODULE all[1024]; DWORD n = 0; if (!K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &n)) return 0; n /= sizeof(HMODULE); if (n > 1024) n = 1024; void **sv = nullptr, **qv = nullptr;
        for (DWORD i = 0; i < n; i++) { char full[MAX_PATH] = ""; GetModuleFileNameA(all[i], full, MAX_PATH); const char *name = strrchr(full, '\\'); name = name ? name + 1 : full; if (!sv && !_stricmp(name, "dxgi.dll")) sv = Table(all[i], vm, 8, 8, 4); else if (!qv && (!_stricmp(name, "d3d12.dll") || !_stricmp(name, "D3D12Core.dll") || !_stricmp(name, "wined3d.dll"))) qv = Table(all[i], vm, 10, 10, 8); }
        if (!sv || !qv) return 0; HMODULE me; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)(void *)Present, &me); frame = fn;
        return Put(&qv[10], (void *)Run, (void **)&o_run) && Put(&sv[22], (void *)Present1, (void **)&o_present1) && Put(&sv[8], (void *)Present, (void **)&o_present) ? 1 : -1; }
};
