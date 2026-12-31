import re,sys;sys.path.insert(0,'.')
from rows import R,P,T
s=open('RainLens.fx').read()
U=[(m[1],m[2]) for m in re.finditer(r'uniform (bool|float2|float4|float) (\w+) <',s)];U=[u for u in U]
order=[u for t in('float4','float2','float','bool') for u in U if u[0]==t]
cb=''.join('\t%s %s;\n'%('float' if t=='bool' else t,n+('_' if t=='bool' else '')) for t,n in order)
dec=s[s.index('// The screen'):s.index('//--SHARED')];body=s[s.index('//--SHARED'):s.index('//--END')]
H='cbuffer A : register(b0) {\n'+cb+'\tfloat4 RL_Px; float RL_Lod;\n};\ncbuffer B : register(b1) { float4 RL_D[1200]; };\n'+''.join('#define %s (%s_ > 0.5)\n'%(n,n) for t,n in order if t=='bool')+'''Texture2D RL_Back_T : register(t0); Texture2D RL_Scene_T : register(t1); Texture2D RL_Drop_T : register(t2);
SamplerState RL_Clamp : register(s0); SamplerState RL_Mirror : register(s1);
#define RL_Scene_S RL_Mirror
#define RL_Drop_S RL_Clamp
#define tex2Dlod(s, c) s##_T.SampleLevel(s##_S, (c).xy, (c).w)
#define BUFFER_PIXEL_SIZE RL_Px.zw
#define RL_ASPECT (RL_Px.x * RL_Px.w)
'''+dec+body+'''
struct Q { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
struct D { float4 pos : SV_Position; float2 q : TEXCOORD0; nointerpolation float4 k : TEXCOORD1; nointerpolation float4 ax : TEXCOORD2; };
Q FullVS(uint id : SV_VertexID) { Q o; o.uv = float2(id == 2 ? 2.0 : 0.0, id == 1 ? 2.0 : 0.0); o.pos = float4(o.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0); return o; }
float4 ScenePS(Q i) : SV_Target { return float4(RL_sq(RL_dec(RL_Back_T.SampleLevel(RL_Clamp, i.uv, 0.0).rgb)), 1.0); }
float4 MipPS(Q i) : SV_Target { return RL_Scene_T.SampleLevel(RL_Clamp, i.uv, RL_Lod); }
D DropVS(uint id : SV_VertexID)
{
	D o; uint i = id / 6, c = id % 6; float4 A = RL_D[i * 2], B = RL_D[i * 2 + 1];
	o.q = float2((c == 1 || c == 2 || c == 4) ? 1.0 : -1.0, (c == 2 || c == 4 || c == 5) ? 1.0 : -1.0) * 1.25;
	float kind = B.w >= 2.0 ? 1.0 : 0.0; o.k = float4(A.z, A.w, kind, B.w - kind * 2.0); o.ax = float4(B.xyz, 0.0);
	float2 p = A.xy + B.xy * o.q.x * A.z * B.z + float2(-B.y, B.x) * o.q.y * A.z / sqrt(max(B.z, 0.01));
	o.pos = A.z > 0.0 ? float4(p.x / RL_ASPECT * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0) : float4(-3.0, -3.0, 0.0, 1.0);
	return o;
}
float4 DropPS(D i) : SV_Target { return RL_drop(i.q, i.k, i.ax); }
float4 LensPS(Q i) : SV_Target { return float4(RL_lens(i.uv, RL_Back_T.SampleLevel(RL_Clamp, i.uv, 0.0).rgb), 1.0); }
'''
q=lambda t:'"'+t.replace('\\','\\\\').replace('"','\\"')+'"'
o='// Written by gen.py from rows.py and RainLens.fx\n#pragma once\n'
o+='static const char *const CB_NAMES[] = {'+', '.join(q(n) for t,n in order)+'};\nstatic const unsigned char CB_SIZES[] = {'+', '.join({'float4':'4','float2':'2'}.get(t,'1') for t,n in order)+'};\n'
o+='enum Key { '+', '.join('K_'+r[0] for r in R)+', COUNT };\nstruct Row { const char *key, *en, *vi, *tipEn, *tipVi; float def, lo, hi; char kind; unsigned char page; bool fx; };\nstatic const Row ROWS[COUNT] = {\n'
F=lambda v:repr(float(v))+'f'
o+=''.join('    {%s, %s, %s, %s, \'%s\', %d, %s},\n'%(', '.join(q(x) for x in(r[0],r[2],r[3],r[4],r[5])),F(r[6]),F(r[7]),F(r[8]),r[9],r[1],'true' if r[10] else 'false') for r in R)
o+='};\nstatic const char *const TABS[%d][2] = {'%len(T)+', '.join('{%s, %s}'%(q(a),q(b)) for a,b in T)+'};\nstruct Preset { const char *en, *vi; struct { Key k; float v; } set[14]; int n; };\nstatic const Preset PRESETS[] = {\n'
o+=''.join('    {%s, %s, {%s}, %d},\n'%(q(a),q(b),', '.join('{K_%s, %s}'%(k,F(v)) for k,v in d.items()) or '{}',len(d)) for a,b,d in P)+'};\n'
open('hlsl.h','w').write('static const char HLSL[] = R"RAIN('+H+')RAIN";\n');open('tables.h','w').write(o);open('all.hlsl','w').write(H)
