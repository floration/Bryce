// CPU side of the sky: the same Rayleigh/Mie model as sky.frag, evaluated for a handful of
// directions each frame to drive scene lighting, ambient, fog and reflections.
#include "game.h"

namespace {
const float Rg = 6360e3f, Ra = 6420e3f;
const v3 betaR{5.8e-6f, 13.5e-6f, 33.1e-6f};
const float betaM = 21e-6f, HR = 7994.0f, HM = 1200.0f;

float sphereFar(v3 ro, v3 rd, float r) {
    float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c;
    return h < 0 ? -1 : -b + std::sqrt(h);
}
float sphereNear(v3 ro, v3 rd, float r) {
    float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c;
    if (h < 0) return -1;
    float t = -b - std::sqrt(h);
    return t > 0 ? t : -1;
}
v3 expv(v3 a) { return {std::exp(a.x), std::exp(a.y), std::exp(a.z)}; }

v3 atmosphere(v3 rd, v3 L, float intensity, float camY) {
    v3 ro{0, Rg + std::max(camY, 0.0f) + 2.0f, 0};
    float tMax = sphereFar(ro, rd, Ra);
    float tg = sphereNear(ro, rd, Rg);
    if (tg > 0) tMax = tg;
    const int N = 16, NL = 6;
    float seg = tMax / N, t = 0, odR = 0, odM = 0;
    v3 sumR{0, 0, 0}, sumM{0, 0, 0};
    for (int i = 0; i < N; i++) {
        v3 p = ro + rd * (t + seg * 0.5f);
        float h = len(p) - Rg;
        float hr = std::exp(-h / HR) * seg, hm = std::exp(-h / HM) * seg;
        odR += hr;
        odM += hm;
        float tL = sphereFar(p, L, Ra), segL = tL / NL, odLR = 0, odLM = 0;
        bool lit = true;
        for (int j = 0; j < NL; j++) {
            v3 q = p + L * (segL * (j + 0.5f));
            float hl = len(q) - Rg;
            if (hl < 0) { lit = false; break; }
            odLR += std::exp(-hl / HR) * segL;
            odLM += std::exp(-hl / HM) * segL;
        }
        if (lit) {
            v3 tau = betaR * (odR + odLR) + v3{1, 1, 1} * (betaM * 1.1f * (odM + odLM));
            v3 att = expv(-tau);
            sumR += att * hr;
            sumM += att * hm;
        }
        t += seg;
    }
    float mu = dot(rd, L), g = 0.76f;
    float pR = 3.0f / (16.0f * PI) * (1 + mu * mu);
    float pM = 3.0f / (8.0f * PI) * ((1 - g * g) * (1 + mu * mu)) / ((2 + g * g) * std::pow(1 + g * g - 2 * g * mu, 1.5f));
    return (sumR * betaR * pR + sumM * (betaM * pM)) * intensity;
}

// Sunlight colour at the ground after the atmosphere.
v3 transmittance(v3 L, float camY) {
    v3 ro{0, Rg + std::max(camY, 0.0f) + 2.0f, 0};
    if (sphereNear(ro, L, Rg) > 0) return {0, 0, 0};
    float tMax = sphereFar(ro, L, Ra);
    const int N = 24;
    float seg = tMax / N, odR = 0, odM = 0;
    for (int i = 0; i < N; i++) {
        v3 p = ro + L * (seg * (i + 0.5f));
        float h = len(p) - Rg;
        odR += std::exp(-h / HR) * seg;
        odM += std::exp(-h / HM) * seg;
    }
    return expv(-(betaR * odR + v3{1, 1, 1} * (betaM * 1.1f * odM)));
}
}  // namespace

static const float SUN_SKY = 22.0f;   // sun intensity used for sky radiance
static const float MOON_SKY = 0.35f;

void computeSky(FrameUBO& U, v3 sunDir, v3 moonDir, float night, float camY) {
    v3 moonTint{0.75f, 0.85f, 1.1f}, airglow{0.0015f, 0.002f, 0.004f};
    auto sky = [&](v3 d) { return atmosphere(d, sunDir, SUN_SKY, camY) + atmosphere(d, moonDir, MOON_SKY, camY) * moonTint + airglow; };
    v3 avg{0, 0, 0};
    for (int i = 0; i < 16; i++) {
        float a = ((i + 0.5f) / 16.0f - 0.5f) * 2 * PI;  // matches atan(z, x) in the shader
        v3 d = norm(v3{std::cos(a), 0.04f, std::sin(a)});
        v3 c = sky(d);
        U.horizon[i] = V4(c, 1);
        avg += c * (1.0f / 16);
    }
    v3 zen = sky(norm(v3{0.05f, 1, 0.02f}));
    U.fogCol = V4(avg, 1);
    U.skyTop = V4(zen, 1);
    // Scene light: sunlight through the air by day, moonlight by night.
    v3 sunT = transmittance(sunDir, camY);
    float sunUp = smoothstepf(-0.04f, 0.06f, sunDir.y);
    v3 sunC = sunT * 1.1f * sunUp;
    v3 moonC = v3{0.035f, 0.047f, 0.085f} * smoothstepf(-0.02f, 0.1f, moonDir.y);
    U.sunCol = V4(sunDir.y > -0.02f ? sunC + moonC * (1 - sunUp) : moonC, 1);
    U.sunDir = V4(sunDir, SUN_SKY);
    U.moon = V4(moonDir, lerpf(0.6f, 1.3f, night));  // w: exposure
    // Light reaching the clouds (~1.4 km up): less air in the way, so sunsets glow orange/pink.
    v3 cs = transmittance(sunDir, 1400.0f) * 3.2f * smoothstepf(-0.08f, 0.02f, sunDir.y);
    v3 cm = v3{0.07f, 0.09f, 0.14f} * smoothstepf(-0.02f, 0.1f, moonDir.y);
    U.cloudSun = V4(sunDir.y > -0.05f ? cs + cm * (1 - smoothstepf(-0.08f, 0.02f, sunDir.y)) : cm, 1);
}
