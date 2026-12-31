// Compiles all.hlsl with Windows' d3dcompiler_47.dll into shaders12.h (three colour spaces: SDR, scRGB, HDR10)
#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include "hlsl.h"
int main() {
    HMODULE m = LoadLibraryA("d3dcompiler_47_n.dll"); if (!m) m = LoadLibraryA("d3dcompiler_47.dll"); auto c = (pD3DCompile)GetProcAddress(m, "D3DCompile"); const char *F[] = {"FullVS", "DropVS", "ScenePS", "MipPS", "DropPS", "LensPS"}; FILE *o = fopen("shaders12.h", "wb"); fputs("// Written by compile.cpp from all.hlsl\n#pragma once\n", o); size_t n[3][6];
    for (int s = 1; s < 4; s++) { char d[2] = {(char)('0' + s), 0}; D3D_SHADER_MACRO mc[] = {{"BUFFER_COLOR_SPACE", d}, {0, 0}}; for (int f = 0; f < 6; f++) { ID3DBlob *b = 0, *e = 0; if (FAILED(c(HLSL, sizeof HLSL - 1, 0, mc, 0, F[f], f < 2 ? "vs_5_0" : "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &b, &e))) { printf("FAILED %d %s %s\n", s, F[f], e ? (char *)e->GetBufferPointer() : ""); return 1; } if (e) printf("%s\n", (char *)e->GetBufferPointer()); auto p = (const unsigned char *)b->GetBufferPointer(); n[s - 1][f] = b->GetBufferSize(); fprintf(o, "alignas(16) static const unsigned char SH%d_%d[] = {", s, f); for (size_t i = 0; i < b->GetBufferSize(); i++) fprintf(o, i ? ",%d" : "%d", p[i]); fputs("};\n", o); } }
    fputs("static const struct { const void *p; unsigned n; } SHADERS[3][6] = {", o); for (int s = 1; s < 4; s++) { fputs("{", o); for (int f = 0; f < 6; f++) fprintf(o, "{SH%d_%d, %u}, ", s, f, (unsigned)n[s - 1][f]); fputs("}, ", o); } fputs("};\n", o); fclose(o); puts("compiled"); }
