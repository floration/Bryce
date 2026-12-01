// Fire, burning and TNT.
// Fire lives in open cells. Next to flammable blocks (wood, planks, leaves, smoked wood) or wooden objects it keeps
// going while it eats them; on anything else it dies out after 5-10 s. A block that burns all the way through is
// gone and leaves ash; one that was only scorched when the flames died becomes smoked wood. Lava sets fire to
// flammable things within 2 blocks. Standing in fire or lava sets you (or a monster) alight for 5 s; water puts
// it out. TNT goes off 3 s after it's lit (torch, flint and steel, fire, or another blast).
#include "game.h"
#include <algorithm>
extern float g_rain;

struct FireCell { float life; };
std::unordered_map<int64_t, FireCell> g_fire;            // cell -> fire
static std::unordered_map<int64_t, float> g_scorch;      // flammable block or wooden piece -> burn progress 0..1
static std::unordered_map<int64_t, bool> g_scorchHit;    // touched by flames this tick
struct PrimedTnt { v3 p; float t; };
static std::vector<PrimedTnt> g_tnt;
float g_burnT = 0;                                       // the player is on fire for this many more seconds

static int64_t fkey(int x, int y, int z) { return ((int64_t)(x & 0xfffff) << 40) ^ ((int64_t)(y & 0xfffff) << 20) ^ (int64_t)(z & 0xfffff); }
static void funkey(int64_t k, int& x, int& y, int& z) {
    auto sx = [](int64_t v) { v &= 0xfffff; return (int)(v >= 0x80000 ? v - 0x100000 : v); };
    x = sx(k >> 40); y = sx(k >> 20); z = sx(k);
}
static const int D6[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

static bool woodenShape(int sh) {
    switch (sh) {
    case SH_DOOR: case SH_CHEST: case SH_BED: case SH_TABLE: case SH_LADDER: case SH_FRAME: case SH_CANVAS:
    case SH_FENCE: case SH_SAPLING: case SH_CROP: case SH_CRATE: case SH_WORKBENCH: case SH_STUDY: case SH_POTBENCH: case SH_RACK: return true;
    default: return false;
    }
}
static bool woodenPiece(int i) {
    if (i < 0) return false;
    const Piece& p = pieces[i];
    int sh = PIECES[p.def].shape;
    if (sh == SH_DOOR) return p.def == 6;  // the wood door (stone doors don't burn)
    if (sh == SH_SLAB || sh == SH_STAIRS) return PIECES[p.def].tile == TL_PLANKS;
    return woodenShape(sh);
}
// How many seconds of flames it takes to burn this block through (0 = not flammable).
static float burnTime(uint8_t b) {
    if (b >= B_LEAVES && b <= B_NEEDLES) return 2.5f;
    if (b == B_PLANKS) return 7.0f;
    if (b == B_SMOKED_WOOD) return 9.0f;
    if (isLogBlock(b)) return 12.0f;
    return 0;
}
static bool flammableAround(int x, int y, int z) {
    for (auto& d : D6) {
        int bx = x + d[0], by = y + d[1], bz = z + d[2];
        uint8_t b = blockAt(bx, by, bz);
        if (isFlammableBlock(b)) return true;
        if (woodenPiece(pieceAtCell(bx, by, bz))) return true;
    }
    return woodenPiece(pieceAtCell(x, y, z));
}
bool fireAt(int x, int y, int z) { return g_fire.count(fkey(x, y, z)) != 0; }
size_t g_fireCount() { return g_fire.size(); }
// Light a fire in an open cell (false if it can't burn there: solid, wet, or already burning).
bool ignite(int x, int y, int z) {
    if (solidAt(x, y, z) || liquidAt(x, y, z) > 0 || lavaAt(x, y, z) > 0) return false;
    int64_t k = fkey(x, y, z);
    if (g_fire.count(k)) return false;
    g_fire[k] = FireCell{flammableAround(x, y, z) ? 30.0f : 5.0f + (float)(rng.f() * 5.0f)};
    return true;
}
void primeTnt(int x, int y, int z, float fuse) {
    if (blockAt(x, y, z) == B_TNT) W.setBlock(R, x, y, z, B_AIR);
    g_tnt.push_back({v3{(x + 0.5f) * VOX, y * VOX, (z + 0.5f) * VOX}, fuse});
    playAt(SFX_GLOOP, v3{(x + 0.5f) * VOX, (y + 0.5f) * VOX, (z + 0.5f) * VOX}, 0.6f, 2.0f);
}
// Lava just flowed into this cell: things on fire around it.
void lavaTouches(int x, int y, int z) {
    for (int dy = -1; dy <= 2; dy++)
        for (int dz = -2; dz <= 2; dz++)
            for (int dx = -2; dx <= 2; dx++)
                if (rng.f() < 0.25f && flammableAround(x + dx, y + dy, z + dz)) ignite(x + dx, y + dy, z + dz);
}

static void explode(v3 c) {
    const float Rb = 3.5f;  // blocks
    int cx = vfloor(c.x), cy = vfloor(c.y + 0.5f), cz = vfloor(c.z);
    for (int dy = -4; dy <= 4; dy++)
        for (int dz = -4; dz <= 4; dz++)
            for (int dx = -4; dx <= 4; dx++) {
                float d = std::sqrt((float)(dx * dx + dy * dy + dz * dz));
                if (d > Rb + (rng.f() - 0.5f) * 0.8f) continue;
                int x = cx + dx, y = cy + dy, z = cz + dz;
                v3 at{(x + 0.5f) * VOX, (y + 0.5f) * VOX, (z + 0.5f) * VOX};
                uint8_t b = blockAt(x, y, z);
                if (b == B_TNT) { primeTnt(x, y, z, 0.4f + (float)rng.f() * 0.6f); continue; }
                int pi = pieceAtCell(x, y, z);
                if (pi >= 0) { burnPiece(pi, false); continue; }
                if (b != B_AIR) {
                    W.setBlock(R, x, y, z, B_AIR);
                    int item = blockItem(b);
                    if (item >= 0 && !isLeafBlock(b) && rng.f() < 0.3f) dropItem(at, item, 1);
                }
            }
    burst(c + v3{0, 1, 0}, {1.0f, 0.75f, 0.35f}, 40, 9, 0.25f, 0.9f, false, 2.5f);
    burst(c + v3{0, 1, 0}, {0.35f, 0.33f, 0.31f}, 40, 6, 0.3f, 1.6f, false, 0.0f);
    playAt(SFX_RUMBLE, c, 1.0f, 0.5f);
    playAt(SFX_BREAK, c, 1.0f, 0.4f);
    float pd = len(P.pos + v3{0, 1.5f, 0} - c);
    if (!dead && pd < Rb * VOX * 1.8f) {
        float k = 1.0f - pd / (Rb * VOX * 1.8f);
        hurtPlayer(45.0f * k, norm(P.pos - c + v3{0, 1, 0}) * (1.0f + k));
    }
    shakeAmt = std::max(shakeAmt, std::min(1.0f, 12.0f / std::max(1.0f, pd)));
    for (auto& m : mobs) {
        if (!m.alive) continue;
        float md = len(m.center - c);
        if (md < Rb * VOX * 1.8f) damageMob(m, 60.0f * (1.0f - md / (Rb * VOX * 1.8f)), norm(m.center - c));
    }
}

void updateFire(float dt) {
    // TNT fuses
    for (size_t i = 0; i < g_tnt.size();) {
        g_tnt[i].t -= dt;
        if (g_tnt[i].t <= 0) { v3 c = g_tnt[i].p; g_tnt.erase(g_tnt.begin() + i); explode(c); continue; }
        i++;
    }
    // you, burning
    {
        int x = vfloor(P.pos.x), z = vfloor(P.pos.z);
        int y0 = vfloor(P.pos.y + 0.2f), y1 = vfloor(P.pos.y + PLAYER_MID);
        bool lava = lavaAt(x, y0, z) > 0 || lavaAt(x, y1, z) > 0;
        bool flames = fireAt(x, y0, z) || fireAt(x, y1, z);
        if (!dead && lava) { g_burnT = 5.0f; static float t = 0; t += dt; if (t > 0.25f) { t = 0; hurtPlayer(6.0f, {0, 0, 0}); } }
        else if (flames) g_burnT = 5.0f;
        if (P.inWater || liquidAt(x, y0, z) > 0) g_burnT = 0;  // water puts you out
        if (g_burnT > 0 && !dead) {
            g_burnT -= dt;
            static float t = 0;
            t += dt;
            if (t > 0.5f) { t = 0; hurtPlayer(1.5f, {0, 0, 0}); }
            if (rng.f() < dt * 20) burst(P.pos + v3{(float)rng.f() - 0.5f, 0.5f + (float)rng.f() * 2.5f, (float)rng.f() - 0.5f}, {1.0f, 0.55f, 0.2f}, 1, 1, 0.06f, 0.5f, false, 2.0f);
        }
    }
    // monsters in lava or fire
    for (auto& m : mobs) {
        if (!m.alive || m.bossMinion) continue;
        int x = vfloor(m.pos.x), y = vfloor(m.pos.y + 0.2f), z = vfloor(m.pos.z);
        if ((lavaAt(x, y, z) > 0 || fireAt(x, y, z)) && rng.f() < dt * 4) damageMob(m, 4.0f, {0, 0, 0});
    }
    static float acc = 0;
    acc += dt;
    if (acc < 0.25f) return;
    float step = acc;
    acc = 0;
    // lava lights flammable things within 2 blocks: sample spots around you
    for (int s = 0; s < 40; s++) {
        int x = vfloor(P.pos.x) + rng.irange(-24, 24), y = vfloor(P.pos.y) + rng.irange(-12, 12), z = vfloor(P.pos.z) + rng.irange(-24, 24);
        if (solidAt(x, y, z) || !flammableAround(x, y, z)) continue;
        bool hot = false;
        for (int dy = -2; dy <= 2 && !hot; dy++)
            for (int dz = -2; dz <= 2 && !hot; dz++)
                for (int dx = -2; dx <= 2 && !hot; dx++) hot = lavaAt(x + dx, y + dy, z + dz) > 0;
        if (hot) ignite(x, y, z);
    }
    if (g_fire.empty() && g_scorch.empty()) return;
    g_scorchHit.clear();
    std::vector<int64_t> dead_;
    std::vector<int64_t> keys;
    keys.reserve(g_fire.size());
    for (auto& kv : g_fire) keys.push_back(kv.first);
    for (int64_t k : keys) {
        auto it = g_fire.find(k);
        if (it == g_fire.end()) continue;
        int x, y, z;
        funkey(k, x, y, z);
        if (solidAt(x, y, z) || liquidAt(x, y, z) > 0 || (g_rain > 0.6f && surfaceTop(x, z) <= y && rng.f() < 0.1f)) { g_fire.erase(it); continue; }
        it->second.life -= step;
        bool fed = false;
        // burn the flammable blocks and wooden objects around (and in) this cell
        for (int n = 0; n < 7; n++) {
            int bx = x + (n < 6 ? D6[n][0] : 0), by = y + (n < 6 ? D6[n][1] : 0), bz = z + (n < 6 ? D6[n][2] : 0);
            uint8_t b = n < 6 ? blockAt(bx, by, bz) : (uint8_t)B_AIR;
            int pi = pieceAtCell(bx, by, bz);
            if (b == B_TNT) { primeTnt(bx, by, bz, 3.0f); continue; }
            float bt = burnTime(b);
            bool piece = bt <= 0 && woodenPiece(pi);
            if (bt <= 0 && !piece) continue;
            if (piece) bt = 6.0f;
            fed = true;
            int64_t sk = piece ? (chestKey(pieces[pi]) ^ 0x4000000000000000LL) : fkey(bx, by, bz);
            float& pr = g_scorch[sk];
            g_scorchHit[sk] = true;
            pr += step / bt;
            if (pr < 1.0f) continue;
            g_scorch.erase(sk);
            v3 at{(bx + 0.5f) * VOX, (by + 0.5f) * VOX, (bz + 0.5f) * VOX};
            if (piece) burnPiece(pi, true);
            else {
                W.setBlock(R, bx, by, bz, B_AIR);
                if (!isLeafBlock(b) || rng.f() < 0.3f) dropItem(at, IT_ASH, 1);  // burnt through: ash
                ignite(bx, by, bz);  // the flames move into the gap
            }
            burst(at, {0.3f, 0.28f, 0.26f}, 6, 2, 0.12f, 1.2f, false, 0.0f);
        }
        if (fed) it->second.life = std::max(it->second.life, 3.0f);
        // spread: now and then the flames jump to a nearby spot next to something flammable
        if (fed && rng.f() < step * 0.6f) {
            int nx = x + rng.irange(-1, 1), ny = y + rng.irange(-1, 2), nz = z + rng.irange(-1, 1);
            if (flammableAround(nx, ny, nz)) ignite(nx, ny, nz);
        }
        if (it->second.life <= 0) g_fire.erase(it);
    }
    // anything scorched that no flame touched this tick: the fire left it half-burnt -> smoked wood
    for (auto it = g_scorch.begin(); it != g_scorch.end();) {
        if (g_scorchHit.count(it->first)) { ++it; continue; }
        if (!(it->first & 0x4000000000000000LL) && it->second > 0.2f) {
            int x, y, z;
            funkey(it->first, x, y, z);
            uint8_t b = blockAt(x, y, z);
            if (isLogBlock(b) || b == B_PLANKS) W.setBlock(R, x, y, z, B_SMOKED_WOOD);
            else if (b >= B_LEAVES && b <= B_NEEDLES) W.setBlock(R, x, y, z, B_AIR);
        }
        it = g_scorch.erase(it);
    }
    if (g_fire.size() > 4000) {  // a runaway forest fire: keep the nearest
        for (auto it = g_fire.begin(); it != g_fire.end() && g_fire.size() > 3000;) {
            int x, y, z;
            funkey(it->first, x, y, z);
            if (std::abs(x - vfloor(P.pos.x)) > 40 || std::abs(z - vfloor(P.pos.z)) > 40) it = g_fire.erase(it);
            else ++it;
        }
    }
    static float crackle = 0;
    crackle -= step;
    if (crackle <= 0 && !g_fire.empty()) {
        crackle = 0.6f;
        float best = 1e9f;
        v3 bp{0, 0, 0};
        for (auto& kv : g_fire) {
            int x, y, z;
            funkey(kv.first, x, y, z);
            v3 p{(x + 0.5f) * VOX, (y + 0.3f) * VOX, (z + 0.5f) * VOX};
            float d = len(p - eye);
            if (d < best) { best = d; bp = p; }
        }
        if (best < 40) playAt(SFX_HARVEST_WOOD, bp, 0.3f, 2.2f);
    }
}

// Flames: a few flickering glowing slabs per burning cell; TNT: a blinking block while the fuse runs.
void drawFire(std::vector<v3>& lights) {
    float t = (float)gtime;
    for (auto& kv : g_fire) {
        int x, y, z;
        funkey(kv.first, x, y, z);
        v3 base{(x + 0.5f) * VOX, y * VOX, (z + 0.5f) * VOX};
        if (len(base - eye) > 90) continue;
        float ph = (float)((x * 7 + y * 13 + z * 3) & 15);
        for (int k = 0; k < 4; k++) {
            float a = k * PI / 4 + ph;
            float h = 0.9f + 0.5f * std::sin(t * 9.0f + ph + k * 1.7f);
            v3 col = k & 1 ? v3{1.0f, 0.75f, 0.25f} : v3{1.0f, 0.42f, 0.12f};
            fireQuad(translate(base + v3{std::cos(a) * 0.25f, h * 0.5f, std::sin(a) * 0.25f}) * rotY(a) * scale({0.55f, h * 0.5f, 0.04f}), col);
        }
        if (lights.size() < 12) lights.push_back(base + v3{0, 0.8f, 0});
    }
    for (auto& tn : g_tnt) {
        bool flash = std::fmod(tn.t * 4.0f, 1.0f) < 0.5f;
        tntCube(tn.p + v3{0, VOX * 0.5f, 0}, flash);
    }
}
