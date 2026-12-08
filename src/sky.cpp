// CPU side of the sky: the same Rayleigh/Mie model as sky.frag, evaluated for a handful of
// directions each frame to drive scene lighting, ambient, fog and reflections.
extern float g_bright;  // (app.cpp: brightness setting)
#include "vkr.h"

namespace {
const float Rg = 6360e3f, Ra = 6420e3f;
const v3 betaR0{5.8e-6f, 13.5e-6f, 33.1e-6f};
const float betaM0 = 21e-6f, HR = 7994.0f, HM = 1200.0f;
v3 betaR = betaR0;
float betaM = betaM0, mieG = 0.76f;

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
    float mu = dot(rd, L), g = mieG;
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

// ---------------- sky settings (defaults = q's sky-editor settings, 2026-11-30) ----------------
struct SkySettings {
    float sunIntensity = 22, rayleigh = 0.1f, mie = 2.31f, mieG = 0.69f, exposure = 0.6f, nightExposure = 1.05f;
    float sunDiscSize = 1, sunGlow = 1, steps = 32, forwardG = 0.95f, backG = -0.6f, silverLining = 2, multiScatter = 0,
          ambientSky = 2.55f, groundBounce = 1.35f, powder = 1, cloudSunBoost = 3.55f, curvature = 109;
    float starDensity = 2, starBrightness = 1.53f, starColor = 1, twinkle = 0.14f, bandWidth = 0.16f, bandTilt = 45, bandStars = 3,
          bandGlow = 0.17f, bandMottle = 0.31f, dustLanes = 1, coreBrightness = 3, coreWarmth = 1, nebulaCount = 40, nebulaSize = 0.35f,
          nebulaIntensity = 0.69f, nebulaFilaments = 1, moonSize = 2.18f, moonHalo = 2, airglow = 0.25f, shootingStars = 1;
    // per layer: on, cover, density, altitude, thickness, scale, erosion, warp, softness, stretch, wind, lightAbsorb
    float layer[10][12] = {
        {1, 0.50f, 0.35f, 350, 250, 1.0f, 0.30f, 0.5f, 0.35f, 1, 0.6f, 1.0f},     // 0 stratus
        {1, 0.30f, 0.45f, 650, 250, 1.0f, 0.25f, 0.3f, 0.45f, 1, 0.7f, 1.0f},     // 1 stratocumulus
        {1, 0.55f, 0.55f, 1000, 600, 1.0f, 0.40f, 0.2f, 0.40f, 1, 1.0f, 1.0f},    // 2 cumulus
        {1, 0.60f, 0.50f, 700, 2200, 1.0f, 0.40f, 0.6f, 0.35f, 1, 0.8f, 1.2f},    // 3 nimbostratus
        {1, 0.35f, 0.70f, 1000, 8000, 1.0f, 0.40f, 0.0f, 0.50f, 1, 0.6f, 1.0f},   // 4 cumulonimbus
        {1, 0.25f, 0.35f, 2300, 140, 1.0f, 0.30f, 1.4f, 0.30f, 1, 1.3f, 0.6f},    // 5 altocumulus
        {1, 0.20f, 0.12f, 3000, 350, 1.0f, 0.10f, 0.5f, 0.60f, 1, 1.8f, 0.4f},    // 6 altostratus
        {1, 0.40f, 0.55f, 6200, 150, 1.0f, 0.30f, 0.8f, 0.25f, 1, 2.2f, 0.35f},   // 7 cirrocumulus
        {1, 0.40f, 0.06f, 5600, 300, 1.0f, 0.60f, 1.0f, 0.50f, 1, 2.0f, 0.3f},    // 8 cirrostratus
        {1, 0.66f, 0.28f, 4880, 250, 1.23f, 1.0f, 3.0f, 0.36f, 10, 2.5f, 0.11f},  // 9 cirrus
    };
};
static SkySettings SK;
void skySetSteps(float s) { SK.steps = s; }

// ---------------- weather ----------------
// Multipliers on {cover, density} per cloud type:
//   stratus, stratocumulus, cumulus, nimbostratus, cumulonimbus, altocumulus, altostratus, cirrocumulus, cirrostratus, cirrus
// rain: how hard it comes down (snow where it is cold: weather.cpp); fog: ground fog 0..1; dust: blowing sand 0..1.
struct WeatherState { const char* name; float cover[10]; float dens[10]; float rain; float fog = 0, dust = 0; };
static const WeatherState WEATHER[] = {
    {"Clear", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, 0},
    {"Fair weather", {0, 0, 1.0f, 0, 0, 0, 0, 0, 0, 0.4f}, {1, 1, 0.9f, 1, 1, 1, 1, 1, 1, 0.8f}, 0},
    {"Mackerel sky", {0, 0, 0.3f, 0, 0, 1.3f, 0, 1.2f, 0, 0.5f}, {1, 1, 0.8f, 1, 1, 1.1f, 1, 1, 1, 1}, 0},
    {"High thin cloud", {0, 0, 0, 0, 0, 0, 0, 0, 1.3f, 1.2f}, {1, 1, 1, 1, 1, 1, 1, 1, 1.2f, 1.1f}, 0},
    {"Overcast", {1.6f, 1.0f, 0, 0, 0, 0, 1.8f, 0, 0, 0}, {1.3f, 1.2f, 1, 1, 1, 1, 2.2f, 1, 1, 1}, 0},
    {"Rain", {1.0f, 0, 0, 1.6f, 0, 0, 0.6f, 0, 0, 0}, {1.2f, 1, 1, 1.3f, 1, 1, 1.5f, 1, 1, 1}, 0.7f, 0.15f},
    {"Thunderstorm", {0, 0.6f, 1.2f, 0.3f, 1.6f, 0, 0, 0, 0, 0.3f}, {1, 1, 1.2f, 1, 1.2f, 1, 1, 1, 1, 1}, 0.85f, 0.1f},
    {"Mixed", {0, 1, 1, 0, 0, 1, 1, 0, 0, 1}, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, 0},
    {"Variety", {0, 1, 0.4f, 0, 0, 1, 0, 0.7f, 0, 1}, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, 0},
    // weather by place (weather.cpp weighs these by where the player is)
    {"Fog", {1.8f, 0.4f, 0, 0, 0, 0, 0.8f, 0, 0, 0}, {1.4f, 1, 1, 1, 1, 1, 1.5f, 1, 1, 1}, 0, 1.0f},
    {"Downpour", {1.2f, 0, 0, 2.0f, 0.8f, 0, 0.8f, 0, 0, 0}, {1.3f, 1, 1, 1.5f, 1.1f, 1, 1.6f, 1, 1, 1}, 1.0f, 0.4f},
    {"Sandstorm", {0, 0, 0, 0, 0, 0, 0.6f, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1.2f, 1, 1, 1}, 0, 0, 1.0f},
};
static const int WEATHER_COUNT = sizeof(WEATHER) / sizeof(WEATHER[0]);
enum { WX_STORM = 6, WX_FOG = 9, WX_DOWNPOUR = 10, WX_SAND = 11 };
int weatherCount() { return WEATHER_COUNT; }
int g_weatherForce = -1;  // a forced weather for testing and shots; -1 = natural
const char* g_weatherName = "Mixed";

float g_rain = 0, g_storm = 0, g_overcast = 0, g_fogW = 0, g_dust = 0;
float g_localRain = 0.5f, g_localWind = 0.5f;  // the world's rain and wind layers where the player is (app.cpp sets them)
// The place's leanings (weather.cpp sets them from the land around the player): fog (cloud forests, cool coasts,
// river valleys), the wet season's downpours (the tropics, monsoon country), sand that blows (dry sandy wind-swept
// ground), the season's rain against the year's mean, and how warm it is (thunderstorms are summer things).
float g_wxFoggy = 0, g_wxTropicWet = 0, g_wxSandy = 0, g_wxSeasonRain = 1, g_wxTemp = 0.5f;
// Today's weather for a 5-minute slot: a hash, weighted by the local rainfall (wet country: more overcast, rain
// and storms; dry country: mostly clear and fair), wind (windy country: more storms and broken cloud), and the place
static int pickWeather(long long k) {
    float r = g_localRain, w = g_localWind, wt[WEATHER_COUNT], tot = 0;
    float sr = std::sqrt(std::max(0.1f, g_wxSeasonRain)), warm = smoothstepf(0.25f, 0.5f, g_wxTemp);
    for (int i = 0; i < WEATHER_COUNT; i++) {
        float x = 1;
        if (i == 0 || i == 1) x = lerpf(2.2f, 0.35f, r) / sr;                                      // clear, fair
        if (i == 4 || i == 5) x = lerpf(0.15f, 2.6f, r) * sr;                                      // overcast, rain
        if (i == WX_STORM) x = lerpf(0.05f, 1.6f, r) * lerpf(0.6f, 1.6f, w) * sr * lerpf(0.25f, 1.2f, warm);  // thunderstorm
        if (i == 7 || i == 8) x = lerpf(0.8f, 1.4f, w);                                            // mixed, variety
        if (i == WX_FOG) x = 2.6f * g_wxFoggy;
        if (i == WX_DOWNPOUR) x = 2.4f * g_wxTropicWet;
        if (i == WX_SAND) x = 2.8f * g_wxSandy * lerpf(0.3f, 1.4f, w);
        wt[i] = x; tot += x;
    }
    float u = (hash3((int)k, 17, 5) % 10000) / 10000.0f * tot;
    for (int i = 0; i < WEATHER_COUNT; i++) { if (u < wt[i]) return i; u -= wt[i]; }
    return WEATHER_COUNT - 1;
}
const char* weatherAhead(double t) {  // (v121: the barometer)
    if (g_weatherForce >= 0) return WEATHER[std::min(g_weatherForce, WEATHER_COUNT - 1)].name;
    return WEATHER[pickWeather((long long)std::floor(t / 300.0))].name;
}
static void weatherMults(double t, float cover[10], float dens[10]) {
    const double SEG = 300.0, BLEND = 90.0;  // a new weather every 5 minutes, blended over 1.5 minutes
    int a, b;
    double f;
    if (g_weatherForce >= 0) { a = b = std::min(g_weatherForce, WEATHER_COUNT - 1); f = 1; }
    else {
        long long k = (long long)std::floor(t / SEG);
        a = pickWeather(k - 1);
        b = pickWeather(k);
        f = clampf((float)((t - k * SEG) / BLEND), 0, 1);
    }
    float s = (float)(f * f * (3 - 2 * f));
    // the targets; then eased toward over ~20 s (the picks lean on where the player is: walking into another
    // country changes them, and that shouldn't snap)
    float tc[10], td[10];
    for (int i = 0; i < 10; i++) {
        tc[i] = lerpf(WEATHER[a].cover[i], WEATHER[b].cover[i], s);
        td[i] = lerpf(WEATHER[a].dens[i], WEATHER[b].dens[i], s);
    }
    float tr = lerpf(WEATHER[a].rain, WEATHER[b].rain, s);
    float ts = lerpf(a == WX_STORM ? 1.0f : 0.0f, b == WX_STORM ? 1.0f : 0.0f, s);
    float tf = lerpf(WEATHER[a].fog, WEATHER[b].fog, s), tdu = lerpf(WEATHER[a].dust, WEATHER[b].dust, s);
    static float sc[10], sd[10];
    static double lastT = -1e18;
    float k = (float)clampd((t - lastT) / 20.0, 0.0, 1.0);
    if (g_weatherForce >= 0 || std::fabs(t - lastT) > 60) k = 1;  // (a forced weather, a load or a jump: at once)
    lastT = t;
    for (int i = 0; i < 10; i++) { sc[i] += (tc[i] - sc[i]) * k; sd[i] += (td[i] - sd[i]) * k; cover[i] = sc[i]; dens[i] = sd[i]; }
    g_rain += (tr - g_rain) * k;
    g_storm += (ts - g_storm) * k;
    g_fogW += (tf - g_fogW) * k;
    g_dust += (tdu - g_dust) * k;
    g_weatherName = WEATHER[s > 0.5f ? b : a].name;
}

static const float MOON_SKY = 0.12f;

void computeSky(FrameUBO& U, v3 sunDir, v3 moonDir, float night, float camY, double time) {
    betaR = betaR0 * SK.rayleigh;
    betaM = betaM0 * SK.mie;
    mieG = SK.mieG;
    const float SUN_SKY = SK.sunIntensity;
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
    v3 sunT = transmittance(sunDir, camY);
    float sunUp = smoothstepf(-0.04f, 0.06f, sunDir.y);
    v3 sunC = sunT * 1.1f * sunUp;
    v3 moonC = v3{0.035f, 0.047f, 0.085f} * smoothstepf(-0.02f, 0.1f, moonDir.y);
    U.sunCol = V4(sunDir.y > -0.02f ? sunC + moonC * (1 - sunUp) : moonC, 1);
    U.sunDir = V4(sunDir, SUN_SKY);
    {   // Heavy cloud dims and greys the sky light (weather from the previous frame is fine).
        float k = 1.0f - 0.55f * g_overcast;
        for (auto& h : U.horizon) { float l = (h.x + h.y + h.z) / 3; h = {lerpf(h.x, l, g_overcast * 0.6f) * k, lerpf(h.y, l, g_overcast * 0.6f) * k, lerpf(h.z, l, g_overcast * 0.6f) * k, 1}; }
        U.fogCol = {U.fogCol.x * k, U.fogCol.y * k, U.fogCol.z * k, 1};
        U.skyTop = {U.skyTop.x * k, U.skyTop.y * k, U.skyTop.z * k, 1};
        float ks = 1.0f - 0.7f * g_overcast;
        U.sunCol = {U.sunCol.x * ks, U.sunCol.y * ks, U.sunCol.z * ks, 1};
    }
    U.moon = V4(moonDir, lerpf(SK.exposure, SK.nightExposure, night) * g_bright);  // w: exposure
    v3 cs = transmittance(sunDir, 1400.0f) * SK.cloudSunBoost * smoothstepf(-0.08f, 0.02f, sunDir.y);
    v3 cm = v3{0.07f, 0.09f, 0.14f} * smoothstepf(-0.02f, 0.1f, moonDir.y);
    U.cloudSun = V4(sunDir.y > -0.05f ? cs + cm * (1 - smoothstepf(-0.08f, 0.02f, sunDir.y)) : cm, 1);
    // Clouds, with today's weather applied.
    float wc[10], wd[10];
    weatherMults(time, wc, wd);
    g_overcast = clampf(SK.layer[0][1] * wc[0] + SK.layer[3][1] * wc[3] * 1.2f + SK.layer[6][1] * wc[6] * 0.3f, 0, 1);
    for (int i = 0; i < 10; i++) {
        const float* L = SK.layer[i];
        float cover = L[0] > 0.5f ? clampf(L[1] * wc[i], 0, 1) : 0.0f;
        U.cloudA[i] = {cover, L[2] * wd[i], L[3], L[4]};
        U.cloudB[i] = {L[5], L[6], L[7], L[8]};
        U.cloudC[i] = {L[9], L[10], L[11], (float)i};
    }
    U.skyP[0] = {SK.rayleigh, SK.mie, SK.mieG, SK.nightExposure};
    U.skyP[1] = {SK.sunDiscSize, SK.sunGlow, SK.steps, SK.forwardG};
    U.skyP[2] = {SK.backG, SK.silverLining, SK.multiScatter, SK.ambientSky};
    U.skyP[3] = {SK.groundBounce, SK.powder, SK.cloudSunBoost, SK.curvature};
    U.skyP[4] = {SK.starDensity, SK.starBrightness, SK.starColor, SK.twinkle};
    U.skyP[5] = {SK.bandWidth, SK.bandTilt, SK.bandStars, SK.bandGlow};
    U.skyP[6] = {SK.bandMottle, SK.dustLanes, SK.coreBrightness, SK.coreWarmth};
    U.skyP[7] = {SK.nebulaCount, SK.nebulaSize, SK.nebulaIntensity, SK.nebulaFilaments};
    U.skyP[8] = {SK.moonSize, SK.moonHalo, SK.airglow, SK.shootingStars};
}
