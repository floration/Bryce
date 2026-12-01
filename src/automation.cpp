// Saplings, power networks (wires, generators, solar panels) and machines (miner, placer, hopper).
#include "game.h"
#include <algorithm>
#include <cstring>

std::unordered_map<int64_t, float> saplingAge;
std::unordered_map<int64_t, float> powerLevel;
const char* openChestTitle = "Chest";
static const int P_SAPLING_DEF = 19;  // PIECES index of the sapling
static std::unordered_map<int64_t, float> workT;   // per-machine work timer
static std::unordered_map<int64_t, float> genBurn; // generator: seconds of fuel left
std::unordered_map<int64_t, float> g_battery;       // battery: stored power-seconds
std::unordered_map<int64_t, v3> g_turretAim;        // turret: barrel direction
static std::unordered_map<int64_t, float> turretT;  // turret: time toward the next shot

int machineSlots(int shape) {
    switch (shape) {
    case SH_HOPPER: return 5;
    case SH_MINER: case SH_PLACER: case SH_HARVESTER: case SH_FISHER: case SH_CONSTRUCTOR: case SH_COLLECTOR: case SH_CLEARER: return 9;
    case SH_BUILDER: return 1;
    case SH_GENERATOR: case SH_EXPORTER: return 1;
    case SH_CRATE: return CRATE_SLOTS;
    case SH_SORTER: case SH_CRAFTER: return 9;
    default: return 0;
    }
}
bool isConductor(int shape) {
    return shape == SH_WIRE || shape == SH_GENERATOR || shape == SH_SOLAR || shape == SH_MINER || shape == SH_PLACER || shape == SH_QUARRY || shape == SH_CRAFTER || shape == SH_TURRET || shape == SH_BATTERY || shape == SH_ELAMP || shape == SH_TERMINAL || shape == SH_HARVESTER || shape == SH_FISHER || shape == SH_BUILDER || shape == SH_CONSTRUCTOR || shape == SH_COLLECTOR || shape == SH_CLEARER;
}
static void frontOf(const Piece& p, int& x, int& y, int& z) {
    v3 f = wallNormal(p.rot);
    x = p.x + (int)f.x; y = p.y; z = p.z + (int)f.z;
}

// ---------------- containers: chests, machines and furnaces ----------------
// Put items into whatever container sits in a cell (not pipes). Returns what didn't fit.
static int insertDirect(int x, int y, int z, int item, int n) {
    int i = pieceAtCell(x, y, z);
    if (i < 0 || n <= 0) return n;
    const Piece& p = pieces[i];
    int sh = PIECES[p.def].shape;
    int64_t k = chestKey(p);
    if (sh == SH_FURNACE) {
        FurnaceState& f = furnaces[k];
        Slot* s = smeltResult(item) >= 0 ? &f.in : fuelTime(item) > 0 ? &f.fuel : nullptr;
        if (!s || (s->item >= 0 && s->item != item)) return n;
        int have = s->item < 0 ? 0 : s->count, put = std::min(stackMax(item) - have, n);
        if (put <= 0) return n;
        s->item = (int16_t)item;
        s->count = (int16_t)(have + put);
        return n - put;
    }
    if (sh == SH_GENERATOR && fuelTime(item) <= 0) return n;  // generators only take fuel
    if (sh == SH_SORTER || sh == SH_PIPE || sh == SH_EXPORTER || sh == SH_BUILDER) return n;               // pass-through pieces aren't containers
    if (sh == SH_CRAFTER) {  // crafters only top up the template: stack onto matching slots, never fill empty ones
        auto& c = chests[k];
        if (c.empty()) c.resize(9);
        for (auto& sl : c)
            if (n > 0 && sl.item == item && sl.count < stackMax(item)) {
                int put = std::min(n, stackMax(item) - sl.count);
                sl.count = (int16_t)(sl.count + put);
                n -= put;
            }
        return n;
    }
    if (sh != SH_CHEST && !machineSlots(sh)) return n;
    auto& c = chests[k];
    if (c.empty()) c.resize(sh == SH_CHEST ? CHEST_SLOTS : machineSlots(sh));
    return containerAdd(c, item, n);
}
// Item pipes: an item pushed into a pipe travels through connected pipes and sorters and lands in the first
// container that takes it. Sorters only let items that match their filter through, and containers reached
// through a matching sorter are tried first, so a sorter "claims" its items and everything else goes elsewhere.
static bool isPipeish(int sh) { return sh == SH_PIPE || sh == SH_SORTER; }
static bool sorterAllows(const Piece& p, int item) {
    auto it = chests.find(chestKey(p));
    if (it == chests.end()) return false;
    for (auto& sl : it->second) if (sl.item == item) return true;
    return false;
}
static int routeItem(int sx, int sy, int sz, int px, int py, int pz, int item, int n) {
    struct Node { int x, y, z; bool sorted; int d; };
    struct Dest { int x, y, z; bool sorted; int d; };
    std::vector<Node> q;
    std::vector<Dest> dests;
    std::unordered_map<int64_t, bool> seen;
    auto keyOf = [](int x, int y, int z) { Piece t{}; t.x = x; t.y = y; t.z = z; return chestKey(t); };
    int first = pieceAtCell(px, py, pz);
    if (first < 0) return n;
    if (PIECES[pieces[first].def].shape == SH_SORTER && !sorterAllows(pieces[first], item)) return n;
    q.push_back({px, py, pz, PIECES[pieces[first].def].shape == SH_SORTER, 0});
    seen[keyOf(px, py, pz)] = true;
    seen[keyOf(sx, sy, sz)] = true;  // never hand it back to where it came from
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (size_t qi = 0; qi < q.size() && q.size() < 512; qi++) {
        Node nd = q[qi];
        for (auto& d : D) {
            int x = nd.x + d[0], y = nd.y + d[1], z = nd.z + d[2];
            int64_t k = keyOf(x, y, z);
            if (seen.count(k)) continue;
            seen[k] = true;
            int j = pieceAtCell(x, y, z);
            if (j < 0) continue;
            int sh = PIECES[pieces[j].def].shape;
            if (isPipeish(sh)) {
                if (sh == SH_SORTER && !sorterAllows(pieces[j], item)) continue;
                q.push_back({x, y, z, nd.sorted || sh == SH_SORTER, nd.d + 1});
            } else
                dests.push_back({x, y, z, nd.sorted, nd.d + 1});
        }
    }
    std::stable_sort(dests.begin(), dests.end(), [](const Dest& a, const Dest& b) { return a.sorted != b.sorted ? a.sorted : a.d < b.d; });
    for (auto& d : dests) {
        if (n <= 0) break;
        n = insertDirect(d.x, d.y, d.z, item, n);
    }
    return n;
}
// Insert into a cell from a neighbouring source cell: containers take it directly, pipes route it onward.
static int insertAt(int sx, int sy, int sz, int x, int y, int z, int item, int n) {
    int i = pieceAtCell(x, y, z);
    if (i >= 0 && isPipeish(PIECES[pieces[i].def].shape)) return routeItem(sx, sy, sz, x, y, z, item, n);
    return insertDirect(x, y, z, item, n);
}
// Take one item out of a container cell (furnaces give from their output). Returns -1 if none.
static int takeOneAt(int x, int y, int z, bool blocksOnly = false) {
    int i = pieceAtCell(x, y, z);
    if (i < 0) return -1;
    const Piece& p = pieces[i];
    int sh = PIECES[p.def].shape;
    int64_t k = chestKey(p);
    if (sh == SH_FURNACE) {
        FurnaceState& f = furnaces[k];
        if (f.out.item < 0 || (blocksOnly && !(f.out.item < IT_COUNT && itemBlock(f.out.item) != B_AIR))) return -1;
        int it = f.out.item;
        if (--f.out.count <= 0) f.out = Slot{};
        return it;
    }
    if (sh != SH_CHEST && !machineSlots(sh)) return -1;
    if (sh == SH_SORTER || sh == SH_CRAFTER || sh == SH_EXPORTER || sh == SH_BUILDER) return -1;  // filters and templates stay put
    auto it = chests.find(k);
    if (it == chests.end()) return -1;
    for (int s = (int)it->second.size() - 1; s >= 0; s--) {
        Slot& sl = it->second[s];
        if (sl.item < 0) continue;
        if (blocksOnly && !(sl.item < IT_COUNT && itemBlock(sl.item) != B_AIR) && !isSaplingItem(sl.item)) continue;
        int item = sl.item;
        if (--sl.count <= 0) sl = Slot{};
        return item;
    }
    return -1;
}

// ---------------- power ----------------
static void updatePower(float dt, float day) {
    std::unordered_map<int64_t, int> cell;  // conductor cells -> piece index
    for (size_t i = 0; i < pieces.size(); i++)
        if (isConductor(PIECES[pieces[i].def].shape)) cell[chestKey(pieces[i])] = (int)i;
    std::unordered_map<int64_t, bool> seen;
    powerLevel.clear();
    std::vector<int> net, stack;
    for (auto& kv : cell) {
        if (seen.count(kv.first)) continue;
        net.clear();
        stack.assign(1, kv.second);
        seen[kv.first] = true;
        while (!stack.empty()) {  // flood through touching conductors (6 directions)
            int i = stack.back();
            stack.pop_back();
            net.push_back(i);
            static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            for (auto& d : D) {
                Piece q{};
                q.x = pieces[i].x + d[0]; q.y = pieces[i].y + d[1]; q.z = pieces[i].z + d[2];
                int64_t k = chestKey(q);
                auto it = cell.find(k);
                if (it == cell.end() || seen.count(k)) continue;
                seen[k] = true;
                stack.push_back(it->second);
            }
        }
        float supply = 0, demand = 0;
        for (int i : net) {
            int sh = PIECES[pieces[i].def].shape;
            if (sh == SH_MINER) demand += 3;
            if (sh == SH_PLACER) demand += 2;
            if (sh == SH_QUARRY) demand += 4;
            if (sh == SH_CRAFTER) demand += 2;
            if (sh == SH_TURRET) demand += 0.5f;  // a turret runs on one solar panel
            if (sh == SH_ELAMP) demand += 0.25f;
            if (sh == SH_TERMINAL) demand += 1.0f;  // two solar panels' worth
            if (sh == SH_HARVESTER) demand += 1.0f;
            if (sh == SH_FISHER) demand += 0.5f;
            if (sh == SH_BUILDER || sh == SH_CLEARER) demand += 1.0f;
            if (sh == SH_CONSTRUCTOR || sh == SH_COLLECTOR) demand += 0.5f;
        }
        // Batteries on the network: room left to charge (so a generator will run to fill them too).
        float room = 0, stored = 0;
        std::vector<int64_t> bats;
        for (int i : net)
            if (PIECES[pieces[i].def].shape == SH_BATTERY) {
                int64_t k = chestKey(pieces[i]);
                bats.push_back(k);
                stored += g_battery[k];
                room += BATTERY_CAP - g_battery[k];
            }
        for (int i : net) {
            int sh = PIECES[pieces[i].def].shape;
            int64_t k = chestKey(pieces[i]);
            if (sh == SH_SOLAR) supply += 0.5f * day;  // weak on purpose: a quarry needs a field of 8
            if (sh == SH_GENERATOR) {
                float& b = genBurn[k];
                if (b <= 0 && (demand > 0 || room > 1.0f)) {  // light the next piece of fuel (generators burn twice as long as a furnace)
                    auto c = chests.find(k);
                    if (c != chests.end() && !c->second.empty() && c->second[0].item >= 0 && fuelTime(c->second[0].item) > 0) {
                        b = fuelTime(c->second[0].item) * 2.0f;
                        bool lava = c->second[0].item == IT_LAVA_BUCKET;
                        if (--c->second[0].count <= 0) c->second[0] = Slot{};
                        if (lava && c->second[0].item < 0) c->second[0] = Slot{IT_BUCKET, 1};
                    }
                }
                if (b > 0) {
                    supply += 6;
                    if (demand > 0 || room > 1.0f) b -= dt;
                }
            }
        }
        // Spare power charges the batteries; a shortfall is drawn from them (shared evenly).
        if (!bats.empty()) {
            float net_ = (supply - demand) * dt;
            if (net_ > 0) {
                float give = std::min(net_, room);
                for (auto k : bats) { float r = BATTERY_CAP - g_battery[k]; g_battery[k] += room > 0 ? give * r / room : 0; }
            } else if (net_ < 0 && stored > 0) {
                float take = std::min(-net_, stored);
                for (auto k : bats) g_battery[k] -= take * g_battery[k] / stored;
                supply += take / std::max(dt, 1e-4f);
            }
        }
        float ratio = demand > 0 ? std::min(1.0f, supply / demand) : (supply > 0 ? 1.0f : 0.0f);
        for (int i : net) powerLevel[chestKey(pieces[i])] = ratio;
    }
}

// ---------------- machines ----------------
static bool cellFreeForBlock(int x, int y, int z) {
    if (solidAt(x, y, z) || pieceAtCell(x, y, z) >= 0) return false;
    Box b{v3{x * VOX, y * VOX, z * VOX}, v3{(x + 1) * VOX, (y + 1) * VOX, (z + 1) * VOX}};
    Box pb{P.pos + v3{-PLAYER_R, 0.05f, -PLAYER_R}, P.pos + v3{PLAYER_R, PLAYER_H, PLAYER_R}};
    bool hitsPlayer = b.mn.x < pb.mx.x && b.mx.x > pb.mn.x && b.mn.y < pb.mx.y && b.mx.y > pb.mn.y && b.mn.z < pb.mx.z && b.mx.z > pb.mn.z;
    return !hitsPlayer;
}
// Quarry: digs a 5x5 shaft below itself, one block every half second at full power, layer by layer, down to
// 40 blocks deep. What it digs goes into a container right above it, or pops out on top.
static std::unordered_map<int64_t, int> quarryScan;
static const int QUARRY_DEPTH = 40;
static void updateQuarry(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 0.5f) return;
    t = 0;
    int& s = quarryScan[k];
    for (int tries = 0; tries < 400 && s < QUARRY_DEPTH * 25; tries++, s++) {  // skip air quickly
        // a 5x5 pit starting at the block in front of the quarry, from its own level down
        int layer = s / 25, cell = s % 25;
        v3 f = wallNormal(p.rot);
        int fx = (int)f.x, fz = (int)f.z, lat = cell % 5 - 2, fwd = 1 + cell / 5;
        int x = p.x + fx * fwd - fz * lat, z = p.z + fz * fwd + fx * lat, y = p.y - layer;
        uint8_t b = blockAt(x, y, z);
        if (b == B_AIR || pieceAtCell(x, y, z) >= 0 || oreTier(b) > 3) continue;
        W.setBlock(R, x, y, z, B_AIR);
        v3 c{(x + 0.5f) * VOX, (y + 0.5f) * VOX, (z + 0.5f) * VOX}, top = pieceOrigin(p) + v3{1, 2.3f, 1};
        tracers.push_back({pieceOrigin(p) + v3{1, 0.1f, 1}, c, {1.0f, 0.75f, 0.3f}, 0.25f, 0.25f, 0.06f});
        burst(c, blockDustColor(b), 6, 3, 0.08f, 0.5f, true, 0.0f);
        int item = isLeafBlock(b) ? -1 : blockItem(b);  // leaves need shears
        if (item >= 0) {
            int left = insertAt(p.x, p.y, p.z, p.x, p.y + 1, p.z, item, 1);
            if (left) dropItem(top - v3{0, 1.0f, 0}, item, left);  // into the air above the quarry
        }
        s++;
        return;
    }
}
// Harvester: every second at full power it reaps one ripe wheat in the 5x5 patch in front (replanting it with
// one of the seeds), or plants a seed from its inventory on bare dirt there. Harvest goes into the container or
// pipe behind it, else its own 9 slots, else onto the ground.
static void updateHarvester(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    auto& inv = chests[k];
    if (inv.size() < 9) inv.resize(9);
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 1.0f) return;
    t = 0;
    v3 f = wallNormal(p.rot);
    int fx = (int)f.x, fz = (int)f.z, bx = p.x - fx, bz = p.z - fz;
    auto out = [&](int item, int n, v3 at) {
        int left = insertAt(p.x, p.y, p.z, bx, p.y, bz, item, n);
        if (left) left = containerAdd(inv, item, left);
        if (left) dropItem(at, item, left);
    };
    int cropDef = -1;
    for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == SH_CROP) cropDef = i;
    for (int cell = 0; cell < 25; cell++)
        for (int dy = -1; dy <= 1; dy++) {
            int lat = cell % 5 - 2, fwd = 1 + cell / 5;
            int x = p.x + fx * fwd - fz * lat, z = p.z + fz * fwd + fx * lat, y = p.y + dy;
            int pi = pieceAtCell(x, y, z);
            if (pi >= 0 && PIECES[pieces[pi].def].shape == SH_CROP && (pieces[pi].rot & 3) == 3) {
                Piece& c = pieces[pi];
                v3 at = pieceCenter(c);
                c.rot = 0;  // reaped and replanted in one go (one of the seeds goes back in the ground)
                saplingAge[chestKey(c)] = 0;
                out(IT_WHEAT, 1, at);
                int seeds = rng.irange(0, 2);
                if (seeds) out(IT_WHEAT_SEEDS, seeds, at);
                tracers.push_back({pieceOrigin(p) + v3{1, 1, 1} + f * 0.9f, at, {0.82f, 0.66f, 0.3f}, 0.2f, 0.2f, 0.04f});
                burst(at, {0.82f, 0.66f, 0.3f}, 8, 2.5f, 0.06f, 0.5f, true, 0.0f);
                playAt(SFX_HARVEST_WOOD, at, 0.4f, 1.6f);
                return;
            }
        }
    // nothing ripe: plant a seed on bare dirt in the patch
    for (int cell = 0; cell < 25 && cropDef >= 0; cell++)
        for (int dy = -1; dy <= 1; dy++) {
            int lat = cell % 5 - 2, fwd = 1 + cell / 5;
            int x = p.x + fx * fwd - fz * lat, z = p.z + fz * fwd + fx * lat, y = p.y + dy;
            if (blockAt(x, y - 1, z) != B_DIRT || solidAt(x, y, z) || pieceAtCell(x, y, z) >= 0 || liquidAt(x, y, z) > 0) continue;
            Slot* seed = nullptr;
            for (auto& sl : inv) if (sl.item == IT_WHEAT_SEEDS) { seed = &sl; break; }
            if (!seed) return;
            if (--seed->count <= 0) *seed = Slot{};
            Piece c{};
            c.def = (uint8_t)cropDef;
            c.x = x; c.y = y; c.z = z;
            pieces.push_back(c);
            saplingAge[chestKey(c)] = 0;
            return;
        }
}
// Fishing machine: fishes the 3x3 of water in front of it (at its level and one below). A catch takes about
// 20 s at full power with all 18 cells of water, slower with less (none: it waits). Mostly raw fish, sometimes a
// bone or leather. Catches go into the container or pipe behind, else its 9 slots, else the ground.
static void updateFisher(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    auto& inv = chests[k];
    if (inv.size() < 9) inv.resize(9);
    v3 f = wallNormal(p.rot);
    int fx = (int)f.x, fz = (int)f.z, bx = p.x - fx, bz = p.z - fz;
    int water = 0;
    for (int fwd = 1; fwd <= 3; fwd++)
        for (int lat = -1; lat <= 1; lat++)
            for (int dy = -1; dy <= 0; dy++)
                if (liquidAt(p.x + fx * fwd - fz * lat, p.y + dy, p.z + fz * fwd + fx * lat) > 0) water++;
    if (water == 0) return;
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw * (water / 18.0f);
    if (t < 20.0f) return;
    t = 0;
    float r = rng.f();
    int item = r < 0.85f ? IT_RAW_FISH : r < 0.93f ? IT_BONE : IT_LEATHER;
    v3 at = pieceOrigin(p) + v3{1, 1, 1} + f * 3.0f;
    int left = insertAt(p.x, p.y, p.z, bx, p.y, bz, item, 1);
    if (left) left = containerAdd(inv, item, left);
    if (left) dropItem(pieceOrigin(p) + v3{1, 2.3f, 1}, item, left);
    burst(at, {0.8f, 0.9f, 1.0f}, 10, 2.5f, 0.06f, 0.5f, true, 0.2f);
    playAt(SFX_SPLASH, at, 0.4f, 1.8f);
}
// Auto crafter: its 9 slots are a 3x3 crafting grid. Lay the recipe out with one item per slot as a template;
// hoppers/pipes top the slots up, and whenever every used slot has a spare it crafts once (every 2s at full power)
// and pushes the result out of its front (into a container or pipe), or drops it there.
static void updateCrafter(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    auto& g = chests[k];
    if (g.size() < 9) g.resize(9);
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 2.0f) return;
    t = 0;
    bool any = false;
    for (auto& sl : g) {
        if (sl.item < 0) continue;
        any = true;
        if (sl.count < 2) return;  // keep the template
    }
    if (!any) return;
    int ri = matchRecipe(g, 3);
    if (ri < 0 || RECIPES[ri].kind != RK_ITEM || !recipeUnlocked(ri)) return;
    const Recipe& r = RECIPES[ri];
    if (r.station == ST_FORGE || r.station == ST_ANVIL) {  // forge/anvil recipes need that station next to the crafter
        int want = r.station == ST_FORGE ? SH_FORGE : SH_ANVIL;
        bool stationNear = false;
        for (auto& q : pieces) if (PIECES[q.def].shape == want && len(pieceCenter(q) - pieceCenter(p)) < 7) stationNear = true;
        if (!stationNear) return;
    }
    int fx, fy, fz;
    frontOf(p, fx, fy, fz);
    int left = insertAt(p.x, p.y, p.z, fx, fy, fz, r.value, r.count);
    if (left == r.count && pieceAtCell(fx, fy, fz) >= 0) return;  // output blocked: wait
    for (auto& sl : g) if (sl.item >= 0) sl.count--;
    if (left) dropItem(pieceOrigin(p) + v3{1, 0.5f, 1} + wallNormal(p.rot) * 1.3f, r.value, left);
    burst(pieceOrigin(p) + v3{1, 2.1f, 1}, {1.0f, 0.9f, 0.5f}, 6, 2, 0.06f, 0.4f, false, 1.0f);
}
static void updateBuilder(const Piece& p, float dt);
static void updateConstructor(const Piece& p, float dt);
static void updateCollector(const Piece& p, float dt);
static void updateClearer(const Piece& p, float dt);
static void updateMachines(float dt) {
    for (size_t i = 0; i < pieces.size(); i++) {
        const Piece p = pieces[i];
        int sh = PIECES[p.def].shape;
        if (sh == SH_QUARRY) { updateQuarry(p, dt); continue; }
        if (sh == SH_CRAFTER) { updateCrafter(p, dt); continue; }
        if (sh == SH_HARVESTER) { updateHarvester(p, dt); continue; }
        if (sh == SH_FISHER) { updateFisher(p, dt); continue; }
        if (sh == SH_BUILDER) { updateBuilder(p, dt); continue; }
        if (sh == SH_CONSTRUCTOR) { updateConstructor(p, dt); continue; }
        if (sh == SH_COLLECTOR) { updateCollector(p, dt); continue; }
        if (sh == SH_CLEARER) { updateClearer(p, dt); continue; }
        if (sh != SH_MINER && sh != SH_PLACER && sh != SH_HOPPER) continue;
        int64_t k = chestKey(p);
        auto& inv = chests[k];
        if (inv.empty()) inv.resize(machineSlots(sh));
        float pw = sh == SH_HOPPER ? 1.0f : (powerLevel.count(k) ? powerLevel[k] : 0.0f);
        float& t = workT[k];
        t += dt * pw;
        int fx, fy, fz;
        frontOf(p, fx, fy, fz);
        v3 f = wallNormal(p.rot);
        int bx = p.x - (int)f.x, bz = p.z - (int)f.z;  // the cell behind
        if (sh == SH_MINER && t >= 3.0f) {
            t = 0;
            uint8_t b = blockAt(fx, fy, fz);
            if (b == B_AIR || pieceAtCell(fx, fy, fz) >= 0 || oreTier(b) > 2) continue;  // pieces (saplings, chests...) are never mined
            std::vector<World::FelledBlock> fb;
            if (isLogBlock(b) && W.fellTree(R, fx, fy, fz, fb)) {
                // Tree farm: cutting a trunk at its base fells the whole tree; the miner collects the wood and a sapling or two.
                int logs = 0, sap = -1, saps = 0;
                for (auto& e : fb) {
                    if (isLogBlock(e.t)) logs++;
                    int s = e.t == B_LEAVES ? 0 : e.t == B_BIRCH_LEAVES ? 1 : e.t == B_NEEDLES ? 2 : -1;
                    if (s >= 0) { sap = s; if (rng.f() < 0.04f) saps++; }
                    if (rng.f() < 0.3f) burst(v3{(e.x + 0.5f) * VOX, (e.y + 0.5f) * VOX, (e.z + 0.5f) * VOX}, blockDustColor(e.t), 3, 3, 0.1f, 0.6f, true, 0.0f);
                }
                v3 c{(fx + 0.5f) * VOX, (fy + 0.5f) * VOX, (fz + 0.5f) * VOX};
                playAt(SFX_BREAK, c, 0.8f, 0.6f);
                auto give = [&](int item, int n) {
                    int left = insertAt(p.x, p.y, p.z, bx, p.y, bz, item, n);
                    if (left) left = containerAdd(inv, item, left);
                    if (left) dropItem(c - v3{0, 0.8f, 0}, item, left);
                };
                for (auto& e : fb) if (isLogBlock(e.t)) give(blockItem(e.t), 1);  // each log keeps its wood type
                (void)logs;
                if (sap >= 0) give(ID_SAPLING + sap, std::max(1, saps));
                continue;
            }
            W.setBlock(R, fx, fy, fz, B_AIR);
            v3 c{(fx + 0.5f) * VOX, (fy + 0.5f) * VOX, (fz + 0.5f) * VOX};
            burst(c, blockDustColor(b), 10, 4, 0.1f, 0.6f, true, 0.0f);
            playAt(SFX_BREAK, c, 0.5f, 1.0f);
            int item = isLeafBlock(b) ? -1 : blockItem(b);  // leaves need shears
            if (item < 0) continue;
            int left = insertAt(p.x, p.y, p.z, bx, p.y, bz, item, 1);  // into the container (or pipe) behind, else its own inventory
            if (left) left = containerAdd(inv, item, left);
            if (left) dropItem(c - v3{0, 0.8f, 0}, item, left);
        } else if (sh == SH_PLACER && t >= 1.5f) {
            t = 0;
            if (!cellFreeForBlock(fx, fy, fz)) continue;
            // Saplings get planted when there's soil under the spot; otherwise blocks are placed.
            uint8_t soil = blockAt(fx, fy - 1, fz);
            bool canPlant = soil == B_GRASS || soil == B_DIRT || soil == B_SAND || soil == B_REDSAND;
            int item = -1;
            for (auto& sl : inv)  // its own inventory first
                if (sl.item >= 0 && ((sl.item < IT_COUNT && itemBlock(sl.item) != B_AIR) || (canPlant && isSaplingItem(sl.item)))) {
                    item = sl.item;
                    if (--sl.count <= 0) sl = Slot{};
                    break;
                }
            if (item < 0) item = takeOneAt(bx, p.y, bz, true);
            if (item < 0) continue;
            if (isSaplingItem(item) && !canPlant) { containerAdd(inv, item, 1); continue; }  // nowhere to plant it: keep it
            if (isSaplingItem(item)) {
                Piece sp{};
                sp.x = fx; sp.y = fy; sp.z = fz;
                sp.def = P_SAPLING_DEF;
                sp.rot = (uint8_t)(item - ID_SAPLING);
                pieces.push_back(sp);
                saplingAge[chestKey(sp)] = 0;
                playAt(SFX_STEP, v3{(fx + 0.5f) * VOX, fy * VOX, (fz + 0.5f) * VOX}, 0.5f, 1.3f);
                return;  // the pieces list changed
            }
            W.setBlock(R, fx, fy, fz, itemBlock(item));
            playAt(SFX_STEP, v3{(fx + 0.5f) * VOX, fy * VOX, (fz + 0.5f) * VOX}, 0.6f, 0.8f);
        } else if (sh == SH_HOPPER && t >= 0.4f) {
            t = 0;
            // pull: from the container above, and items lying on top of the hopper
            bool room = false;
            for (auto& sl : inv) if (sl.item < 0) room = true;
            if (room) {
                int it = takeOneAt(p.x, p.y + 1, p.z);
                if (it >= 0) containerAdd(inv, it, 1);
            }
            v3 top = pieceOrigin(p) + v3{1, 2.0f, 1};
            for (auto& d : drops) {
                if (d.count <= 0 || len(d.p - top) > 1.6f) continue;
                d.count = containerAdd(inv, d.item, d.count);
            }
            // push: one item forward into a container, or down if nothing is in front
            for (auto& sl : inv) {
                if (sl.item < 0) continue;
                int target = pieceAtCell(fx, fy, fz) >= 0 ? 0 : (pieceAtCell(p.x, p.y - 1, p.z) >= 0 ? 1 : -1);
                if (target < 0) break;
                int left = target == 0 ? insertAt(p.x, p.y, p.z, fx, fy, fz, sl.item, 1) : insertAt(p.x, p.y, p.z, p.x, p.y - 1, p.z, sl.item, 1);
                if (left == 0 && --sl.count <= 0) sl = Slot{};
                break;
            }
        }
    }
}


// ================= self-building: blueprints, builder, constructor, collector, clearing machine =================
std::vector<std::string> g_blueprints;

// The item that places a piece (saplings and crops are planted from their sapling / seeds).
static int itemForPiece(const Piece& p) {
    PieceShape sh = PIECES[p.def].shape;
    if (sh == SH_SAPLING) return ID_SAPLING + (p.rot & 3);
    if (sh == SH_CROP) return IT_WHEAT_SEEDS;
    return ID_PIECE + p.def;
}
// Pieces whose slots hold settings rather than stock: copied into blueprints (filters, templates, blueprints).
static bool configShape(int sh) { return sh == SH_SORTER || sh == SH_EXPORTER || sh == SH_CRAFTER || sh == SH_BUILDER; }

// RMB on a blueprint corner: find the nearest other corner (within 32 blocks on each axis) and record everything
// in the box between them (the corners themselves left out). Local axes are the world's; the builder turns it.
bool captureBlueprint(int ci) {
    const Piece a = pieces[ci];
    int best = -1, bd = 1 << 30;
    for (size_t i = 0; i < pieces.size(); i++) {
        if ((int)i == ci || PIECES[pieces[i].def].shape != SH_BPCORNER) continue;
        const Piece& b = pieces[i];
        int dx = std::abs(b.x - a.x), dy = std::abs(b.y - a.y), dz = std::abs(b.z - a.z);
        if (dx > 32 || dy > 32 || dz > 32) continue;
        if (dx + dy + dz < bd) { bd = dx + dy + dz; best = (int)i; }
    }
    if (best < 0) { msg("Place a second blueprint corner (within 32 blocks) first.", {0.92f, 0.48f, 0.34f}); return false; }
    const Piece b = pieces[best];
    int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y), z0 = std::min(a.z, b.z);
    int x1 = std::max(a.x, b.x), y1 = std::max(a.y, b.y), z1 = std::max(a.z, b.z);
    std::string s;
    char buf[256];
    snprintf(buf, sizeof buf, "BP1|%d,%d,%d|", x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1);
    s = buf;
    int blocks = 0, objs = 0;
    for (int y = y0; y <= y1; y++)
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++) {
                uint8_t t = blockAt(x, y, z);
                if (t != B_AIR) { snprintf(buf, sizeof buf, "B,%d,%d,%d,%d;", x - x0, y - y0, z - z0, t); s += buf; blocks++; }
            }
    for (auto& p : pieces) {
        if (p.x < x0 || p.x > x1 || p.y < y0 || p.y > y1 || p.z < z0 || p.z > z1) continue;
        int sh = PIECES[p.def].shape;
        if (sh == SH_BPCORNER) continue;
        snprintf(buf, sizeof buf, "P,%d,%d,%d,%d,%d", p.x - x0, p.y - y0, p.z - z0, p.def, p.rot);
        s += buf;
        if (configShape(sh)) {
            auto c = chests.find(chestKey(p));
            if (c != chests.end())
                for (auto& sl : c->second) {
                    // an empty builder inside the box means "this same blueprint": that's how a layout copies itself
                    int v = (sh == SH_BUILDER && sl.item < 0) ? -2 : sl.item;
                    snprintf(buf, sizeof buf, ",%d", v);
                    s += buf;
                }
            else if (sh == SH_BUILDER) s += ",-2";
        }
        s += ";";
        objs++;
    }
    if ((int)g_blueprints.size() >= MAX_BLUEPRINTS) return false;
    g_blueprints.push_back(s);
    int id = ID_BLUEPRINT + (int)g_blueprints.size() - 1;
    addItem((Item)id, 1);
    char m[128];
    snprintf(m, sizeof m, "Blueprint recorded: %dx%dx%d, %d blocks and %d objects", x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1, blocks, objs);
    msg(m, {0.56f, 0.82f, 0.85f});
    audio::play(SFX_PICKUP, 0.7f, 0.8f);
    return true;
}

// The inventory a machine draws from / sends to: the cell behind it. A storage crate there means its whole network.
static int takeFromBehind(const Piece& p, int item) {
    v3 f = wallNormal(p.rot);
    int bx = p.x - (int)f.x, bz = p.z - (int)f.z;
    int i = pieceAtCell(bx, p.y, bz);
    if (i < 0) return 0;
    int sh = PIECES[pieces[i].def].shape;
    if (sh == SH_CRATE || sh == SH_TERMINAL) return storageTake(storageCrates(i), item, 1);
    if (sh != SH_CHEST && !machineSlots(sh)) return 0;
    auto& c = chests[chestKey(pieces[i])];
    for (auto& sl : c)
        if (sl.item == item) { if (--sl.count <= 0) sl = Slot{}; return 1; }
    return 0;
}
static int anyFromBehind(const Piece& p, bool placeable) {
    v3 f = wallNormal(p.rot);
    int bx = p.x - (int)f.x, bz = p.z - (int)f.z;
    int i = pieceAtCell(bx, p.y, bz);
    if (i < 0) return -1;
    int sh = PIECES[pieces[i].def].shape;
    auto ok = [&](int it) { return !placeable || (it < IT_COUNT && itemBlock(it) != B_AIR) || isPieceItem(it) || isSaplingItem(it) || it == IT_WHEAT_SEEDS; };
    if (sh == SH_CRATE || sh == SH_TERMINAL) {
        auto crates = storageCrates(i);
        for (auto& e : storageList(crates)) if (ok(e.first) && storageTake(crates, e.first, 1)) return e.first;
        return -1;
    }
    if (sh != SH_CHEST && !machineSlots(sh)) return -1;
    for (auto& sl : chests[chestKey(pieces[i])])
        if (sl.item >= 0 && ok(sl.item)) { int it = sl.item; if (--sl.count <= 0) sl = Slot{}; return it; }
    return -1;
}
static void giveBehind(const Piece& p, int item, int n, v3 at) {
    v3 f = wallNormal(p.rot);
    int bx = p.x - (int)f.x, bz = p.z - (int)f.z;
    int j = pieceAtCell(bx, p.y, bz);
    int left = n;
    if (j >= 0 && (PIECES[pieces[j].def].shape == SH_CRATE || PIECES[pieces[j].def].shape == SH_TERMINAL)) left = storageAdd(storageCrates(j), item, n);
    else left = insertAt(p.x, p.y, p.z, bx, p.y, bz, item, n);
    if (left) left = containerAdd(chests[chestKey(p)], item, left);
    if (left) dropItem(at, item, left);
}
static bool cellEmpty(int x, int y, int z) { return !solidAt(x, y, z) && pieceAtCell(x, y, z) < 0; }

// Put one thing into a world cell: a block (placeable item), or a piece with a facing. False if it can't go there.
static bool placeAt(int item, int x, int y, int z, int rot, int def = -1) {
    if (!cellEmpty(x, y, z)) return false;
    if (item < IT_COUNT && itemBlock(item) != B_AIR && def < 0) { W.setBlock(R, x, y, z, itemBlock(item)); return true; }
    Piece pc{};
    pc.x = x; pc.y = y; pc.z = z;
    pc.rot = (uint8_t)rot;
    if (def >= 0) pc.def = (uint8_t)def;
    else if (isPieceItem(item)) pc.def = (uint8_t)(item - ID_PIECE);
    else if (isSaplingItem(item)) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == SH_SAPLING) pc.def = (uint8_t)i; pc.rot = (uint8_t)(item - ID_SAPLING); }
    else if (item == IT_WHEAT_SEEDS) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == SH_CROP) pc.def = (uint8_t)i; pc.rot = 0; }
    else return false;
    PieceShape sh = PIECES[pc.def].shape;
    if ((sh == SH_SAPLING || sh == SH_CROP) && blockAt(x, y - 1, z) != B_GRASS && blockAt(x, y - 1, z) != B_DIRT) return false;
    pieces.push_back(pc);
    if (sh == SH_SAPLING || sh == SH_CROP) saplingAge[chestKey(pc)] = 0;
    if (sh == SH_CHEST) chests[chestKey(pc)] = std::vector<Slot>(CHEST_SLOTS);
    if (machineSlots(sh)) chests[chestKey(pc)] = std::vector<Slot>(machineSlots(sh));
    return true;
}

// One quarter turn of a blueprint's local (x, z): (x, z) -> (-z, x), matching wallNormal's order.
static void turn(int& x, int& z, int d) { for (int k = 0; k < (d & 3); k++) { int t = x; x = -z; z = t; } }

struct BpEntry { bool piece; int x, y, z, v, rot; std::vector<int> slots; };
static bool parseBlueprint(const std::string& s, int& sx, int& sy, int& sz, std::vector<BpEntry>& out) {
    out.clear();
    if (sscanf(s.c_str(), "BP1|%d,%d,%d|", &sx, &sy, &sz) != 3) return false;
    size_t p = s.find('|', 4);
    if (p == std::string::npos) return false;
    p++;
    while (p < s.size()) {
        size_t e = s.find(';', p);
        if (e == std::string::npos) e = s.size();
        std::string t = s.substr(p, e - p);
        p = e + 1;
        if (t.size() < 3) continue;
        BpEntry b{};
        b.piece = t[0] == 'P';
        std::vector<int> nums;
        for (size_t q = 2; q < t.size();) {
            size_t c = t.find(',', q);
            if (c == std::string::npos) c = t.size();
            nums.push_back(atoi(t.substr(q, c - q).c_str()));
            q = c + 1;
        }
        if (nums.size() < 4) continue;
        b.x = nums[0]; b.y = nums[1]; b.z = nums[2]; b.v = nums[3];
        if (b.piece) { if (nums.size() < 5) continue; b.rot = nums[4]; b.slots.assign(nums.begin() + 5, nums.end()); }
        out.push_back(b);
    }
    std::stable_sort(out.begin(), out.end(), [](const BpEntry& a, const BpEntry& b) { return a.y != b.y ? a.y < b.y : a.piece < b.piece; });  // bottom up, blocks before objects
    return true;
}

// Blueprint builder: builds its blueprint in front of it (centred like the quarry, turned to its facing), one
// thing every 0.25 s at full power, taking items from the container or storage behind it. Cells already holding
// the right thing are skipped; occupied cells are left alone (clear them first). Built builders, filters and
// templates get their settings copied, and a built builder gets the same blueprint (so blueprints can nest).
static std::unordered_map<int64_t, size_t> buildScan;
static void updateBuilder(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    auto& inv = chests[k];
    if (inv.empty()) inv.resize(1);
    if (inv[0].item < 0 || !isBlueprintItem(inv[0].item)) return;
    int bi = inv[0].item - ID_BLUEPRINT;
    if (bi >= (int)g_blueprints.size()) return;
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 0.25f) return;
    t = 0;
    static std::unordered_map<int, std::vector<BpEntry>> cache;
    static std::unordered_map<int, int> sizes[3];
    auto it = cache.find(bi);
    if (it == cache.end()) {
        int sx, sy, sz;
        std::vector<BpEntry> e;
        parseBlueprint(g_blueprints[bi], sx, sy, sz, e);
        sizes[0][bi] = sx; sizes[1][bi] = sy; sizes[2][bi] = sz;
        it = cache.emplace(bi, std::move(e)).first;
    }
    auto& ents = it->second;
    if (ents.empty()) return;
    int sx = sizes[0][bi];
    int d = ((p.rot & 3) - 2 + 4) & 3;  // local +z is the builder's forward
    size_t& s = buildScan[k];
    for (size_t tries = 0; tries < ents.size(); tries++) {
        const BpEntry& e = ents[s % ents.size()];
        s = (s + 1) % ents.size();
        int lx = e.x - sx / 2, lz = e.z + 1;
        turn(lx, lz, d);
        int x = p.x + lx, y = p.y + e.y, z = p.z + lz;
        if (!e.piece) {
            if (blockAt(x, y, z) == e.v) continue;
            if (!cellEmpty(x, y, z)) continue;
            int item = blockItem((uint8_t)e.v);
            if (item < 0 || itemBlock(item) == B_AIR) continue;
            if (!takeFromBehind(p, item)) continue;
            W.setBlock(R, x, y, z, itemBlock(item));
        } else {
            int j = pieceAtCell(x, y, z);
            if (j >= 0 && pieces[j].def == e.v) continue;
            if (!cellEmpty(x, y, z)) continue;
            Piece want{};
            want.def = (uint8_t)e.v;
            int rot = e.rot;
            if ((rot & 7) < 4) rot = (rot & ~3) | (((rot & 3) + d) & 3);  // turn the facing (rot 4 = standing torch stays)
            want.rot = (uint8_t)rot;
            int item = itemForPiece(want);
            if (!takeFromBehind(p, item)) continue;
            if (!placeAt(item, x, y, z, rot, e.v)) { giveBehind(p, item, 1, pieceOrigin(p) + v3{1, 2.3f, 1}); continue; }
            Piece& np = pieces.back();
            int sh = PIECES[np.def].shape;
            if (configShape(sh) && !e.slots.empty()) {  // settings: blueprints are copied freely; filter items come from stock
                auto& c = chests[chestKey(np)];
                if (c.size() < e.slots.size()) c.resize(e.slots.size());
                for (size_t q = 0; q < e.slots.size(); q++) {
                    int si = e.slots[q];
                    if (si == -2) si = inv[0].item;  // "this same blueprint"
                    if (si < 0) continue;
                    if (isBlueprintItem(si) || takeFromBehind(p, si)) c[q] = Slot{(int16_t)si, 1};
                }
            }
        }
        v3 c{(x + 0.5f) * VOX, (y + 0.5f) * VOX, (z + 0.5f) * VOX};
        tracers.push_back({pieceOrigin(p) + v3{1, 1.6f, 1}, c, {0.56f, 0.82f, 0.85f}, 0.2f, 0.2f, 0.04f});
        playAt(SFX_PLACE, c, 0.4f, 1.0f);
        return;
    }
}

// Constructor: places whatever comes first from the container (or storage) behind it into the cell in front,
// objects turned to face the way the constructor faces. Every 1 s at full power.
static void updateConstructor(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 1.0f) return;
    t = 0;
    int fx, fy, fz;
    frontOf(p, fx, fy, fz);
    if (!cellEmpty(fx, fy, fz)) return;
    int item = anyFromBehind(p, true);
    if (item < 0) return;
    if (!placeAt(item, fx, fy, fz, p.rot & 3)) giveBehind(p, item, 1, pieceOrigin(p) + v3{1, 2.3f, 1});
    else playAt(SFX_PLACE, v3{(fx + 0.5f) * VOX, (fy + 0.5f) * VOX, (fz + 0.5f) * VOX}, 0.4f, 1.0f);
}

// Collector: pulls items lying within 8 blocks into the container, pipe or storage behind it.
static void updateCollector(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 0.25f) return;
    t = 0;
    v3 c = pieceOrigin(p) + v3{1, 1, 1};
    for (size_t i = 0; i < drops.size(); i++) {
        Drop& d = drops[i];
        if (len(d.p - c) > 16.0f) continue;
        tracers.push_back({c, d.p, {0.56f, 0.82f, 0.85f}, 0.15f, 0.15f, 0.03f});
        int item = d.item, n = d.count;
        drops.erase(drops.begin() + i);
        giveBehind(p, item, n, c + v3{0, 1.3f, 0});
        return;  // one stack per tick
    }
}

// Clearing machine: empties a 5x5 area in front of it, from its own level up 8 blocks: blocks (logs, leaves,
// dirt, stone...), plants and water. What comes loose goes behind it. Objects (pieces) are never touched.
static std::unordered_map<int64_t, int> clearScan;
static void updateClearer(const Piece& p, float dt) {
    int64_t k = chestKey(p);
    float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
    float& t = workT[k];
    t += dt * pw;
    if (t < 0.25f) return;
    t = 0;
    v3 f = wallNormal(p.rot);
    int fx = (int)f.x, fz = (int)f.z;
    int& s = clearScan[k];
    const int TOTAL = 25 * 8;
    for (int tries = 0; tries < TOTAL; tries++, s = (s + 1) % TOTAL) {
        int layer = 7 - s / 25, cell = s % 25;  // top layer first so nothing is left hanging
        int lat = cell % 5 - 2, fwd = 1 + cell / 5;
        int x = p.x + fx * fwd - fz * lat, z = p.z + fz * fwd + fx * lat, y = p.y + layer;
        v3 c{(x + 0.5f) * VOX, (y + 0.5f) * VOX, (z + 0.5f) * VOX};
        if (pieceAtCell(x, y, z) >= 0) continue;
        uint8_t b = blockAt(x, y, z);
        if (b != B_AIR) {
            W.setBlock(R, x, y, z, B_AIR);
            int item = blockItem(b);
            if (isLeafBlock(b)) item = -1;
            if (item >= 0) giveBehind(p, item, 1, pieceOrigin(p) + v3{1, 2.3f, 1});
            burst(c, blockDustColor(b), 6, 3, 0.08f, 0.5f, true, 0.0f);
            tracers.push_back({pieceOrigin(p) + v3{1, 1.6f, 1}, c, {1.0f, 0.75f, 0.3f}, 0.2f, 0.2f, 0.04f});
            s = (s + 1) % TOTAL;
            return;
        }
        int pl = clearDecorAt(x, y, z);
        if (pl != -2) { if (pl >= 0) giveBehind(p, pl, 1, pieceOrigin(p) + v3{1, 2.3f, 1}); s = (s + 1) % TOTAL; return; }
        if (liquidAt(x, y, z) > 0) { setLiquid(x, y, z, 0); s = (s + 1) % TOTAL; return; }
    }
}

// ---------------- crops ----------------
// Wheat grows through four stages (rot 0..3), about a minute each, but only with water within 5 blocks.
static void updateCrops(float dt) {
    static float acc = 0;
    acc += dt;
    if (acc < 0.5f) return;
    for (auto& p : pieces) {
        if (PIECES[p.def].shape != SH_CROP || (p.rot & 3) == 3) continue;
        int64_t k = chestKey(p);
        bool wet = false;
        for (int dz = -5; dz <= 5 && !wet; dz++)
            for (int dx = -5; dx <= 5 && !wet; dx++)
                if (liquidAt(p.x + dx, p.y - 1, p.z + dz) > 0 || liquidAt(p.x + dx, p.y, p.z + dz) > 0) wet = true;
        if (!wet) continue;  // dry soil: the crop waits
        float& age = saplingAge[k];
        age += acc;
        float need = 55.0f + (hash3(p.x, p.y, p.z) % 200) / 10.0f;  // 55-75 s per stage
        if (age >= need) { age = 0; p.rot = (uint8_t)((p.rot & 3) + 1); }
    }
    acc = 0;
}

// ---------------- saplings ----------------
static void updateSaplings(float dt) {
    for (size_t i = 0; i < pieces.size(); i++) {
        const Piece p = pieces[i];
        if (PIECES[p.def].shape != SH_SAPLING) continue;
        int64_t k = chestKey(p);
        float& age = saplingAge[k];
        age += dt;
        float need = 90.0f + (hash3(p.x, p.y, p.z) % 600) / 10.0f;  // 1.5 - 2.5 minutes
        if (age < need) continue;
        static const int TYPES[SAPLING_KINDS] = {RES_OAK, RES_BIRCH, RES_PINE, RES_PALM};
        pieces.erase(pieces.begin() + i);
        saplingAge.erase(k);
        W.growTree(R, p.x, p.y, p.z, TYPES[p.rot & 3], hash3(p.x, p.z, p.y + 77));
        burst(pieceOrigin(p) + v3{1, 2, 1}, {0.3f, 0.7f, 0.25f}, 20, 3, 0.1f, 0.8f, false, 0.4f);
        playAt(SFX_HARVEST_WOOD, pieceOrigin(p), 0.6f, 1.3f);
        return;  // the pieces list changed; continue next frame
    }
}

// Exporters: a few times a second, take items matching the filter out of the storage network and push them
// into whatever sits in front (a container, or an item pipe that routes them on). What doesn't fit goes back.
static void updateExporters(float dt) {
    static float acc = 0;
    acc += dt;
    if (acc < 0.25f) return;
    acc = 0;
    for (size_t i = 0; i < pieces.size(); i++) {
        const Piece& p = pieces[i];
        if (PIECES[p.def].shape != SH_EXPORTER) continue;
        auto f = chests.find(chestKey(p));
        if (f == chests.end() || f->second.empty() || f->second[0].item < 0) continue;
        int item = f->second[0].item;
        int fx, fy, fz;
        frontOf(p, fx, fy, fz);
        if (pieceAtCell(fx, fy, fz) < 0) continue;
        std::vector<int64_t> crates = storageCrates((int)i);
        int got = storageTake(crates, item, 2);
        if (got <= 0) continue;
        int left = insertAt(p.x, p.y, p.z, fx, fy, fz, item, got);
        if (left > 0) storageAdd(crates, item, left);
    }
}
// Laser turrets: while powered, zap the nearest monster within 10 blocks that it can see (faster with full power).
static void updateTurrets(float dt) {
    for (auto& p : pieces) {
        if (PIECES[p.def].shape != SH_TURRET) continue;
        int64_t k = chestKey(p);
        float pw = powerLevel.count(k) ? powerLevel[k] : 0.0f;
        v3 head = pieceOrigin(p) + v3{1, 1.55f, 1};
        if (!g_turretAim.count(k)) g_turretAim[k] = {0, 0, -1};
        float& t = turretT[k];
        t += dt * pw;
        Mob* best = nullptr;
        float bd = 20.0f;  // 10 blocks
        for (auto& m : mobs) {
            if (!m.alive) continue;
            float d = len(m.center - head);
            if (d < bd && !losBlocked(head + norm(m.center - head) * 1.0f, m.center)) { bd = d; best = &m; }
        }
        bool bossTarget = boss.active && len(boss.center - head) < 20.0f && !best;
        v3 target = best ? best->center : bossTarget ? boss.center : v3{0, 0, 0};
        if (pw > 0 && (best || bossTarget)) {
            v3 want = norm(target - head);
            v3& aim = g_turretAim[k];
            aim = norm(aim + (want - aim) * std::min(1.0f, dt * 10.0f));
        }
        if (t < 0.5f) continue;
        t = 0;
        if (!best && !bossTarget) continue;
        v3 dir = norm(target - head);
        tracers.push_back({head + dir * 0.9f, target, {0.56f, 0.86f, 0.88f}, 0.12f, 0.12f, 0.05f});
        playAt(SFX_SHOOT, head, 0.45f, 1.4f);
        if (best) damageMob(*best, 9.0f, dir);
        else damageBoss(9.0f, dir);
    }
}

extern float g_cloudCover, g_overcast, g_rain;
void updateAutomation(float dt) {
    static float acc = 0;
    acc += dt;
    float day = (tod > 0.19f && tod < 0.81f) ? 1.0f : 0.0f;  // the sun is up 4:00-20:00
    // Clouds shade the panels: a clear sky gives full output, a heavy overcast or storm only a tenth.
    float cloud = clampf(std::max(g_overcast, (g_cloudCover - 0.3f) / 0.55f), 0.0f, 1.0f);
    day *= clampf(1.0f - 0.85f * cloud - 0.1f * g_rain, 0.1f, 1.0f);
    if (acc >= 0.25f) { updatePower(acc, day); acc = 0; }
    updateMachines(dt);
    updateTurrets(dt);
    updateExporters(dt);
    updateCrops(dt);
    updateSaplings(dt);
}
