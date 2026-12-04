// Builder 5's world side (content.h world hooks): electricity and every right-click effect of chunk B5 (content_b5.cpp).
//
// ELECTRICITY. Every placed power block is remembered (saved). Twice a second the blocks in loaded chunks are joined into
// networks: blocks that touch (any of the 26 cells around) are joined, and poles, pylons, transformers and masts also
// link to each other across the air within the shorter of their two reaches. A closed power switch joins like cable; an
// open one joins nothing. On each network:
//   supply  = what its generators make now (a dynamo or alternator only while a shaft, wheel, windmill, engine or a
//             burning turbine/genset touches it; water, salt water, hot rock or lava beside the hydro, tidal and
//             geothermal kinds; open sky for wind; daylight under the sky for solar; a fuelled genset while it burns;
//             a reactor or fuel cell while its fuel works)
//   demand  = what its lamps and machines draw (dusk lights only at night)
// If supply covers demand everything runs and the surplus charges its batteries; if not, the batteries make up the rest
// as far as their rate and charge allow; if that is still short, everything on it goes dark, unless a grid controller
// is on it, which feeds the smallest loads first. Powered lamps swap to their lit block (it emits light); powered
// PROCESS stations work (their need), powered MAKE stations open, and the users' right-click effects run.
#include "bryce.h"
#include "content.h"
#include "content_b5.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

// ---------------- the device table by block ----------------
static const B5Dev* s_devAt[CBLOCK_END - CBLOCK0];
static void devInit() {
    static bool done = false;
    if (done) return;
    done = true;
    for (auto& d : B5_DEVS) {
        if (isContentBlock(d.block)) s_devAt[d.block - CBLOCK0] = &d;
        if (isContentBlock(d.alt)) s_devAt[d.alt - CBLOCK0] = &d;
    }
}
static const B5Dev* devOf(BlockId b) { devInit(); return isContentBlock(b) ? s_devAt[b - CBLOCK0] : nullptr; }
static bool isGen(const B5Dev* d) { return d->kind == D_GEN || d->kind == D_FGEN || d->kind == D_PGEN; }
static bool isUser(const B5Dev* d) {
    if (d->flags & F_SELF) return false;
    return d->kind == D_LAMP || d->kind == D_USE || d->kind == D_RIDE || d->kind == D_CONVEYOR || d->kind == D_TELEPAD ||
           d->kind == D_BORER || d->kind == D_PUMP;
}

// ---------------- state ----------------
static std::unordered_map<int64_t, uint16_t> s_devs;    // placed power blocks: key -> base block (saved)
static std::unordered_map<int64_t, float> s_charge;     // batteries (saved)
static std::unordered_map<int64_t, uint8_t> s_dir;      // conveyors: 0 +x, 1 -x, 2 +z, 3 -z (saved)
static bool s_victory = false;                          // the seed ship flew (saved)
static double s_launchT = 0;                            // when (g_time)
static int s_jet = 0;                                   // jetpack bursts since the last kerosene
struct Net { float supply = 0, demand = 0, stored = 0, cap = 0, used = 0; int gens = 0, users = 0, bats = 0; bool smart = false; };
static std::vector<Net> s_nets;
static std::unordered_map<int64_t, int> s_netOf;        // loaded device -> its network
static std::unordered_map<int64_t, float> s_out;        // generators: power made now
static std::unordered_set<int64_t> s_on;                // users powered now
static std::unordered_map<int64_t, const char*> s_note; // borers, pumps: what they are doing

static bool powered(int64_t k) { return s_on.count(k) != 0; }
static const char* dirName(double dx, double dz) {
    static const char* N[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
    double a = std::atan2(dx, -dz);  // 0 north (-z), east +x
    int i = ((int)std::lround(a / (PI / 4)) % 8 + 8) % 8;
    return N[i];
}
static std::string whereText(int x, int y, int z) {
    double dx = x + 0.5 - PL.pos.x, dy = y - PL.pos.y, dz = z + 0.5 - PL.pos.z;
    int d = (int)std::lround(std::sqrt(dx * dx + dz * dz));
    char s[96];
    if (d < 2) snprintf(s, sizeof s, "%d blocks %s", (int)std::lround(std::fabs(dy)), dy > 0 ? "up" : "down");
    else snprintf(s, sizeof s, "%d blocks %s%s", d, dirName(dx, dz), std::fabs(dy) > 8 ? (dy > 0 ? ", above" : ", below") : "");
    return s;
}
static bool loadedAt(int64_t k, int& x, int& y, int& z) {
    unpackKey(k, x, y, z);
    return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr;
}
static bool skyOver(int x, int y, int z) { return W.skyTop(x, z) <= y; }
static bool isDay() { return g_tod > 0.26f && g_tod < 0.74f; }
static bool beside(int x, int y, int z, bool (*f)(BlockId), int r = 1) {
    for (int dy = -r; dy <= r; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++)
                if ((dx || dy || dz) && f(W.get(x + dx, y + dy, z + dz))) return true;
    return false;
}
static bool isSalty(BlockId b) { return b == B_SALT_WATER || b == B_BRINE || b == B_BRACKISH_WATER; }
static bool isHot(BlockId b) { return isLava(b) || b == B_HOT_ROCK || b == B_HOT_WATER; }

// Mechanical drives a dynamo or alternator can be turned by: the mechanical power chunk's blocks (tree ids, resolved
// when merged) and our own burning turbines and gensets.
static bool isMechBlock(BlockId b) {
    static std::vector<int> mech;
    static bool done = false;
    if (!done) {
        done = true;
        for (const char* t : {"shafts", "wheel", "windmill", "engine", "shaftsb", "gears2", "watermill", "bigwheel"}) {
            int it = contentResolve(CRef(t));
            if (it >= 0 && validItem(it)) { BlockId pb = itemBlock(it); if (pb != B_AIR) mech.push_back(pb); }
        }
    }
    for (int m : mech) if (b == m) return true;
    return false;
}
static bool mechBeside(int x, int y, int z) {
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
    for (auto& o : D) {
        int nx = x + o[0], ny = y + o[1], nz = z + o[2];
        BlockId b = W.get(nx, ny, nz);
        if (isMechBlock(b)) return true;
        const B5Dev* d = devOf(b);
        if (d && d->kind == D_FGEN) {
            auto it = g_cproc.find(blockKey(nx, ny, nz));
            if (it != g_cproc.end() && it->second.burn > 0) return true;
        }
    }
    return false;
}
static float genOut(const B5Dev* d, int64_t k, int x, int y, int z) {
    switch (d->kind) {
    case D_FGEN: { auto it = g_cproc.find(k); return it != g_cproc.end() && it->second.burn > 0 ? d->amount : 0; }
    case D_PGEN: return g_cproc.count(k) && contentStatus(k) == nullptr ? d->amount : 0;  // (its fuel is being worked)
    default: break;
    }
    switch (d->gen) {
    case G_ALWAYS: return d->amount;
    case G_MECH: return mechBeside(x, y, z) ? d->amount : 0;
    case G_WATER: return beside(x, y, z, isWaterLike) ? d->amount : 0;
    case G_SALT: return beside(x, y, z, isSalty) ? d->amount : 0;
    case G_WATERSKY: return beside(x, y, z, isWaterLike) || skyOver(x, y + 1, z) ? d->amount : 0;
    case G_WIND: {
        if (!skyOver(x, y + 1, z)) return 0;
        float rise = (float)y - W.gen.height((float)x + 0.5f, (float)z + 0.5f);
        return d->amount * std::max(0.5f, std::min(1.6f, 0.7f + rise / 30.0f + 0.3f * g_rain));
    }
    case G_SUN: return isDay() && skyOver(x, y + 1, z) ? d->amount * (1.0f - 0.6f * g_rain) : 0;
    case G_HOT: return beside(x, y, z, isHot) ? d->amount : 0;
    case G_ORBIT: return g_gpsLaunched && skyOver(x, y + 1, z) ? d->amount : 0;
    default: return 0;
    }
}
static float userDraw(const B5Dev* d) {
    if (!isUser(d)) return 0;
    if ((d->flags & F_NIGHT) && isDay()) return 0;
    return d->amount;
}

// ---------------- the networks ----------------
struct Node { int64_t k; int x, y, z; BlockId b; const B5Dev* d; };
static std::vector<Node> s_nodes;
static int findRoot(std::vector<int>& p, int i) { while (p[i] != i) i = p[i] = p[p[i]]; return i; }
static void rebuild(float dt) {
    s_nodes.clear();
    std::unordered_map<int64_t, int> at;
    for (auto it = s_devs.begin(); it != s_devs.end();) {
        int x, y, z;
        if (!loadedAt(it->first, x, y, z)) { ++it; continue; }
        BlockId b = W.get(x, y, z);
        const B5Dev* d = devOf(b);
        if (!d) { s_charge.erase(it->first); s_dir.erase(it->first); it = s_devs.erase(it); continue; }  // (gone)
        at[it->first] = (int)s_nodes.size();
        s_nodes.push_back(Node{it->first, x, y, z, b, d});
        ++it;
    }
    int n = (int)s_nodes.size();
    std::vector<int> p(n);
    for (int i = 0; i < n; i++) p[i] = i;
    auto open = [](const Node& a) { return a.d->kind == D_SWITCH && a.b != a.d->alt; };
    std::vector<int> poles;
    for (int i = 0; i < n; i++) {
        const Node& a = s_nodes[i];
        if (open(a)) continue;
        if (a.d->kind == D_POLE) poles.push_back(i);
        for (int dy = -1; dy <= 1; dy++)
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++) {
                    if (!dx && !dy && !dz) continue;
                    auto f = at.find(blockKey(a.x + dx, a.y + dy, a.z + dz));
                    if (f == at.end() || open(s_nodes[f->second])) continue;
                    p[findRoot(p, i)] = findRoot(p, f->second);
                }
    }
    for (size_t i = 0; i < poles.size(); i++)
        for (size_t j = i + 1; j < poles.size(); j++) {
            const Node &a = s_nodes[poles[i]], &b = s_nodes[poles[j]];
            int r = std::min(a.d->reach, b.d->reach);
            long long dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
            if (dx * dx + dy * dy + dz * dz <= (long long)r * r) p[findRoot(p, poles[i])] = findRoot(p, poles[j]);
        }
    // tally
    std::unordered_map<int, int> netIx;
    s_nets.clear(); s_netOf.clear(); s_out.clear();
    for (int i = 0; i < n; i++) {
        int r = findRoot(p, i);
        auto f = netIx.find(r);
        int ni = f != netIx.end() ? f->second : (netIx[r] = (int)s_nets.size(), s_nets.push_back(Net{}), (int)s_nets.size() - 1);
        const Node& a = s_nodes[i];
        s_netOf[a.k] = ni;
        Net& N = s_nets[ni];
        if (isGen(a.d)) { float o = genOut(a.d, a.k, a.x, a.y, a.z); s_out[a.k] = o; N.supply += o; N.gens++; }
        if (a.d->kind == D_BAT) { N.stored += s_charge[a.k]; N.cap += a.d->cap; N.bats++; }
        if (isUser(a.d)) { N.demand += userDraw(a.d); N.users++; }
        if (a.d->flags & F_SMART) N.smart = true;
    }
    // balance each network
    std::vector<int> order(n);
    for (int i = 0; i < n; i++) order[i] = i;
    std::sort(order.begin(), order.end(), [](int a, int b) { return s_nodes[a].d->amount < s_nodes[b].d->amount; });
    std::vector<float> budget(s_nets.size());
    std::vector<uint8_t> full(s_nets.size());
    for (size_t ni = 0; ni < s_nets.size(); ni++) {
        Net& N = s_nets[ni];
        float give = 0;  // what the batteries can give now
        for (auto& a : s_nodes) if (a.d->kind == D_BAT && s_netOf[a.k] == (int)ni) give += std::min(a.d->amount, s_charge[a.k] / std::max(dt, 0.1f));
        full[ni] = N.supply + give >= N.demand - 1e-4f;
        budget[ni] = N.supply + give;
        // batteries: charge from the surplus, or give what is short
        float delta = (N.supply - (full[ni] ? N.demand : 0)) * dt;  // >0 charge, <0 drain
        if (!full[ni] && N.smart) delta = 0;  // (worked out below)
        for (auto& a : s_nodes) {
            if (a.d->kind != D_BAT || s_netOf[a.k] != (int)ni || std::fabs(delta) < 1e-6f) continue;
            float& c = s_charge[a.k];
            float step = a.d->amount * dt;
            if (delta > 0) { float m = std::min({delta, step, a.d->cap - c}); c += m; delta -= m; }
            else { float m = std::min({-delta, step, c}); c -= m; delta += m; }
        }
    }
    s_on.clear();
    for (int i : order) {
        const Node& a = s_nodes[i];
        if (!isUser(a.d)) continue;
        int ni = s_netOf[a.k];
        float w = userDraw(a.d);
        if (full[ni]) { if (w > 0) s_on.insert(a.k); else if (!((a.d->flags & F_NIGHT) && isDay())) s_on.insert(a.k); continue; }
        if (s_nets[ni].smart && w <= budget[ni] && budget[ni] > 0) { budget[ni] -= w; s_nets[ni].used += w; s_on.insert(a.k); }
    }
    for (auto& N : s_nets) N.used = std::min(N.demand, N.used);
    // smart grids: drain the batteries for what they fed beyond the supply
    for (size_t ni = 0; ni < s_nets.size(); ni++) {
        if (full[ni] || !s_nets[ni].smart) continue;
        float need = std::max(0.0f, s_nets[ni].used - s_nets[ni].supply) * dt;
        for (auto& a : s_nodes) {
            if (need <= 0) break;
            if (a.d->kind != D_BAT || s_netOf[a.k] != (int)ni) continue;
            float& c = s_charge[a.k];
            float m = std::min({need, a.d->amount * dt, c});
            c -= m; need -= m;
        }
    }
    // lamps: lit or dark
    for (auto& a : s_nodes) {
        if (a.d->kind != D_LAMP || a.d->alt < 0) continue;
        bool want = (a.d->flags & F_SELF) ? !isDay() : powered(a.k);
        if ((a.d->flags & F_NIGHT) && isDay()) want = false;
        BlockId to = (BlockId)(want ? a.d->alt : a.d->block);
        if (a.b != to) W.set(a.x, a.y, a.z, to);
    }
}
static std::string netText(int64_t k) {
    auto f = s_netOf.find(k);
    if (f == s_netOf.end()) return "not on a network yet";
    const Net& N = s_nets[f->second];
    char s[200];
    snprintf(s, sizeof s, "network: %.0f made, %.0f wanted%s%s", N.supply, N.demand,
             N.supply + 1e-4f >= N.demand ? "" : (N.smart ? " (short: the grid controller feeds the small loads first)" : " (short: it is dark)"),
             N.bats ? "" : "");
    std::string t = s;
    if (N.bats) { snprintf(s, sizeof s, ", %d batter%s holding %.0f of %.0f", N.bats, N.bats == 1 ? "y" : "ies", N.stored, N.cap); t += s; }
    return t;
}

// ---------------- moving the player ----------------
static void goTo(int x, int y, int z) {
    W.chunk(fdiv(x, CS), fdiv(z, CS), true);
    PL.pos = dv3{x + 0.5, (double)y + 1.0, z + 0.5};
    PL.vel = v3{0, 0, 0};
    PL.fallFrom = (float)PL.pos.y;
}
static bool needPower(const B5Dev* d, int64_t k, const char* name) {
    if (!isUser(d) || powered(k)) return true;
    say(std::string("The ") + name + " has no power: wire it to a generator (or there is not enough on its network).", false);
    return false;
}
static void ride(const B5Dev* d, int x, int y, int z, const char* name) {
    int64_t self = blockKey(x, y, z);
    if (d->flags & F_COLUMN) {  // straight up or down: the way you look
        int dir = g_fwd.y >= 0 ? 1 : -1;
        for (int pass = 0; pass < 2; pass++, dir = -dir)
            for (int dy = 1; dy <= d->reach; dy++) {
                int yy = y + dir * dy;
                if (yy <= YFLOOR || yy >= YMAX) break;
                BlockId b = W.get(x, yy, z);
                if (devOf(b) == d) { goTo(x, yy, z); say(std::string("The ") + name + (dir > 0 ? " carries you up " : " takes you down ") + std::to_string(dy) + " blocks."); return; }
            }
        say(std::string("No other ") + name + " straight above or below within " + std::to_string(d->reach) + " blocks.", false);
        return;
    }
    // to the station you face, among those in range
    int64_t best = -1;
    float bestScore = -1e9f;
    for (auto& kv : s_devs) {
        if (kv.first == self || devOf((BlockId)kv.second) != d) continue;
        int bx, by, bz;
        unpackKey(kv.first, bx, by, bz);
        double dx = bx - x, dz = bz - z, dist = std::sqrt(dx * dx + dz * dz + (double)(by - y) * (by - y));
        if (dist > d->reach || dist < 1) continue;
        float face = (float)((dx * g_fwd.x + dz * g_fwd.z) / std::max(1.0, std::sqrt(dx * dx + dz * dz)));
        float score = face * 1000.0f - (float)dist * 0.01f;
        if (score > bestScore) { bestScore = score; best = kv.first; }
    }
    if (best < 0) { say(std::string("No other ") + name + " within " + std::to_string(d->reach) + " blocks.", false); return; }
    int bx, by, bz;
    unpackKey(best, bx, by, bz);
    std::string w = whereText(bx, by, bz);
    goTo(bx, by, bz);
    say(std::string("You ride the ") + name + ": " + w + ".");
}
static void teleport(const B5Dev* d, int x, int y, int z) {
    if ((d->flags & F_LINK) && !s_victory) { say("The interstellar link waits for the seed ship to land on the other world.", false); return; }
    std::vector<int64_t> pads;
    for (auto& kv : s_devs) { const B5Dev* e = devOf((BlockId)kv.second); if (e && e->kind == D_TELEPAD) pads.push_back(kv.first); }
    std::sort(pads.begin(), pads.end());
    int64_t self = blockKey(x, y, z);
    if (pads.size() < 2) { say("There is no other teleporter pad to step to: build a second one.", false); return; }
    size_t i = std::find(pads.begin(), pads.end(), self) - pads.begin();
    int64_t to = pads[(i + 1) % pads.size()];
    int bx, by, bz;
    unpackKey(to, bx, by, bz);
    std::string w = whereText(bx, by, bz);
    goTo(bx, by, bz);
    sndPlay(SND_THUNDER_NEAR, 0.3f, 2.0f);
    notice("You step through the pad.");
    say("The pad hums and you are elsewhere: " + w + " from where you stood.");
}

// ---------------- effects ----------------
static void pullDrops(dv3 to, float r) {
    int n = 0;
    for (auto& d : g_drops) {
        dv3 v = d.p - to;
        if (v.x * v.x + v.y * v.y + v.z * v.z > (double)r * r) continue;
        d.p = to;
        n++;
    }
    say(n ? "It pulls in " + std::to_string(n) + " lying thing" + (n == 1 ? "" : "s") + "." : std::string("Nothing loose lies near."), n > 0);
}
static void commList(int64_t self) {
    std::string s;
    int n = 0;
    for (auto& kv : s_devs) {
        if (kv.first == self) continue;
        const B5Dev* d = devOf((BlockId)kv.second);
        if (!d || !d->fx || strcmp(d->fx, "comm") != 0) continue;
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        bool on = !s_netOf.count(kv.first) || powered(kv.first);  // (in an unloaded chunk: assumed working)
        if (!on) continue;
        if (n < 4) s += std::string(n ? "; " : "") + BLOCKS[kv.second].name + " " + whereText(x, y, z);
        n++;
    }
    if (!n) say("No answer: there is no other powered telegraph, telephone or radio.", false);
    else say(std::to_string(n) + " station" + (n == 1 ? "" : "s") + " answer: " + s + (n > 4 ? " ..." : "") + ".");
}
static void locate() {
    std::string s;
    if (g_hasBed) s += "bed " + whereText(g_bedPos[0], g_bedPos[1], g_bedPos[2]);
    if (g_hasDeathPos) s += std::string(s.empty() ? "" : "; ") + "where you died " + whereText((int)std::floor(g_deathPos.x), (int)std::floor(g_deathPos.y), (int)std::floor(g_deathPos.z));
    int n = 0;
    for (auto& kv : s_devs) {
        const B5Dev* d = devOf((BlockId)kv.second);
        if (!d || (d->kind != D_TELEPAD && strcmp(d->tree, "outpost") != 0) || n >= 4) continue;
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        s += std::string(s.empty() ? "" : "; ") + BLOCKS[kv.second].name + " " + whereText(x, y, z);
        n++;
    }
    say(s.empty() ? std::string("Nothing to point to yet: no bed, pads or outposts.") : s + ".", !s.empty());
}
static void scan(int r) {
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
    int best = -1, bx = 0, by = 0, bz = 0;
    long long bd = 1LL << 40;
    for (int dy = -r; dy <= r; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) {
                BlockId b = W.get(px + dx, py + dy, pz + dz);
                if (!isDeposit(b)) continue;
                long long d2 = (long long)dx * dx + (long long)dy * dy + (long long)dz * dz;
                if (d2 < bd) { bd = d2; best = b; bx = px + dx; by = py + dy; bz = pz + dz; }
            }
    if (best < 0) say("Nothing but plain rock within " + std::to_string(r) + " blocks.", false);
    else say(std::string(BLOCKS[best].name) + ": " + whereText(bx, by, bz) + ".");
}
static void blast(int r) {
    dv3 p = g_eye;
    int hx = 0, hy = 0, hz = 0;
    bool hit = false;
    for (float t = 0; t < 8 && !hit; t += 0.1f) {
        dv3 q = p + dv3{g_fwd.x * t, g_fwd.y * t, g_fwd.z * t};
        hx = (int)std::floor(q.x); hy = (int)std::floor(q.y); hz = (int)std::floor(q.z);
        BlockId b = W.get(hx, hy, hz);
        if (b != B_AIR && !isLiquid(b)) hit = true;
    }
    if (!hit) { say("Aim it at rock within 8 blocks.", false); return; }
    takeHeld(1);
    int n = 0;
    for (int dy = -r; dy <= r; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) {
                if (dx * dx + dy * dy + dz * dz > r * r) continue;
                int x = hx + dx, y = hy + dy, z = hz + dz;
                if (y <= YFLOOR + 2) continue;
                BlockId b = W.get(x, y, z);
                if (b == B_AIR || isLiquid(b) || isStation(b) || isContentBlock(b) || isPart(b)) continue;
                if (!(isHostRock(b) || isDeposit(b) || b == B_COBBLE || b == B_DIRT || b == B_GRAVEL || b == B_SAND || b == B_CLAY)) continue;
                if (BLOCKS[b].drop >= 0) giveOrDrop(BLOCKS[b].drop, std::max(1, (int)BLOCKS[b].dropN), blockCentre(x, y, z));
                W.set(x, y, z, B_AIR);
                n++;
            }
    sndAt(SND_THUNDER_NEAR, blockCentre(hx, hy, hz), 1.0f, 1.5f);
    notice("BOOM");
    say("The blast breaks " + std::to_string(n) + " blocks of rock.");
}
static void weatherReport() {
    const char* now = g_rain > 0.6f ? "heavy rain" : g_rain > 0.25f ? "rain" : g_rain > 0.05f ? "a few drops" : "dry";
    char s[160];
    snprintf(s, sizeof s, "Up high: %s now (%d%%), the wind %s. %s", now, (int)(g_rain * 100), g_rain > 0.4f ? "strong" : "light",
             g_rain > 0.4f ? "Storm clouds stack to the west." : "No storms building nearby.");
    say(s);
}
static void sortChests(int x, int y, int z) {
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
    int n = 0;
    for (auto& o : D) {
        auto it = g_store.find(blockKey(x + o[0], y + o[1], z + o[2]));
        if (it == g_store.end() || it->second.empty()) continue;
        std::vector<Slot> all;
        for (auto& s : it->second) if (s.item >= 0) all.push_back(s);
        std::sort(all.begin(), all.end(), [](const Slot& a, const Slot& b) { return a.item != b.item ? a.item < b.item : a.wear < b.wear; });
        std::vector<Slot> v(it->second.size());
        for (auto& s : all) addSlot(v.data(), (int)v.size(), s);
        it->second = v;
        n++;
    }
    say(n ? "Sorted and merged " + std::to_string(n) + " chest" + (n == 1 ? "" : "s") + "." : std::string("No chest touches it."), n > 0);
}
static void findItem(int r) {
    int want = heldItem();
    if (want < 0) { g_surv.rest = std::min(100.0f, g_surv.rest + 8); say("You play a game a while and feel rested."); return; }
    struct F { int64_t k; int n; double d; };
    std::vector<F> f;
    for (auto& kv : g_store) {
        int n = 0;
        for (auto& s : kv.second) if (s.item == want) n += s.count;
        if (!n) continue;
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        double dx = x - PL.pos.x, dz = z - PL.pos.z, d = std::sqrt(dx * dx + dz * dz);
        if (d <= r) f.push_back({kv.first, n, d});
    }
    std::sort(f.begin(), f.end(), [](const F& a, const F& b) { return a.d < b.d; });
    if (f.empty()) { say(std::string("No chest within ") + std::to_string(r) + " blocks holds " + itemName(want) + ".", false); return; }
    std::string s = itemName(want);
    s += ": ";
    for (size_t i = 0; i < f.size() && i < 4; i++) {
        int x, y, z;
        unpackKey(f[i].k, x, y, z);
        s += (i ? "; " : "") + std::to_string(f[i].n) + " " + whereText(x, y, z);
    }
    say(s + (f.size() > 4 ? " ..." : "") + ".");
}
static void stars() {
    if (s_victory) {
        int days = (int)((g_time - s_launchT) / surv::DAY_LEN);
        say("The seed ship's beacon answers from another star: " + std::to_string(days) + " day" + (days == 1 ? "" : "s") + " since the launch. The seed is building.");
    } else if (isDay()) say("Too bright to see the stars: come back at night.", false);
    else say("You chart the stars: a quiet yellow sun with rocky worlds, a good destination for a seed ship.");
}
static void clockText() {
    int mins = (int)(g_tod * 24 * 60);
    int day = (int)(g_time / surv::DAY_LEN) + 1;
    char s[96];
    snprintf(s, sizeof s, "Day %d, %d:%02d exactly.", day, mins / 60, mins % 60);
    say(s);
}
static void seasonText() {
    float yt = W.gen.yearAt(g_time);
    auto se = W.gen.seasonAt((float)PL.pos.x, (float)PL.pos.z, (float)PL.pos.y, yt);
    int mins = (int)(g_tod * 24 * 60);
    char s[120];
    snprintf(s, sizeof s, "It is %s, %d:%02d.", Gen::seasonName(se.season), mins / 60, (mins % 60) / 5 * 5);
    say(s);
}
static void gridText() {
    if (s_nets.empty()) { say("No power network is loaded near here.", false); return; }
    int n = 0, dark = 0;
    float sup = 0, dem = 0;
    for (auto& N : s_nets) { n++; sup += N.supply; dem += N.demand; if (N.supply + 1e-4f < N.demand && !N.smart) dark++; }
    char s[160];
    snprintf(s, sizeof s, "%d network%s near here: %.0f made, %.0f wanted%s.", n, n == 1 ? "" : "s", sup, dem,
             dark ? (", " + std::to_string(dark) + " short of power").c_str() : "");
    say(s);
}
static bool meterNear() {  // a held meter: the network of the nearest device within 6 blocks
    int64_t best = -1;
    double bd = 37;
    for (auto& kv : s_netOf) {
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        double dx = x + 0.5 - PL.pos.x, dy = y - PL.pos.y, dz = z + 0.5 - PL.pos.z, d = dx * dx + dy * dy + dz * dz;
        if (d < bd) { bd = d; best = kv.first; }
    }
    if (best < 0) { say("No power block within 6 blocks to measure.", false); return true; }
    say("The probe reads the " + netText(best) + ".");
    return true;
}
static void medscan(bool all) {
    auto& v = g_surv.sick;
    std::string s;
    int fixed = 0;
    for (auto it = v.begin(); it != v.end();) {
        s += std::string(s.empty() ? "" : ", ") + surv::sickName(it->kind);
        if (it->kind == surv::S_WOUND || (all && it->kind == surv::S_FEVER)) { it = v.erase(it); fixed++; }
        else ++it;
    }
    if (s.empty()) say("The scan shows nothing wrong with you.");
    else say("The scan shows: " + s + (fixed ? ". Treated what it could." : "."), true);
}
static void mobCount(float r, const char* what) {
    std::vector<int> kinds;
    mobsNear(r, kinds);
    char s[160];
    snprintf(s, sizeof s, "%s: %zu creature%s within %d blocks.", what, kinds.size(), kinds.size() == 1 ? "" : "s", (int)r);
    say(s, kinds.empty());
}
// A user's effect by name (devices and held items share them)
static bool runFx(const char* fx, int64_t self, int x, int y, int z) {
    std::string f = fx ? fx : "";
    if (f.empty() || f == "text") return false;
    if (f == "bell") { sndAt(SND_CALL_CHIRP, blockCentre(x, y, z), 0.8f, 0.4f); say("Brrring!"); }
    else if (f == "music") {
        static int note = 0;
        static const float P[8] = {1.0f, 1.12f, 1.26f, 1.33f, 1.5f, 1.68f, 1.89f, 2.0f};
        sndAt(SND_CALL_CHIRP, blockCentre(x, y, z), 0.7f, P[note++ % 8] * 0.5f);
    } else if (f == "comm") commList(self);
    else if (f == "magnet") pullDrops(blockCentre(x, y, z) + dv3{0, 1, 0}, 16);
    else if (f == "balloon") weatherReport();
    else if (f == "dry") { g_surv.wet = 0; say("Washed and dried: you are dry again."); }
    else if (f == "xray") medscan(false);
    else if (f == "med") medscan(true);
    else if (f == "meter") { if (self >= 0) say(std::string("It reads the ") + netText(self) + "."); else meterNear(); }
    else if (f == "news") { clockText(); weatherReport(); mobCount(64, "Creatures about"); }
    else if (f == "thermo") say(std::string("It reads: ") + surv::tempName(g_surv.temp) + ".");
    else if (f == "alarm") mobCount(16, "The alarm watches");
    else if (f == "alarm1") mobCount(24, "The robot looks round");
    else if (f == "radar") { mobCount(64, "Radar"); weatherReport(); }
    else if (f == "weather") weatherReport();
    else if (f == "find") findItem(64);
    else if (f == "findall") findItem(512);
    else if (f == "season") seasonText();
    else if (f == "game") { g_surv.rest = std::min(100.0f, g_surv.rest + 8); say("You play a game a while and feel rested."); }
    else if (f == "sort") sortChests(x, y, z);
    else if (f == "mend") say("The bots mend the worn tools of anyone working near them while they have power.");
    else if (f == "grid") gridText();
    else if (f == "stars") stars();
    else if (f == "clock") clockText();
    else if (f == "rest") { g_surv.rest = 100; say("You sleep in the cold and wake fully rested."); }
    else return false;
    return true;
}

// ---------------- the hooks ----------------
static float s_acc = 0, s_slow = 0, s_alarmT = 0;
static void update(float dt) {
    s_acc += dt;
    if (s_acc >= 0.5f) { rebuild(s_acc); s_acc = 0; }
    s_slow += dt;
    bool slow = s_slow >= 2.0f;
    if (slow) s_slow = 0;
    // conveyors carry what lies on them
    if (!s_on.empty())
        for (auto& d : g_drops) {
            int x = (int)std::floor(d.p.x), y = (int)std::floor(d.p.y - 0.2), z = (int)std::floor(d.p.z);
            BlockId b = W.get(x, y, z);
            const B5Dev* dv = devOf(b);
            if (!dv || dv->kind != D_CONVEYOR) continue;
            int64_t k = blockKey(x, y, z);
            if (!powered(k)) continue;
            static const int DX[4] = {1, -1, 0, 0}, DZ[4] = {0, 0, 1, -1};
            int di = s_dir.count(k) ? s_dir[k] : 0;
            d.p.x += DX[di] * 1.5 * dt;
            d.p.z += DZ[di] * 1.5 * dt;
            if (DX[di] == 0) d.p.x += (x + 0.5 - d.p.x) * std::min(1.0, 4.0 * dt);
            else d.p.z += (z + 0.5 - d.p.z) * std::min(1.0, 4.0 * dt);
            d.p.y = std::max(d.p.y, (double)y + 1.05);
        }
    // a parachute held while falling
    int held = heldItem();
    if (held == B5I_parachute && !PL.onGround && PL.vel.y < -4) { PL.vel.y = -4; PL.fallFrom = (float)PL.pos.y; }
    // breathing apparatus or a space suit worn under water
    if (PL.headInWater)
        for (auto& a : g_armor) if (a.item == B5I_rebreather || a.item == B5I_spacesuit) { PL.air = 10; break; }
    if (!slow) return;
    s_alarmT = std::max(0.0f, s_alarmT - 2.0f);
    for (auto& a : s_nodes) {
        if (!powered(a.k) || W.get(a.x, a.y, a.z) != a.b) continue;
        if (a.d->kind == D_BORER) {  // bore down one block
            auto& st = g_store[a.k];
            if ((int)st.size() < 9) st.resize(9);
            s_note[a.k] = "boring";
            for (int yy = a.y - 1; yy > std::max(YFLOOR + 2, a.y - 256); yy--) {
                BlockId b = W.get(a.x, yy, a.z);
                if (b == B_AIR) continue;
                if (isLiquid(b)) { s_note[a.k] = "stopped: water or lava below"; break; }
                if (isStation(b) || isContentBlock(b)) { s_note[a.k] = "stopped: something built below"; break; }
                if (BLOCKS[b].drop >= 0) {
                    Slot s{(int16_t)BLOCKS[b].drop, (int16_t)std::max(1, (int)BLOCKS[b].dropN)};
                    if (addSlot(st.data(), (int)st.size(), s) > 0) { s_note[a.k] = "full: empty it"; break; }
                }
                W.set(a.x, yy, a.z, B_AIR);
                break;
            }
        } else if (a.d->kind == D_PUMP) {  // a sump pump: one water block a turn
            bool found = false;
            for (int r = 1; r <= 4 && !found; r++)
                for (int dy = r; dy >= -r && !found; dy--)
                    for (int dz = -r; dz <= r && !found; dz++)
                        for (int dx = -r; dx <= r && !found; dx++)
                            if (isWaterLike(W.get(a.x + dx, a.y + dy, a.z + dz))) { W.set(a.x + dx, a.y + dy, a.z + dz, B_AIR); found = true; }
            s_note[a.k] = found ? "pumping" : "dry around it";
        } else if (a.d->fx && strcmp(a.d->fx, "alarm") == 0 && s_alarmT <= 0) {
            double dx = a.x - PL.pos.x, dz = a.z - PL.pos.z;
            if (dx * dx + dz * dz > 32 * 32) continue;
            std::vector<int> kinds;
            mobsNear(16, kinds);
            if (!kinds.empty()) { sndAt(SND_CALL_CHIRP, blockCentre(a.x, a.y, a.z), 1.0f, 0.3f); notice("The alarm rings: something is near!"); s_alarmT = 20; }
        } else if (a.d->fx && strcmp(a.d->fx, "mend") == 0) {
            double dx = a.x - PL.pos.x, dz = a.z - PL.pos.z;
            if (dx * dx + dz * dz > 8 * 8) continue;
            for (auto& s : PK.s) if (s.item >= 0 && s.wear > 0) s.wear = (uint16_t)std::max(0, (int)s.wear - 2);
            for (auto& s : g_armor) if (s.item >= 0 && s.wear > 0) s.wear = (uint16_t)std::max(0, (int)s.wear - 2);
        }
    }
}
static int need(const CStation& st, int x, int y, int z) {
    const B5Dev* d = devOf(W.get(x, y, z));
    if (!d || !isUser(d)) return -1;
    if (!powered(blockKey(x, y, z))) return 0;
    return -1;  // powered: the station's own need decides
}
static void placed(int x, int y, int z, BlockId b) {
    const B5Dev* d = devOf(b);
    int64_t k = blockKey(x, y, z);
    if (d) {
        s_devs[k] = (uint16_t)d->block;
        if (d->kind == D_CONVEYOR) {  // it carries away from where you stood
            double dx = x + 0.5 - PL.pos.x, dz = z + 0.5 - PL.pos.z;
            s_dir[k] = std::fabs(dx) >= std::fabs(dz) ? (dx >= 0 ? 0 : 1) : (dz >= 0 ? 2 : 3);
        }
        s_acc = 1;  // (rebuild at once)
    }
    const CStation* st = contentStationAt(b);
    if (st && st->type == ST_PROCESS && b >= CB_B5 && b < CB_B5 + 200) g_cproc[k];  // (our process stations run from the start)
}
static void gone(int64_t k, int, int, int) { s_devs.erase(k); s_charge.erase(k); s_dir.erase(k); s_on.erase(k); s_note.erase(k); }
static void launchShip(int x, int y, int z) {
    if (!skyOver(x, y + 1, z) && W.skyTop(x, z) > y + 2) { say("The seed ship needs the open sky above it to launch.", false); return; }
    s_devs.erase(blockKey(x, y, z));
    W.set(x, y, z, B_AIR);
    s_victory = true;
    s_launchT = g_time;
    sndAt(SND_THUNDER_NEAR, blockCentre(x, y, z), 1.0f, 0.6f);
    giveOrDrop(B5I_victory, 1, PL.pos);
    notice("VICTORY: the seed ship is away!");
    g_screen = SCR_ENDING;  // (v115: the ending page, ui.cpp)
    say("The seed ship rises on a column of light and folds out of the sky. Far away, the first batch lands on another world and the "
        "seed begins to build. You won Bryce. (A keepsake is in your pack; the return beacon and the interstellar link answer now.)");
}
static bool use(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    const B5Dev* d = devOf(b);
    if (!d) return false;
    int64_t k = blockKey(x, y, z);
    if (!s_devs.count(k)) { s_devs[k] = (uint16_t)d->block; s_acc = 1; }  // (adopt one we missed)
    const char* name = BLOCKS[d->block].name;
    switch (d->kind) {
    case D_SWITCH: {
        bool closed = b == d->alt;
        W.set(x, y, z, (BlockId)(closed ? d->block : d->alt));
        s_acc = 1;
        say(closed ? "Click: the switch is open, no power passes." : "Clack: the switch is closed, power flows through.");
        return true;
    }
    case D_GEN: case D_BAT: case D_METER: case D_POLE: case D_WIRE: {
        if (d->kind == D_GEN && (d->flags & F_MAKE)) return false;  // (the outpost: its workshop)
        char s[96] = "";
        if (d->kind == D_GEN) snprintf(s, sizeof s, ": making %.0f power", s_out.count(k) ? s_out[k] : 0.0f);
        if (d->kind == D_BAT) snprintf(s, sizeof s, ": holds %.0f of %.0f", s_charge.count(k) ? s_charge[k] : 0.0f, d->cap);
        say(std::string(name) + s + "; " + netText(k) + ".");
        return true;
    }
    case D_FGEN: case D_PGEN: return false;  // (opens: fuel it)
    case D_RIDE: if (needPower(d, k, name)) ride(d, x, y, z, name); return true;
    case D_TELEPAD: if (needPower(d, k, name)) teleport(d, x, y, z); return true;
    case D_SHIP: launchShip(x, y, z); return true;
    case D_CONVEYOR: say(std::string("Conveyor: ") + (powered(k) ? "running" : "no power") + "; " + netText(k) + "."); return true;
    case D_PUMP: say(std::string(name) + ": " + (powered(k) ? (s_note.count(k) ? s_note[k] : "pumping") : "no power") + "."); return true;
    case D_BORER: if (powered(k) && s_note.count(k)) say(std::string(name) + ": " + s_note[k] + "."); return false;  // (opens its store)
    case D_LAMP: say(std::string(name) + ": " + (powered(k) ? "lit" : "no power") + "; " + netText(k) + "."); return true;
    case D_USE:
        if ((d->flags & F_MAKE) && !powered(k) && isUser(d)) { needPower(d, k, name); return true; }
        if (d->flags & (F_MAKE | F_PROC)) return false;
        if (d->fx && d->fx[0] && strcmp(d->fx, "text") != 0) { if (needPower(d, k, name)) runFx(d->fx, k, x, y, z); return true; }
        return false;
    default: return false;
    }
}
static bool useHeld(int held) {
    switch (held) {
    case B5I_vacuum: pullDrops(PL.pos + dv3{0, 0.5, 0}, 10); return true;
    case B5I_rdf: case B5I_tablet: locate(); return true;
    case B5I_walkie: commList(-1); return true;
    case B5I_scanner: scan(12); return true;
    case B5I_crystaltools: scan(8); return true;
    case B5I_dynamite: blast(2); return true;
    case B5I_tnt: blast(3); return true;
    case B5I_weatherbal: {
        int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
        if (!skyOver(px, py + 2, pz)) { say("Let it go outside, under the open sky.", false); return true; }
        takeHeld(1);
        weatherReport();
        return true;
    }
    case B5I_satellite: {
        int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
        bool pad = false;
        for (int dy = -3; dy <= 1 && !pad; dy++)
            for (int dz = -8; dz <= 8 && !pad; dz++)
                for (int dx = -8; dx <= 8 && !pad; dx++) if (W.get(px + dx, py + dy, pz + dz) == B5B_launchpad) pad = true;
        if (!pad && !skyOver(px, py + 2, pz)) { say("Launch it from a launch pad, or at least under the open sky.", false); return true; }
        takeHeld(1);
        sndPlay(SND_THUNDER_NEAR, 0.8f, 0.8f);
        bool first = !g_gpsLaunched;
        g_gpsLaunched = true;
        notice(first ? "Satellite in orbit: GPS is on" : "Another satellite joins the constellation");
        say(first ? "The rocket climbs out of sight. Minutes later the survey satellite reports: from now on you know your exact position everywhere."
                  : "The satellite reaches orbit beside the others.");
        return true;
    }
    case B5I_jetpack: {
        if (s_jet >= 4) {
            if (!contentTake(PK, B5I_kerosene, 1)) { say("The jetpack sputters: it needs kerosene in your pack.", false); return true; }
            s_jet = 0;
        }
        s_jet++;
        PL.vel.y = 9.0f;
        PL.fallFrom = (float)PL.pos.y;
        sndPlay(SND_THUNDER_NEAR, 0.25f, 2.5f);
        return true;
    }
    default: break;
    }
    // held instruments that share the devices' effects
    struct H { int item; const char* fx; };
    static const H HELD[] = {{B5I_scope, "meter"}, {B5I_hearingaid, "thermo"}, {B5I_atomclock, "clock"}, {B5I_fax, "comm"}, {B5I_autofarm, "season"},
                             {B5I_lasercomm, "comm"}, {B5I_wireless, "comm"}, {B5I_beacon2, "stars"}, {B5I_canary, "music"}, {B5I_internet, "grid"}};
    for (auto& h : HELD)
        if (h.item == held) {
            int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
            if (!runFx(h.fx, -1, px, py, pz)) return false;
            return true;
        }
    return false;
}
static bool hint(int x, int y, int z, std::string& out) {
    BlockId b = W.get(x, y, z);
    const B5Dev* d = devOf(b);
    if (!d) return false;
    int64_t k = blockKey(x, y, z);
    std::string nm = BLOCKS[d->block].name;
    char s[96];
    switch (d->kind) {
    case D_GEN:
        if (d->flags & F_MAKE) return false;
        snprintf(s, sizeof s, ": making %.0f power", s_out.count(k) ? s_out[k] : 0.0f);
        out = nm + s + " (right-click: the network)";
        return true;
    case D_BAT: snprintf(s, sizeof s, ": %.0f of %.0f stored", s_charge.count(k) ? s_charge[k] : 0.0f, d->cap); out = nm + s; return true;
    case D_SWITCH: out = nm + (b == d->alt ? ": closed" : ": open") + " (right-click to switch)"; return true;
    case D_LAMP: out = nm + (b == d->alt ? ": lit" : isUser(d) && !powered(k) ? ": no power" : ": dark"); return true;
    case D_RIDE: case D_TELEPAD:
        out = nm + (isUser(d) && !powered(k) ? ": no power" : ((d->flags & F_COLUMN) ? " (right-click: look up or down and ride)" : " (right-click to ride)"));
        return true;
    case D_SHIP: out = nm + " (right-click to launch)"; return true;
    case D_USE:
        if (d->flags & F_PROC) return false;  // (the station's own status line, with the power need)
        if (isUser(d) && !powered(k)) { out = nm + ": no power"; return true; }
        return false;
    case D_BORER: case D_PUMP: case D_CONVEYOR:
        out = nm + (powered(k) ? (s_note.count(k) ? std::string(": ") + s_note[k] : std::string(": running")) : std::string(": no power"));
        return true;
    default: return false;
    }
}
// ---------------- saving ----------------
template <class T> static void put(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool get(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
static void save(FILE* f) {
    put(f, (uint8_t)1);
    put(f, (uint32_t)s_devs.size());
    for (auto& kv : s_devs) { put(f, kv.first); put(f, kv.second); }
    put(f, (uint32_t)s_charge.size());
    for (auto& kv : s_charge) { put(f, kv.first); put(f, kv.second); }
    put(f, (uint32_t)s_dir.size());
    for (auto& kv : s_dir) { put(f, kv.first); put(f, kv.second); }
    put(f, (uint8_t)s_victory); put(f, s_launchT); put(f, s_jet);
}
static void clear() { s_devs.clear(); s_charge.clear(); s_dir.clear(); s_on.clear(); s_note.clear(); s_nets.clear(); s_netOf.clear(); s_out.clear(); s_nodes.clear(); s_victory = false; s_launchT = 0; s_jet = 0; }
static bool load(FILE* f) {
    uint8_t ver = 0, v = 0;
    uint32_t n = 0;
    if (!get(f, ver) || ver != 1 || !get(f, n) || n > 4000000) return false;
    for (uint32_t i = 0; i < n; i++) { int64_t k; uint16_t b; if (!get(f, k) || !get(f, b)) return false; s_devs[k] = b; }
    if (!get(f, n) || n > 4000000) return false;
    for (uint32_t i = 0; i < n; i++) { int64_t k; float c; if (!get(f, k) || !get(f, c)) return false; s_charge[k] = c; }
    if (!get(f, n) || n > 4000000) return false;
    for (uint32_t i = 0; i < n; i++) { int64_t k; uint8_t d; if (!get(f, k) || !get(f, d)) return false; s_dir[k] = d; }
    if (!get(f, v) || !get(f, s_launchT) || !get(f, s_jet)) return false;
    s_victory = v != 0;
    s_acc = 1;
    return true;
}
// v96: the radio nav beacon (nav.cpp) gives its chunk only while a powered network touches it
static bool beaconPowered(int x, int y, int z) {
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
    for (auto& d : D) {
        auto it = s_netOf.find(blockKey(x + d[0], y + d[1], z + d[2]));
        if (it != s_netOf.end() && it->second >= 0 && it->second < (int)s_nets.size()) {
            const Net& n = s_nets[it->second];
            if (n.supply > 0 || n.stored > 0) return true;
        }
    }
    return false;
}
static struct BeaconPowerInit { BeaconPowerInit() { g_beaconPowered = beaconPowered; } } s_beaconPowerInit;
CONTENT_WORLD_HOOK(b5, 0x57503542u /* "B5PW" */, update, need, use, useHeld, placed, gone, hint, save, load, clear);
