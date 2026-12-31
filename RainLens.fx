// RainLens 0.3 by Martin Pham - rain on the camera lens for GTA VI PC ports. GPL-3.0-or-later.
// RainLens.asi moves every drop and sets every value here; its menu is the backslash key in the game.
#include "ReShade.fxh"

uniform bool KeepMap < source="rainlens"; > = true;
uniform float Opacity < source="rainlens"; > = 1.0;
uniform float Bend < source="rainlens"; > = 0.6;
uniform float Soft < source="rainlens"; > = 0.12;
uniform float Round < source="rainlens"; > = 0.6;
uniform float DotBend < source="rainlens"; > = 0.4;
uniform float DotSoft < source="rainlens"; > = 0.5;
uniform float DotRing < source="rainlens"; > = 0.5;
uniform float EdgeBlur < source="rainlens"; > = 0.15;
uniform float Spectrum < source="rainlens"; > = 0.5;
uniform float Shine < source="rainlens"; > = 0.5;
uniform float EdgeDark < source="rainlens"; > = 0.6;
uniform float Light < source="rainlens"; > = 1.05;
uniform float Mist < source="rainlens"; > = 0.0;

uniform float RL_Wet < source="rainlens_wet"; > = 0.0;
uniform float RL_Show < source="rainlens_show"; > = 0.0;
uniform float RL_Speed < source="rainlens_speed"; > = 0.0;
uniform float2 RL_Foe < source="rainlens_foe"; >;
uniform float4 RL_Menu < source="rainlens_menu"; > = float4(2.0, 2.0, 2.0, 2.0);
#define RL_N 600
uniform float4 RL_D[1200] < source="rainlens_drops"; >;   // a drop: x, y, radius, shape | direction x, y, stretch, kind * 2 + alpha

#define RL_ASPECT (BUFFER_WIDTH * BUFFER_RCP_HEIGHT)
#ifndef BUFFER_COLOR_SPACE
	#define BUFFER_COLOR_SPACE 1
#endif

texture2D RL_SceneTex { Width = BUFFER_WIDTH / 2; Height = BUFFER_HEIGHT / 2; Format = RGBA16F; MipLevels = 7; };
sampler2D RL_Scene { Texture = RL_SceneTex; AddressU = MIRROR; AddressV = MIRROR; };
texture2D RL_DropTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA16F; };
sampler2D RL_Drop { Texture = RL_DropTex; };

// The screen's values as light, 1 = paper white (203 nits), and back
#if BUFFER_COLOR_SPACE == 3
float3 RL_dec(float3 c) { float3 p = pow(saturate(c), 1.0 / 78.84375); return pow(max(p - 0.8359375, 0.0) / (18.8515625 - 18.6875 * p), 1.0 / 0.1593017578) * (10000.0 / 203.0); }
float3 RL_enc(float3 c) { float3 y = pow(max(c, 0.0) * (203.0 / 10000.0), 0.1593017578); return pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), 78.84375); }
#elif BUFFER_COLOR_SPACE == 2
float3 RL_dec(float3 c) { return max(c, 0.0) * (80.0 / 203.0); }
float3 RL_enc(float3 c) { return c * (203.0 / 80.0); }
#else
float3 RL_dec(float3 c) { return pow(max(c, 0.0), 2.2); }
float3 RL_enc(float3 c) { return pow(max(c, 0.0), 1.0 / 2.2); }
#endif

//--SHARED
float RL_lum(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
float3 RL_sq(float3 c) { return c / (1.0 + max(c.r, max(c.g, c.b))); }                 // keeps the sun from sparkling in the mips
float3 RL_un(float3 c) { return c / max(1.0 - max(c.r, max(c.g, c.b)), 0.004); }

// One drop. q: place in it, 1 = its edge. k: radius, shape, kind, alpha. Gives the slope of the water (screen axes), the kind and the cover.
float4 RL_drop(float2 q, float4 k, float4 ax)
{
	float dots = k.z, tear = saturate((ax.z - 1.15) * 0.9) * (1.0 - dots);
	q.y /= lerp(1.0, saturate(0.30 + 0.70 * sqrt(saturate((q.x + 1.05) / 1.25))), tear);
	float a = atan2(q.y, q.x), s = k.y * 6.2831853;
	float wob = (1.0 - Round) * 2.0 * (1.0 - dots) * (1.0 - tear) * (0.075 * sin(2.0 * a + s) + 0.050 * sin(3.0 * a + s * 2.7) + 0.030 * sin(5.0 * a + s * 4.1));
	float r = length(q) * (1.0 + wob), aa = 1.1 * BUFFER_PIXEL_SIZE.y / max(k.x, 0.0005);
	float cov = smoothstep(1.0 + aa * 0.5, 1.0 - aa - 0.20 * dots, r);
	float2 n = q / max(length(q), 0.0001) * pow(clamp(r, 0.0, 1.0), lerp(1.30, 3.2, dots));
	return float4(ax.xy * n.x + float2(-ax.y, ax.x) * n.y, dots, cov * k.w);
}
float RL_mask(float2 uv)
{
	float2 b = max(max(RL_Menu.xy - uv, uv - RL_Menu.zw), 0.0); float k = smoothstep(0.0, 0.012, length(b));
	if (!KeepMap) return k;
	float2 d = max(abs(uv - float2(0.095, 0.895)) - float2(0.075, 0.075), 0.0);
	return k * smoothstep(0.0, 0.03, length(d));
}

float3 RL_lens(float2 uv, float3 org)
{
	float m = RL_mask(uv); float4 d = tex2Dlod(RL_Drop, float4(uv, 0.0, 0.0));
	float cov = saturate(d.a * Opacity * RL_Show) * m, wet = RL_Wet * RL_Show * m;
	float2 foe = float2(0.5 + RL_Foe.x, 0.48 - RL_Foe.y), v = uv - foe;
	float edge = smoothstep(0.18, 0.65, length(v)) * saturate(RL_Speed) * wet * EdgeBlur, mist = Mist * wet;
	if (cov < 0.002 && edge < 0.01 && mist < 0.01) return org;
	float3 col = RL_dec(org);
	if (edge > 0.01)
	{
		float3 s = RL_sq(col);
		for (int i = 1; i <= 6; i++) s += tex2Dlod(RL_Scene, float4(uv - v * edge * 0.16 * (i / 6.0), 0.0, 0.5)).rgb;
		col = lerp(col, RL_un(s / 7.0), saturate(edge * 8.0));
	}
	if (mist > 0.01)
	{
		float3 f = RL_un(tex2Dlod(RL_Scene, float4(uv, 0.0, 1.5 + 3.0 * mist)).rgb);
		col = lerp(col, f * 0.96 + 0.02, saturate(mist * 0.95));
	}
	if (cov < 0.002) return RL_enc(col);
	float2 n = d.xy / d.a; float dots = saturate(d.z / d.a), e = saturate(length(n));
	float lod = lerp(Soft * 3.2, DotSoft * 4.2, dots), bend = lerp(0.05 + 0.45 * Bend, 0.02 + 0.20 * DotBend, dots);
	float2 off = -n * bend * float2(1.0 / RL_ASPECT, 1.0);
	// The prism: every colour is bent by its own amount
	float3 c = 0.0, w = 0.0;
	for (int j = 0; j < 7; j++)
	{
		float t = j / 3.0 - 1.0; float3 f = saturate(1.0 - abs(float3(t + 0.75, t, t - 0.75)) * 1.25);
		c += f * tex2Dlod(RL_Scene, float4(uv + off * (1.0 + t * Spectrum * 0.55), 0.0, lod)).rgb; w += f;
	}
	c = RL_un(c / w);
	float amb = RL_lum(RL_un(tex2Dlod(RL_Scene, float4(uv, 0.0, 6.0)).rgb));
	c *= Light * (1.0 - EdgeDark * smoothstep(0.45, 0.92, e) * (1.0 - dots));
	float3 rain = 0.5 + 0.5 * cos(6.2831853 * (e * 1.5 - float3(0.0, 0.33, 0.67)));
	c *= 1.0 + (rain - 0.5) * Spectrum * 0.75 * smoothstep(0.45, 0.85, e);
	// Light comes from the upper left: a spot there, and a soft glow through the drop on the other side
	float2 ld = float2(-0.55, -0.83); float spot = smoothstep(0.34, 0.12, length(n - ld * 0.42)), glow = pow(saturate(dot(n, -ld)), 3.0);
	c += Shine * (amb * 1.6 + 0.03) * (spot * 0.85 * (1.0 - dots) + glow * 0.40 * (1.0 - 0.5 * dots));
	c += dots * DotRing * (RL_lum(c) * 0.55 + amb * 0.75 + 0.02) * (0.24 + 0.75 * smoothstep(0.22, 0.62, e) * smoothstep(1.0, 0.70, e));
	return RL_enc(lerp(col, c, cov));
}
//--END

float4 RL_ScenePS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return float4(RL_sq(RL_dec(tex2Dlod(ReShade::BackBuffer, float4(uv, 0.0, 0.0)).rgb)), 1.0); }

void RL_DropVS(in uint id : SV_VertexID, out float4 pos : SV_Position, out float2 q : TEXCOORD0, nointerpolation out float4 k : TEXCOORD1, nointerpolation out float4 ax : TEXCOORD2)
{
	uint i = id / 6, c = id % 6; float4 A = RL_D[i * 2], B = RL_D[i * 2 + 1];
	q = float2((c == 1 || c == 2 || c == 4) ? 1.0 : -1.0, (c == 2 || c == 4 || c == 5) ? 1.0 : -1.0) * 1.25;
	float kind = B.w >= 2.0 ? 1.0 : 0.0; k = float4(A.z, A.w, kind, B.w - kind * 2.0); ax = float4(B.xyz, 0.0);
	float2 p = A.xy + B.xy * q.x * A.z * B.z + float2(-B.y, B.x) * q.y * A.z / sqrt(max(B.z, 0.01));
	pos = A.z > 0.0 ? float4(p.x / RL_ASPECT * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0) : float4(-3.0, -3.0, 0.0, 1.0);
}
float4 RL_DropPS(float4 pos : SV_Position, float2 q : TEXCOORD0, nointerpolation float4 k : TEXCOORD1, nointerpolation float4 ax : TEXCOORD2) : SV_Target { return RL_drop(q, k, ax); }
float3 RL_LensPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return RL_lens(uv, tex2Dlod(ReShade::BackBuffer, float4(uv, 0.0, 0.0)).rgb); }

technique RainLens < ui_label="Rain Lens"; ui_tooltip="Rain on the camera lens. Menu: the backslash key in the game."; >
{
	pass { VertexShader = PostProcessVS; PixelShader = RL_ScenePS; RenderTarget = RL_SceneTex; }
	pass { VertexShader = RL_DropVS; PixelShader = RL_DropPS; RenderTarget = RL_DropTex; ClearRenderTargets = true; VertexCount = 3600; PrimitiveTopology = TRIANGLELIST;
		BlendEnable = true; SrcBlend = SRCALPHA; DestBlend = INVSRCALPHA; SrcBlendAlpha = ONE; DestBlendAlpha = INVSRCALPHA; }
	pass { VertexShader = PostProcessVS; PixelShader = RL_LensPS; }
}
