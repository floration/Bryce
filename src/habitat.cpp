// Habitat farming (v107): every creature can be farmed by building the conditions it lives in.
// A habitat post looks at the ground within 7 blocks of it: open grass, shrubs and saplings, flowers, fresh or salt
// water and how shallow it is, mud and reeds, sand and rock, logs, and fencing around it. Wild creatures of this
// climate (the ones whose home biomes share this place's kind of land) that the built conditions suit arrive now
// and then and settle there, up to what the place can carry. Right clicking the post says what fits and what's missing.
#include "bryce.h"
#include "biomes.h"
#include "build.h"
#include "mob_data.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct HabSurvey { int grass = 0, browse = 0, flowers = 0, water = 0, salt = 0, shallow = 0, marsh = 0, sand = 0, rock = 0, fence = 0, logs = 0, cells = 0; };
struct HabPost { int x, y, z; float t = 0; };
static std::map<int64_t, HabPost> g_habs;
static int64_t hkey(int x, int y, int z) { return blockKey(x, y, z); }

static bool grassy(BlockId b) { return b == B_GRASS || b == B_DRY_GRASS || b == B_MOSS || (b < BLOCK_MAX && strstr(BLOCKS[b].name, "grass") != nullptr && !isCover(b)); }
static bool marshy(BlockId b) { return b == B_MUD || b == B_REEDS || b == B_CLAY || (b < BLOCK_MAX && (strstr(BLOCKS[b].name, "reed") || strstr(BLOCKS[b].name, "peat") || strstr(BLOCKS[b].name, "cattail"))); }

static HabSurvey survey(int px, int py, int pz) {
    HabSurvey S;
    const int R = 7;
    for (int dz = -R; dz <= R; dz++)
        for (int dx = -R; dx <= R; dx++) {
            int x = px + dx, z = pz + dz;
            S.cells++;
            // the ground: the first solid or liquid block from a few above the post down
            int gy = -99999;
            BlockId g = B_AIR;
            for (int y = py + 4; y >= py - 5; y--) {
                BlockId b = W.get(x, y, z);
                if (b == B_AIR || isCover(b) || isPostLike(b) || b == B_HABITAT) continue;
                if (isLeaves(b) || isLog(b)) continue;  // (trees stand on the ground, they aren't it)
                gy = y; g = b;
                break;
            }
            for (int y = py - 1; y <= py + 3; y++) {
                BlockId b = W.get(x, y, z);
                if (isPostLike(b) || isGate(b)) { S.fence++; break; }
            }
            for (int y = py - 1; y <= py + 4; y++) {
                BlockId b = W.get(x, y, z);
                if (isLog(b)) { S.logs++; break; }
            }
            if (gy == -99999) continue;
            if (isWaterLike(g) || isWaterPlant(g)) {
                S.water++;
                if (g == B_SALT_WATER || g == B_BRINE || g == B_BRACKISH_WATER) S.salt++;
                int d = 0;
                while (d < 6 && (isWaterLike(W.get(x, gy - d, z)) || isWaterPlant(W.get(x, gy - d, z)))) d++;
                if (d <= 2) S.shallow++;
                continue;
            }
            BlockId above = W.get(x, gy + 1, z);
            if (grassy(g)) S.grass++;
            if (marshy(g) || marshy(above)) S.marsh++;
            if (g == B_SAND || g == B_GRAVEL || (g < BLOCK_MAX && strstr(BLOCKS[g].name, "sand") && !strstr(BLOCKS[g].name, "stone"))) S.sand++;
            if (isHostRock(g) || g == B_COBBLE || g == B_LOOSE_STONES) S.rock++;
            if (isShrubPlant(above) || isSaplingBlock(above) || isLeaves(above) || isLeaves(W.get(x, gy + 2, z))) S.browse++;
            if (isFlowerPlant(above)) S.flowers++;
        }
    return S;
}

// What a kind needs here, from its body plan and way of life. Returns how many it can carry (0: doesn't fit) and,
// when it doesn't, what's missing in `miss`.
static int fits(int kind, const HabSurvey& S, std::string& miss) {
    const Species& P = SPECIES[kind];
    auto need = [&](bool ok, const char* what) { if (!ok && miss.empty()) miss = what; return ok; };
    bool fenced = S.fence >= 12;
    switch (P.plan) {
    case MP_QUAD: case MP_HOP: case MP_PRIMATE:
        if (P.way == MW_HUNT || P.way == MW_SCAV)
            return need(S.grass >= 20, "open grass") && need(S.logs >= 2 || S.rock >= 8, "a den: logs or rocks") && need(fenced, "a fence round it") ? 1 : 0;
        if (P.way == MW_GRAZE) return need(S.grass >= 25, "more open grass (25 squares)") && need(fenced, "a fence round it (12 posts)") ? std::min(6, S.grass / 20) : 0;
        if (P.way == MW_BROWSE) return need(S.browse >= 6, "shrubs, saplings or low leaves") && need(S.grass >= 10, "some grass") && need(fenced, "a fence round it (12 posts)") ? std::min(6, S.browse / 4) : 0;
        if (P.way == MW_CLIMB || P.plan == MP_PRIMATE) return need(S.browse >= 10 && S.logs >= 2, "trees: logs and leaves") ? std::min(4, S.browse / 8) : 0;
        if (P.way == MW_SWIM) return need(S.water >= 12, "water (12 squares)") && need(S.marsh + S.grass >= 6, "a muddy or grassy bank") ? 2 : 0;
        return need(S.grass + S.browse >= 12, "grass or shrubs") ? std::min(6, (S.grass + S.browse) / 10) : 0;  // (small, burrowing, hopping)
    case MP_BIRD: return need(S.grass >= 10, "grass") && need(S.browse >= 3 || S.logs >= 1, "shrubs or a log to nest by") ? std::min(6, S.grass / 8) : 0;
    case MP_SOAR: return need(S.grass + S.rock >= 30, "a wide open space") && need(S.logs >= 2 || S.rock >= 10, "a high perch") ? 1 : 0;
    case MP_WADER: return need(S.shallow >= 6, "shallow water") && need(S.marsh >= 3, "mud or reeds at the edge") ? std::min(4, S.shallow / 5) : 0;
    case MP_FROG: return need(S.shallow >= 4 && S.salt * 2 < S.water, "shallow fresh water") && need(S.marsh + S.browse >= 3, "plants or reeds at the edge") ? std::min(6, S.shallow / 3) : 0;
    case MP_TURTLE: case MP_CROC: return need(S.water >= 10, "water (10 squares)") && need(S.sand + S.marsh >= 4, "a sandy or muddy bank") ? (P.plan == MP_CROC ? 1 : 3) : 0;
    case MP_FISH: case MP_EEL: case MP_RAY: return need(S.water >= 20, "a pond (20 squares of water)") && need(P.plan != MP_EEL || S.rock >= 2, "rocks for crevices") ? std::min(8, S.water / 10) : 0;
    case MP_CRAB: return need(S.sand >= 5, "sand") && need(S.water >= 5, "water") ? 3 : 0;
    case MP_OCTOPUS: case MP_JELLY: case MP_SEAL: return need(S.water >= 40, "a big pool (40 squares of water)") && need(S.salt * 2 >= S.water, "salt water") ? 2 : 0;
    case MP_SHARK: case MP_DOLPHIN: case MP_WHALE: miss = "the open sea"; return 0;
    case MP_LIZARD: case MP_SNAKE: return need(S.sand + S.rock >= 15, "sun-warmed sand or rock (15 squares)") ? std::min(4, (S.sand + S.rock) / 10) : 0;
    case MP_BUG: case MP_MOTH: return need(S.flowers >= 4 || S.logs >= 3, "flowers, or rotting logs") ? std::min(6, S.flowers / 2 + S.logs) : 0;
    case MP_SLUG: return need(S.marsh >= 4 && S.browse >= 3, "damp ground with plants") ? 3 : 0;
    case MP_BAT: miss = "a dark roofed space (not yet)"; return 0;
    }
    miss = "conditions not known";
    return 0;
}

// Kinds that live in this kind of land (their home biomes share its base biome); surface kinds only.
static void candidates(int px, int pz, std::vector<std::pair<int, float>>& out) {
    out.clear();
    Gen::Fields F = W.gen.fields((float)px, (float)pz);
    int base = biomeBase(F.biome);
    std::map<int, float> w;
    for (const BiomeMob& bm : BIOME_MOBS)
        if (bm.species < SURFACE_SPECIES_N && (bm.biome == F.biome || biomeBase(bm.biome) == base)) w[bm.species] = std::max(w[bm.species], bm.weight);
    for (auto& kv : w) out.push_back(kv);
}

void habitatClear() { g_habs.clear(); }
void habitatPlaced(int x, int y, int z) {  // (after a build placement: register any new post around it)
    for (int dy = -1; dy <= 1; dy++)
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++)
                if (W.get(x + dx, y + dy, z + dz) == B_HABITAT) g_habs.emplace(hkey(x + dx, y + dy, z + dz), HabPost{x + dx, y + dy, z + dz, 0});
}

// Right click a post: what fits here now, and what the likeliest others are missing.
bool habitatUse(int x, int y, int z) {
    if (W.get(x, y, z) != B_HABITAT) return false;
    g_habs.emplace(hkey(x, y, z), HabPost{x, y, z, 0});
    HabSurvey S = survey(x, y, z);
    std::vector<std::pair<int, float>> C;
    candidates(x, z, C);
    std::sort(C.begin(), C.end(), [](auto& a, auto& b) { return a.second > b.second; });
    std::string ok, missing;
    int nOk = 0, nMiss = 0;
    dv3 c = blockCentre(x, y, z);
    for (auto& kv : C) {
        std::string why;
        int cap = fits(kv.first, S, why);
        if (cap > 0) {
            if (nOk < 6) ok += (nOk ? ", " : "") + std::string(SPECIES[kv.first].name) + " (" + std::to_string(mobsHomedNear(c, 12, kv.first)) + "/" + std::to_string(cap) + ")";
            nOk++;
        } else if (nMiss < 3 && why.find("not yet") == std::string::npos && why != "the open sea") {
            missing += (nMiss ? "; " : "") + std::string(SPECIES[kv.first].name) + " needs " + why;
            nMiss++;
        }
    }
    char head[160];
    snprintf(head, sizeof head, "Habitat: %d grass, %d shrubs, %d flowers, %d water (%d shallow), %d mud and reeds, %d sand and rock, %d fence posts.",
             S.grass, S.browse, S.flowers, S.water, S.shallow, S.marsh, S.sand + S.rock, S.fence);
    say(head, false);
    if (nOk) say("Fits: " + ok + (nOk > 6 ? " and " + std::to_string(nOk - 6) + " more" : "") + ". They'll come in time.");
    else say("Nothing from these parts fits here yet.", false);
    if (!missing.empty()) say("Missing: " + missing + ".", false);
    return true;
}

// Every few seconds: each post near you (loaded) may draw a new arrival about every three hours of game time.
void updateHabitats(float dt) {
    static float acc = 0;
    acc += dt;
    if (acc < 3) return;
    float step = acc;
    acc = 0;
    for (auto it = g_habs.begin(); it != g_habs.end();) {
        HabPost& h = it->second;
        if (!W.chunk(fdiv(h.x, CS), fdiv(h.z, CS), false)) { ++it; continue; }
        if (W.get(h.x, h.y, h.z) != B_HABITAT) { it = g_habs.erase(it); continue; }
        dv3 c = blockCentre(h.x, h.y, h.z);
        if (len(PL.pos - c) > 80) { ++it; continue; }
        h.t += step;
        if (h.t < surv::DAY_LEN / 8) { ++it; continue; }
        h.t = 0;
        HabSurvey S = survey(h.x, h.y, h.z);
        std::vector<std::pair<int, float>> C;
        candidates(h.x, h.z, C);
        std::vector<std::pair<int, float>> ok;
        float tot = 0;
        for (auto& kv : C) {
            std::string why;
            int cap = fits(kv.first, S, why);
            if (cap > 0 && mobsHomedNear(c, 12, kv.first) < cap) { ok.push_back(kv); tot += kv.second; }
        }
        if (!ok.empty() && mobsHomedNear(c, 12, -1) < 16) {
            float pick = (float)(rand() % 10000) / 10000.0f * tot;
            int k = ok.back().first;
            for (auto& kv : ok) { if (pick < kv.second) { k = kv.first; break; } pick -= kv.second; }
            // a spot that suits it: water for swimmers, open ground for the rest
            bool swim = mobSwims(k);
            for (int tries = 0; tries < 30; tries++) {
                int x = h.x + rand() % 13 - 6, z = h.z + rand() % 13 - 6;
                int y = W.topSolid(x, z) + 1;
                BlockId at = W.get(x, y, z);
                bool wet = isWaterLike(at);
                if (std::abs(y - h.y) > 5) continue;
                if (swim) {
                    if (!wet) continue;
                    int t = y;
                    while (t < y + 8 && isWaterLike(W.get(x, t + 1, z))) t++;
                    y = (y + t) / 2;
                } else if (wet || W.solid(x, y, z) || W.solid(x, y + 1, z)) continue;
                const Species& P = SPECIES[k];
                int n = (P.way == MW_GRAZE || P.plan == MP_BIRD) && mobsHomedNear(c, 12, k) + 2 <= 6 ? 2 : 1;  // (grazers and birds come in pairs)
                for (int i = 0; i < n; i++) mobSettle(k, dv3{x + 0.5 + i * 0.6, (double)y, z + 0.5}, c);
                if (len(PL.pos - c) < 48) say(std::string(n > 1 ? "A pair of " : "A ") + P.name + (n > 1 ? " have" : " has") + " settled in your habitat.");
                break;
            }
        }
        ++it;
    }
}

void habitatSave(FILE* f) {
    uint32_t n = (uint32_t)g_habs.size();
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_habs) { int32_t p[3] = {kv.second.x, kv.second.y, kv.second.z}; fwrite(p, sizeof p, 1, f); fwrite(&kv.second.t, 4, 1, f); }
}
bool habitatLoad(FILE* f) {
    g_habs.clear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 100000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int32_t p[3]; float t;
        if (fread(p, sizeof p, 1, f) != 1 || fread(&t, 4, 1, f) != 1) return false;
        g_habs[hkey(p[0], p[1], p[2])] = HabPost{p[0], p[1], p[2], t};
    }
    return true;
}
