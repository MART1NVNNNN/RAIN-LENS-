// Draws the lens with Direct3D 12 on the command list ViceHook gives before the game's picture goes out: no ReShade needed.
#pragma once
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "shaders12.h"
struct Present12 { uint32_t size; IDXGISwapChain3 *swapChain; ID3D12CommandQueue *queue; ID3D12Device *device; ID3D12GraphicsCommandList *list; ID3D12Resource *back; uint64_t rtv; int width, height; uint32_t format; };
class Fx12 {
public:
    const char *error = nullptr; int space = 1;
    bool Fits(const Present12 &p) const { return p.device == dev && p.format == fmt && p.width == w && p.height == h; }
    // cb: the values in CB order; drops: 1200 float4; quads: how many to draw
    bool Draw(const Present12 &p, const float *cb, int cbFloats, const float *drops) {
        ID3D12GraphicsCommandList *c = p.list; slot = (slot + 1) % SLOTS; uint8_t *up = map + slot * SLOT; const D3D12_GPU_VIRTUAL_ADDRESS ga = ring->GetGPUVirtualAddress() + slot * SLOT;
        memcpy(up, drops, 19200); float px[4] = {(float)w, (float)h, 1.f / w, 1.f / h};
        for (int i = 0; i < 8; i++) { float *f = (float *)(up + 19456 + i * 512); memcpy(f, cb, cbFloats * 4); const int at = (cbFloats + 3) & ~3; memcpy(f + at, px, 16); f[at + 4] = (float)(i - 1); }
        Bar(c, p.back, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE); Bar(c, copy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST); c->CopyResource(copy, p.back); Bar(c, copy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE); Bar(c, p.back, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        c->SetDescriptorHeaps(1, &srv); c->SetGraphicsRootSignature(root); D3D12_GPU_DESCRIPTOR_HANDLE g; srv->GetGPUDescriptorHandleForHeapStart(&g);
        c->SetGraphicsRootConstantBufferView(1, ga); c->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        auto view = [&](int a) { D3D12_GPU_DESCRIPTOR_HANDLE x = g; x.ptr += (UINT64)a * si; c->SetGraphicsRootDescriptorTable(2, x); };
        auto target = [&](D3D12_CPU_DESCRIPTOR_HANDLE t, int tw, int th) { D3D12_VIEWPORT v = {0, 0, (float)tw, (float)th, 0, 1}; D3D12_RECT r = {0, 0, tw, th}; c->OMSetRenderTargets(1, &t, FALSE, nullptr); c->RSSetViewports(1, &v); c->RSSetScissorRects(1, &r); };
        auto cbv = [&](int i) { c->SetGraphicsRootConstantBufferView(0, ga + 19456 + i * 512); };
        Bar(c, scene, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, 0); target(Rt(0), w / 2, h / 2); cbv(0); view(3); c->SetPipelineState(pso[0]); c->DrawInstanced(3, 1, 0, 0); Bar(c, scene, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, 0);
        c->SetPipelineState(pso[1]); view(0);
        for (int m = 1; m < MIPS; m++) { Bar(c, scene, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, m); c->SetGraphicsRootDescriptorTable(2, {g.ptr + (UINT64)(6 + (m - 1) * 3) * si}); cbv(1); target(Rt(m), Max1(w / 2 >> m), Max1(h / 2 >> m)); c->DrawInstanced(3, 1, 0, 0); Bar(c, scene, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, m); }
        Bar(c, drop, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET); target(Rt(MIPS), w, h); const float zero[4] = {}; c->ClearRenderTargetView(Rt(MIPS), zero, 0, nullptr); cbv(0); view(3); c->SetPipelineState(pso[2]); c->DrawInstanced(3600, 1, 0, 0); Bar(c, drop, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        target({(SIZE_T)p.rtv}, w, h); view(0); c->SetPipelineState(pso[3]); c->DrawInstanced(3, 1, 0, 0); return true;
    }
    // Slow (it makes the pipelines): call it on a thread of its own. A new size or HDR mode gets a new Fx12; the old one is left as frames on their way may use it
    bool Make(const Present12 &p) {
        dev = p.device; w = p.width; h = p.height; fmt = p.format; const DXGI_FORMAT F = (DXGI_FORMAT)fmt, HF = DXGI_FORMAT_R16G16B16A16_FLOAT;
        space = F == DXGI_FORMAT_R16G16B16A16_FLOAT ? 2 : 1;
        if (F == DXGI_FORMAT_R10G10B10A2_UNORM && p.swapChain) { IDXGIOutput *o = nullptr; IDXGIOutput6 *o6 = nullptr; if (SUCCEEDED(p.swapChain->GetContainingOutput(&o)) && o) { if (SUCCEEDED(o->QueryInterface(IID_IDXGIOutput6, (void **)&o6)) && o6) { DXGI_OUTPUT_DESC1 d = {}; if (SUCCEEDED(o6->GetDesc1(&d)) && d.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020) space = 3; o6->Release(); } o->Release(); } }
        copy = Tex(w, h, 1, F, false); scene = Tex(w / 2, h / 2, MIPS, HF, true); drop = Tex(w, h, 1, HF, true); if (!copy || !scene || !drop) return Fail("no textures");
        D3D12_DESCRIPTOR_HEAP_DESC hd = {D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 6 + 3 * MIPS, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0}; dev->CreateDescriptorHeap(&hd, IID_ID3D12DescriptorHeap, (void **)&srv); hd = {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, MIPS + 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0}; dev->CreateDescriptorHeap(&hd, IID_ID3D12DescriptorHeap, (void **)&rtvs); if (!srv || !rtvs) return Fail("no descriptor heaps");
        si = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV); ri = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV); D3D12_CPU_DESCRIPTOR_HANDLE c0; srv->GetCPUDescriptorHandleForHeapStart(&c0);
        auto sv = [&](int i, ID3D12Resource *r, DXGI_FORMAT f, int first, int n) { D3D12_SHADER_RESOURCE_VIEW_DESC d = {}; d.Format = f; d.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; d.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; d.Texture2D.MostDetailedMip = first; d.Texture2D.MipLevels = n; D3D12_CPU_DESCRIPTOR_HANDLE x = c0; x.ptr += (SIZE_T)i * si; dev->CreateShaderResourceView(r, &d, x); };
        // tables of three: 0 = all to read, 3 = while the scene and the drops are written, 6 + 3n = mip n alone
        for (int t = 0; t < 2; t++) { sv(t * 3, copy, F, 0, 1); sv(t * 3 + 1, t ? copy : scene, t ? F : HF, 0, t ? 1 : MIPS); sv(t * 3 + 2, t ? copy : drop, t ? F : HF, 0, 1); }
        for (int m = 0; m < MIPS; m++) { sv(6 + m * 3, copy, F, 0, 1); sv(7 + m * 3, scene, HF, m, 1); sv(8 + m * 3, copy, F, 0, 1); }
        for (int m = 0; m <= MIPS; m++) { D3D12_RENDER_TARGET_VIEW_DESC d = {}; d.Format = HF; d.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D; d.Texture2D.MipSlice = m < MIPS ? m : 0; dev->CreateRenderTargetView(m < MIPS ? scene : drop, &d, Rt(m)); }
        { D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_UPLOAD}; D3D12_RESOURCE_DESC d = {}; d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; d.Width = (UINT64)SLOTS * SLOT; d.Height = d.DepthOrArraySize = d.MipLevels = 1; d.SampleDesc.Count = 1; d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR; ring = nullptr; dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_ID3D12Resource, (void **)&ring); D3D12_RANGE none = {0, 0}; if (!ring || FAILED(ring->Map(0, &none, (void **)&map))) return Fail("no upload buffer"); }
        D3D12_DESCRIPTOR_RANGE rg = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 0, 0, 0}; D3D12_ROOT_PARAMETER rp[3] = {}; for (int i = 0; i < 2; i++) { rp[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; rp[i].Descriptor.ShaderRegister = i; } rp[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; rp[2].DescriptorTable = {1, &rg}; rp[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_STATIC_SAMPLER_DESC ss[2] = {}; for (int i = 0; i < 2; i++) { ss[i].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR; ss[i].AddressU = ss[i].AddressV = ss[i].AddressW = i ? D3D12_TEXTURE_ADDRESS_MODE_MIRROR : D3D12_TEXTURE_ADDRESS_MODE_CLAMP; ss[i].MaxLOD = D3D12_FLOAT32_MAX; ss[i].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER; ss[i].ShaderRegister = i; ss[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL; }
        D3D12_ROOT_SIGNATURE_DESC rd = {3, rp, 2, ss, D3D12_ROOT_SIGNATURE_FLAG_NONE}; ID3DBlob *b = nullptr, *e = nullptr; auto ser = (PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)(void *)GetProcAddress(GetModuleHandleW(L"d3d12.dll"), "D3D12SerializeRootSignature"); if (!ser) return Fail("no D3D12SerializeRootSignature"); const HRESULT sr = ser(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &b, &e); if (FAILED(sr)) { snprintf(text, sizeof text, "root signature %08lx %.200s", (unsigned long)sr, e ? (const char *)e->GetBufferPointer() : ""); error = text; return false; } root = nullptr; dev->CreateRootSignature(0, b->GetBufferPointer(), b->GetBufferSize(), IID_ID3D12RootSignature, (void **)&root); b->Release(); if (!root) return Fail("CreateRootSignature");
        auto sh = [&](int i) { return D3D12_SHADER_BYTECODE{SHADERS[space - 1][i].p, SHADERS[space - 1][i].n}; };
        for (int i = 0; i < 4; i++) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {}; d.pRootSignature = root; d.VS = sh(i == 2 ? 1 : 0); d.PS = sh(2 + i); auto &t = d.BlendState.RenderTarget[0]; t.SrcBlend = t.SrcBlendAlpha = D3D12_BLEND_ONE; t.DestBlend = t.DestBlendAlpha = D3D12_BLEND_ZERO; t.BlendOp = t.BlendOpAlpha = D3D12_BLEND_OP_ADD; t.LogicOp = D3D12_LOGIC_OP_NOOP; t.RenderTargetWriteMask = i == 3 ? 7 : 15;
            if (i == 2) { t.BlendEnable = TRUE; t.SrcBlend = D3D12_BLEND_SRC_ALPHA; t.DestBlend = t.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA; } d.SampleMask = ~0u; d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; d.RasterizerState.DepthClipEnable = TRUE; d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; d.NumRenderTargets = 1; d.RTVFormats[0] = i == 3 ? F : HF; d.SampleDesc.Count = 1; pso[i] = nullptr; const HRESULT r = dev->CreateGraphicsPipelineState(&d, IID_ID3D12PipelineState, (void **)&pso[i]); if (FAILED(r)) { snprintf(text, sizeof text, "pipeline %d: %08lx", i, (unsigned long)r); error = text; return false; } }
        return true;
    }
private:
    static constexpr int SLOTS = 16, SLOT = 65536, MIPS = 7; ID3D12Device *dev = nullptr; uint32_t fmt = 0; int w = 0, h = 0, slot = 0; UINT si = 0, ri = 0; uint8_t *map = nullptr;
    ID3D12Resource *copy = nullptr, *scene = nullptr, *drop = nullptr, *ring = nullptr; ID3D12DescriptorHeap *srv = nullptr, *rtvs = nullptr; ID3D12RootSignature *root = nullptr; ID3D12PipelineState *pso[4] = {};
    static int Max1(int v) { return v > 1 ? v : 1; }
    D3D12_CPU_DESCRIPTOR_HANDLE Rt(int i) { D3D12_CPU_DESCRIPTOR_HANDLE r; rtvs->GetCPUDescriptorHandleForHeapStart(&r); r.ptr += (SIZE_T)i * ri; return r; }
    static void Bar(ID3D12GraphicsCommandList *c, ID3D12Resource *r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b, UINT sub = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES) { D3D12_RESOURCE_BARRIER x = {}; x.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; x.Transition = {r, sub, a, b}; c->ResourceBarrier(1, &x); }
    ID3D12Resource *Tex(int tw, int th, int mips, DXGI_FORMAT f, bool rt) { D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_DEFAULT}; D3D12_RESOURCE_DESC d = {}; d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = tw; d.Height = th; d.DepthOrArraySize = 1; d.MipLevels = (UINT16)mips; d.Format = f; d.SampleDesc.Count = 1; d.Flags = rt ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : D3D12_RESOURCE_FLAG_NONE; D3D12_CLEAR_VALUE cv = {}; cv.Format = f; ID3D12Resource *r = nullptr; dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, rt ? &cv : nullptr, IID_ID3D12Resource, (void **)&r); return r; }
    bool Fail(const char *e) { error = e; return false; }
    char text[400];
};
