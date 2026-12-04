// Felling. After a log is broken, the logs it held up (everything joined to it above, through other logs, that no
// longer rests on the ground) come down at once: their wood drops at the cut (with the axe, as for one log), and the
// crown's leaves fall with them, giving a few saplings and sticks. Carry shears and more saplings are saved. A wide
// trunk stands until every log across it is cut; built log walls that stand on something are left alone.
#include "bryce.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
struct P { int x, y, z; };
uint32_t g_rng = 0x2545F491u;
float rnd() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng & 0xFFFFFF) / 16777216.0f; }
}

void treeFell(int x, int y, int z, BlockId cut) {
    (void)cut;
    const int MAXLOGS = 1500, RH = 14;
    std::unordered_set<int64_t> logs;
    std::vector<P> list, todo;
    // start from the logs touching the cut at its level or above (the stump below stays)
    for (int dy = 0; dy <= 1; dy++)
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                int ax = x + dx, ay = y + dy, az = z + dz;
                if (isLog(W.get(ax, ay, az)) && logs.insert(blockKey(ax, ay, az)).second) todo.push_back({ax, ay, az});
            }
    while (!todo.empty()) {
        P p = todo.back(); todo.pop_back();
        list.push_back(p);
        if ((int)list.size() > MAXLOGS) return;  // (too big to be a tree)
        for (int dy = -1; dy <= 1; dy++)
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++) {
                    int ax = p.x + dx, ay = p.y + dy, az = p.z + dz;
                    if (std::abs(ax - x) > RH || std::abs(az - z) > RH || ay < y - 3) continue;
                    if (!isLog(W.get(ax, ay, az))) continue;
                    if (logs.insert(blockKey(ax, ay, az)).second) todo.push_back({ax, ay, az});
                }
    }
    if (list.empty()) return;
    // still standing: some log rests on firm ground (or on a log that isn't part of it, as across a wide trunk)
    for (auto& p : list) {
        BlockId u = W.get(p.x, p.y - 1, p.z);
        if (solidBlock(u) && !isLeaves(u) && !logs.count(blockKey(p.x, p.y - 1, p.z))) return;
    }
    // The crown: leaves joined to the felled logs, out to 6 blocks, unless another tree's log is nearer than 5.
    int x0 = x, x1 = x, y0 = y, y1 = y, z0 = z, z1 = z;
    for (auto& p : list) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
    std::vector<P> others;
    for (int yy = y0 - 6; yy <= y1 + 6; yy++)
        for (int zz = z0 - 9; zz <= z1 + 9; zz++)
            for (int xx = x0 - 9; xx <= x1 + 9; xx++)
                if (isLog(W.get(xx, yy, zz)) && !logs.count(blockKey(xx, yy, zz)) && !(xx == x && zz == z && yy < y)) others.push_back({xx, yy, zz});
    std::unordered_map<int64_t, int> dist;
    std::vector<P> leaves, q = list;
    for (auto& p : list) dist[blockKey(p.x, p.y, p.z)] = 0;
    static const int D6[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (size_t i = 0; i < q.size() && leaves.size() < 4000; i++) {
        P p = q[i];
        int d = dist[blockKey(p.x, p.y, p.z)];
        if (d >= 6) continue;
        for (auto& o : D6) {
            int ax = p.x + o[0], ay = p.y + o[1], az = p.z + o[2];
            int64_t k = blockKey(ax, ay, az);
            if (dist.count(k) || !isLeaves(W.get(ax, ay, az))) continue;
            dist[k] = d + 1;
            bool held = false;
            for (auto& r : others)
                if (std::abs(r.x - ax) <= 4 && std::abs(r.y - ay) <= 4 && std::abs(r.z - az) <= 4) { held = true; break; }
            if (held) continue;
            leaves.push_back({ax, ay, az});
            q.push_back({ax, ay, az});
        }
    }
    // Down it comes.
    dv3 at = blockCentre(x, y, z);
    bool wood = canHarvest(heldItem(), W.get(list[0].x, list[0].y, list[0].z));
    std::unordered_map<int, int> got;
    for (auto& p : list) {
        BlockId b = W.get(p.x, p.y, p.z);
        W.set(p.x, p.y, p.z, B_AIR);
        if (wood && BLOCKS[b].drop >= 0) got[BLOCKS[b].drop] += std::max(1, (int)BLOCKS[b].dropN);
    }
    bool shears = PK.count(IT_SHEARS) > 0;
    float sapP = shears ? 0.12f : 0.05f;
    int sapCap = shears ? 6 : 3, stickCap = 6, saps = 0, sticks = 0;
    g_rng ^= (uint32_t)(x * 73856093 ^ y * 19349663 ^ z * 83492791) ^ (uint32_t)(g_time * 13);
    if (!g_rng) g_rng = 1;
    for (auto& p : leaves) {
        BlockId b = W.get(p.x, p.y, p.z);
        W.set(p.x, p.y, p.z, B_AIR);
        BlockId sap = Gen::leafSapling(b);
        if (sap && saps < sapCap && rnd() < sapP) { got[blockItem(sap)]++; saps++; }
        else if (sticks < stickCap && rnd() < 0.08f) { got[IT_STICK]++; sticks++; }
    }
    for (auto& kv : got) giveOrDrop(kv.first, kv.second, at);
    if (toolKind(heldItem()) == TOOL_AXE) wearHeld(std::min(8, (int)list.size() / 4));
    sndAt(SND_BREAK, blockCentre(x, y + 2, z), 1.0f, 0.55f);
    sndAt(SND_BREAK, blockCentre(x, y + 4, z), 0.8f, 0.7f, 0.25f);
    if (list.size() >= 3) say(wood ? "Timber! The tree comes down." : "The tree comes down, but without an axe you get no wood from it.");
}
