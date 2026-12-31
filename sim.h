// The drops. Lengths in screen heights, x from the left, y from the top; speed 1 = 160 km/h.
#pragma once
#ifdef RL_WASM
using uint8_t = unsigned char; using uint32_t = unsigned int; extern "C" { __attribute__((import_module("m"), import_name("sin"))) float rl_sin(float); __attribute__((import_module("m"), import_name("cos"))) float rl_cos(float); __attribute__((import_module("m"), import_name("cbrt"))) float rl_cbrt(float); void *memset(void *, int, unsigned long); void *memcpy(void *, const void *, unsigned long); }
#define sinf rl_sin
#define cosf rl_cos
#define cbrtf rl_cbrt
#define sqrtf __builtin_sqrtf
#define fmaxf(a, b) __builtin_wasm_max_f32(a, b)
#define fminf(a, b) __builtin_wasm_min_f32(a, b)
#else
#include <cmath>
#include <cstdint>
#include <cstring>
#endif
struct SimIn { float aspect, wet, speed, foeX, foeY, yaw; bool classic, dots, streaks; float amount, size, variety, space, runs, life, pull, stretch, trails, sway, sAmount, sLength, sPower, dAmount, dSize, dTime, dPower, dry; };
class Sim {
public:
    static constexpr int N = 600; float out[N * 8] = {}; int count = 0;
    void Step(float dt, const SimIn &s) {
        const float cx = (0.5f + s.foeX) * s.aspect, cy = 0.48f - s.foeY, W = fmaxf(0, s.speed * s.pull * 1.35f - 0.05f); count = 0; int glass = 0;
        for (int i = 0; i < N; i++) { P &p = d[i]; if (!p.on) continue; Move(p, i, dt, s, cx, cy, W); if (p.on) { count++; if (p.kind == 0) glass++; } } glass0 = glass;
        if (s.wet > 0.003f && s.classic) {                                                  // keep the lens as wet as asked: more hits while the wind clears it
            const float want = s.wet * s.amount * 300 / (0.35f + 0.65f * s.size); q0 += dt * (fmaxf(0, want - glass) * (1.1f + 5.0f * W) + want * 0.06f); if (q0 > 40) q0 = 40;
            while (q0 >= 1) { q0--; if (glass < 460) { Hit(s); glass++; } } } else q0 = 0;
        if (s.wet > 0.003f && s.dots) {                                                     // a few round dots, then a splash of them, then a pause
            burst -= dt; if (burst < 0) { burst = 1.2f + 2.6f * Rnd(); left = 2 + (int)(Rnd() * 6 * (0.4f + s.dAmount)); bx = Rnd() * s.aspect; by = Rnd(); }
            q1 += dt * s.wet * s.dAmount * (7 + 9 * s.speed + (left > 0 ? 30 : 0)); if (q1 > 8) q1 = 8;
            while (q1 >= 1) { q1--; P *p = Free(2); if (!p) break; const float u = Rnd(); p->r = (0.026f + 0.028f * u + (Rnd() < 0.15f ? 0.018f : 0)) * s.dSize; if (left > 0 && Rnd() < 0.8f) { left--; p->x = bx + (Rnd() + Rnd() - 1) * 0.9f; p->y = by + (Rnd() + Rnd() - 1) * 0.6f; } else p->x = Rnd() * s.aspect, p->y = Rnd(); p->life = s.dTime * (0.5f + Rnd()); p->a = s.dPower * (0.65f + 0.35f * Rnd()); p->kind = 1; } }
        if (s.wet > 0.003f && s.streaks && s.speed > 0.06f) {
            q2 += dt * s.wet * s.sAmount * s.speed * 170; if (q2 > 12) q2 = 12;
            while (q2 >= 1) { q2--; P *p = Free(1); if (!p) break; const float a = Rnd() * 6.2831853f, r = 0.10f + 0.45f * Rnd(); p->x = cx + cosf(a) * r; p->y = cy + sinf(a) * r; p->r = 0.0016f + 0.0034f * Rnd() * Rnd() * (0.6f + 0.6f * s.size); p->life = 4; p->a = 0.35f + 0.65f * s.sPower; p->kind = 2; p->grip = Rnd(); } }
        Write(s);
    }
    void Clear() { for (auto &p : d) p.on = false; count = 0; }
private:
    struct P { float x, y, r, seed, vx, vy, age, life, a, way, grip; uint8_t kind; bool on; } d[N] = {};
    uint32_t rs = 0x9E3779B9; float q0 = 0, q1 = 0, q2 = 0, burst = 1, bx = 0, by = 0; int left = 0, glass0 = 0;
    float Rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216); }
    static float Cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
    // glass drops 0..459, streaks 460..539, dots 540..599: later ones are drawn over earlier ones
    P *Free(int k) { const int a = k == 0 ? 0 : k == 1 ? 460 : 540, b = k == 0 ? 460 : k == 1 ? 540 : N; for (int i = a; i < b; i++) if (!d[i].on) { d[i] = P{}; d[i].on = true; d[i].seed = Rnd(); d[i].grip = Rnd(); return &d[i]; } return nullptr; }
    void Hit(const SimIn &s) {
        const float x = Rnd() * s.aspect, y = Rnd() * 1.04f - 0.02f, u = Rnd(); const float r = s.size * (0.0098f + s.variety * (-0.0062f + 0.0110f * u + (u > 0.93f ? 0.0130f * Rnd() : 0))), gap = s.space * s.space * 0.16f;
        for (int i = 0; i < 460; i++) { P &o = d[i]; if (!o.on || o.kind) continue; const float dx = o.x - x, dy = o.y - y, t = (o.r + r) * 0.92f; if (dx * dx + dy * dy < t * t) { if (o.r > r) { o.r = fminf(cbrtf(o.r * o.r * o.r + r * r * r), 0.05f); o.age = fminf(o.age, o.life * 0.6f); } return; } if (dx * dx + dy * dy < (t + gap) * (t + gap)) return; }
        if (P *p = Free(0)) { p->x = x; p->y = y; p->r = r; p->life = s.life * (0.5f + Rnd()) * (0.55f + r * 30); p->a = 1; }
    }
    void Move(P &p, int i, float dt, const SimIn &s, float cx, float cy, float W) {
        p.age += dt * (p.kind == 0 && s.wet < 0.003f ? 1 + 9 * s.dry : 1); float ax = p.x - cx, ay = p.y - cy; const float dist = sqrtf(ax * ax + ay * ay), k = 1 / fmaxf(dist, 0.03f); ax *= k; ay *= k;
        if (p.kind == 1) { const float v = W * (0.10f + 0.75f * dist); p.vx += (ax * v - p.vx) * Cl(dt * 5, 0, 1); p.vy += (ay * v - p.vy) * Cl(dt * 5, 0, 1); p.x += p.vx * dt; p.y += p.vy * dt; }
        else if (p.kind == 2) { const float v = (0.35f + 2.6f * dist) * (0.35f + 1.3f * s.speed) * (0.7f + 0.6f * p.grip); p.vx = ax * v; p.vy = ay * v; p.x += p.vx * dt; p.y += p.vy * dt; if (s.speed < 0.04f) p.age += dt * 12; }
        else {
            // The wind takes the big drops first and the small ones when the car is fast; it is stronger away from the middle
            const float take = Cl(p.r * 40 + W * 2.6f - 0.15f - p.grip * 0.75f, 0, 1), wind = W * (0.30f + 1.25f * dist) * (0.55f + Cl(p.r * 45, 0, 1.1f)) * take;
            float tx = ax * wind, ty = ay * wind; const float heavy = p.r * (0.75f + 0.5f * p.grip) - 0.0125f;
            if (heavy > 0 && s.runs > 0) { const float slip = sinf(p.age * (1.7f + p.grip * 2) + p.seed * 40) + 0.55f * sinf(p.age * 4.3f + p.seed * 90), g = s.runs * fminf(heavy * 34, 0.55f) * Cl(slip + 0.25f, 0.02f, 1.3f) * (1 - Cl(W * 2.2f, 0, 1)); ty += g; tx += g * 0.30f * sinf(p.y * 21 + p.seed * 50); }
            tx += s.yaw * s.sway * (0.12f + W * 0.5f) * take;
            const float e = Cl(dt * 6, 0, 1); p.vx += (tx - p.vx) * e; p.vy += (ty - p.vy) * e; p.x += p.vx * dt; p.y += p.vy * dt;
            const float v = sqrtf(p.vx * p.vx + p.vy * p.vy);
            if (v > 0.015f) {
                p.way += v * dt;
                if (p.r > 0.005f && p.way > p.r * 1.7f) { p.way = 0; if (Rnd() < s.trails && glass0 < 400) if (P *t = Free(0)) { t->x = p.x - p.vx / v * p.r * 1.3f + (Rnd() - 0.5f) * p.r * 0.6f; t->y = p.y - p.vy / v * p.r * 1.3f; t->r = p.r * (0.12f + 0.22f * Rnd()); t->life = (0.6f + 1.6f * Rnd()) / (1 + 1.5f * W); t->a = 1; t->grip = 1; p.r *= 0.988f; } }
                for (int j = 0; j < 460; j++) { P &o = d[j]; if (j == i || !o.on || o.kind || o.r > p.r || o.age < 0.12f) continue; const float dx = o.x - p.x, dy = o.y - p.y, t = p.r + o.r * 0.3f; if (dx * dx + dy * dy < t * t) { p.r = fminf(cbrtf(p.r * p.r * p.r + o.r * o.r * o.r), 0.05f); o.on = false; } }
            }
        }
        if (p.age > p.life || p.x < -0.12f || p.x > s.aspect + 0.12f || p.y < -0.12f || p.y > 1.12f) p.on = false;
    }
    void Write(const SimIn &s) {
        memset(out, 0, sizeof out);
        for (int i = 0; i < N; i++) { const P &p = d[i]; if (!p.on) continue; float *o = out + i * 8, r = p.r, a = p.a, st = 1.04f, dx = 0, dy = 1; const float v = sqrtf(p.vx * p.vx + p.vy * p.vy), f = p.age / p.life;
            if (p.kind == 1) { a *= Cl(p.age / 0.07f, 0, 1) * Cl((1 - f) / 0.45f, 0, 1); r *= 0.86f + 0.14f * Cl(p.age / 0.10f, 0, 1); st = 1; if (v > 0.001f) { dx = p.vx / v; dy = p.vy / v; st += fminf(v * 2.4f, 0.9f); } }
            else if (p.kind == 2) { a *= Cl(p.age / 0.10f, 0, 1); if (v > 0) dx = p.vx / v, dy = p.vy / v; st = 3 + 16 * s.sLength * Cl(v, 0.2f, 1.5f); }
            else { r *= Cl(p.age / 0.06f, 0.3f, 1) * (0.25f + 0.75f * Cl((1 - f) / 0.35f, 0, 1)); a *= Cl((1 - f) / 0.12f, 0, 1); if (v > 0.004f) { const float m = Cl(v / 0.03f, 0, 1); dx = p.vx / v * m; dy = p.vy / v * m + (1 - m); const float l = sqrtf(dx * dx + dy * dy); if (l > 0.01f) dx /= l, dy /= l; else dx = 0, dy = 1; st += s.stretch * fminf(v * 3.2f, 2.8f); } }
            o[0] = p.x; o[1] = p.y; o[2] = r; o[3] = p.seed; o[4] = dx; o[5] = dy; o[6] = st; o[7] = Cl(a, 0, 1) + (p.kind == 1 ? 2.f : 0.f); }
    }
};
