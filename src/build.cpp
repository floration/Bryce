// Building blocks in the world: placing them turned to the player (stairs, doors, gates, ladders, slabs top or
// bottom and two slabs joining into a block), opening doors and gates, the workbench, and doors going as a pair.
#include "bryce.h"
#include <algorithm>
#include <cmath>

static const int DX[4] = {0, 1, 0, -1}, DZ[4] = {-1, 0, 1, 0};  // facings: -z, +x, +z, -x

// The way the player looks, as a facing.
static int playerFacing() {
    double fx = g_fwd.x, fz = g_fwd.z;
    if (std::fabs(fx) > std::fabs(fz)) return fx > 0 ? 1 : 3;
    return fz < 0 ? 0 : 2;
}
// Where in its cell (0..1, up) the aim hits the face it hits.
static double hitHeight(int x, int y, int z, int nx, int ny, int nz) {
    double t = -1;
    if (nx) t = ((x + (nx > 0 ? 1.0 : 0.0)) - g_eye.x) / g_fwd.x;
    else if (nz) t = ((z + (nz > 0 ? 1.0 : 0.0)) - g_eye.z) / g_fwd.z;
    else return ny > 0 ? 1.0 : 0.0;
    double hy = g_eye.y + g_fwd.y * t;
    return std::min(1.0, std::max(0.0, hy - y));
}
static bool freeCell(int x, int y, int z) {
    BlockId c = W.get(x, y, z);
    return (c == B_AIR || isLiquid(c) || isCover(c)) && y > YFLOOR && y < YMAX && inWorld(x, z);
}
// Whether a block put at (x, y, z) would be inside the player.
static bool hitsPlayer(int x, int y, int z, BlockId b) {
    dv3 mn{PL.pos.x - P_W / 2, PL.pos.y, PL.pos.z - P_W / 2}, mx{PL.pos.x + P_W / 2, PL.pos.y + P_H, PL.pos.z + P_W / 2};
    PBox bx[8];
    int n = BLOCKS[b].shape == SH_CUBE ? (bx[0] = PBox{0, 0, 0, 1, 1, 1, 0, 0}, 1)
                                       : partBoxes(b, [&](int dx, int dz) { return W.get(x + dx, y, z + dz); }, true, bx);
    for (int i = 0; i < n; i++)
        if (x + bx[i].x0 < mx.x && x + bx[i].x1 > mn.x && y + bx[i].y0 < mx.y && y + std::min(1.0f, bx[i].y1) > mn.y && z + bx[i].z0 < mx.z && z + bx[i].z1 > mn.z) return true;
    return false;
}
static void put(int x, int y, int z, BlockId b) {
    BlockId cur = W.get(x, y, z);
    if (isCover(cur) && BLOCKS[cur].drop >= 0) giveOrDrop(BLOCKS[cur].drop, BLOCKS[cur].dropN, blockCentre(x, y, z));
    W.set(x, y, z, b);
    sndAt(SND_PLACE, blockCentre(x, y, z), 0.7f, 0.9f + 0.2f * (float)((x * 7 + z * 3) & 3) / 3);
}

bool buildPlace(int item, int x, int y, int z, int nx, int ny, int nz) {
    BlockId b0 = buildItemBlock(item);
    if (!b0) return false;
    BlockId aimed = W.get(x, y, z);
    int px = x + nx, py = y + ny, pz = z + nz;
    if (isCover(aimed)) { px = x; py = y; pz = z; }
    double hh = hitHeight(x, y, z, nx, ny, nz);
    int f = playerFacing();
    int mat = buildItemMat(item), kind = buildItemKind(item);
    // A slab onto the matching half of the same slab makes a whole block.
    if (kind == SK_SLAB) {
        BlockId whole = BUILD_MAT[mat].cube;
        if ((aimed == shapedBlock(mat, F_SLAB) && ny > 0) || (aimed == shapedBlock(mat, F_SLAB_TOP) && ny < 0)) {
            if (hitsPlayer(x, y, z, whole)) return false;
            put(x, y, z, whole);
            return true;
        }
        BlockId there = W.get(px, py, pz);
        if (there == shapedBlock(mat, F_SLAB) || there == shapedBlock(mat, F_SLAB_TOP)) {
            if (hitsPlayer(px, py, pz, whole)) return false;
            put(px, py, pz, whole);
            return true;
        }
    }
    if (!freeCell(px, py, pz)) return false;
    BlockId b = b0;
    bool upper = ny < 0 || (ny == 0 && hh > 0.5);  // aimed at a ceiling or the top half of a side
    if (kind == SK_SLAB) b = shapedBlock(mat, upper ? F_SLAB_TOP : F_SLAB);
    else if (kind == SK_STAIRS) b = shapedBlock(mat, (upper ? F_STAIRS_TOP : F_STAIRS) + f);
    else if (kind == SK_GATE) b = shapedBlock(mat, F_GATE + ((f & 1) ? 1 : 0));  // across the way you look
    else if (item == IT_LADDER) {
        if (ny != 0) { say("A ladder hangs on the side of a block.", false); return false; }
        int wall = nx > 0 ? 3 : nx < 0 ? 1 : nz > 0 ? 0 : 2;  // the aimed block is on that side of the new cell
        b = (BlockId)(B_LADDER0 + wall);
    } else if (item == IT_TORCH) {
        if (!solidBlock(W.get(px, py - 1, pz))) { say("A torch stands on top of a block.", false); return false; }
    } else if (item == IT_LANTERN) {
        if (!solidBlock(W.get(px, py - 1, pz))) { say("A lantern stands on top of a block.", false); return false; }
    } else if (item == IT_TRAPDOOR) {
        // hinged on the block it was put against, or on the far side when put on a floor or under a ceiling
        int hinge = nx > 0 ? 3 : nx < 0 ? 1 : nz > 0 ? 0 : nz < 0 ? 2 : f;
        b = (BlockId)(B_TRAP0 + (upper ? 8 : 0) + hinge);
    } else if (item == IT_DOOR) {
        if (!freeCell(px, py + 1, pz)) { say("A door needs two blocks of room.", false); return false; }
        if (!solidBlock(W.get(px, py - 1, pz))) { say("A door needs solid ground under it.", false); return false; }
        BlockId lo = (BlockId)(B_DOOR0 + f), hi = (BlockId)(B_DOOR0 + 8 + f);
        if (hitsPlayer(px, py, pz, lo) || hitsPlayer(px, py + 1, pz, hi)) return false;
        put(px, py, pz, lo);
        W.set(px, py + 1, pz, hi);
        return true;
    }
    if (hitsPlayer(px, py, pz, b)) return false;
    put(px, py, pz, b);
    return true;
}

// Right click on a built piece: doors and gates open and shut, the workbench opens.
bool buildUse(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    if (b == B_WORKBENCH) { g_benchKey = blockKey(x, y, z); g_screen = SCR_BENCH; return true; }
    if (isDoor(b)) {
        int s = b - B_DOOR0;
        int other = s >= 8 ? y - 1 : y + 1;
        BlockId nb = (BlockId)(b ^ 4);
        // (shutting it on yourself is not allowed)
        if (hitsPlayer(x, y, z, nb)) return true;
        W.set(x, y, z, nb);
        if (isDoor(W.get(x, other, z))) W.set(x, other, z, (BlockId)(W.get(x, other, z) ^ 4));
        sndAt(SND_PLACE, blockCentre(x, y, z), 0.6f, (s & 4) ? 0.8f : 1.1f);
        return true;
    }
    if (isTrapdoor(b)) {
        BlockId nb = (BlockId)(b ^ 4);
        if (hitsPlayer(x, y, z, nb)) return true;
        W.set(x, y, z, nb);
        sndAt(SND_PLACE, blockCentre(x, y, z), 0.6f, ((b - B_TRAP0) & 4) ? 0.8f : 1.1f);
        return true;
    }
    if (isContainer(b)) {
        int64_t k = blockKey(x, y, z);
        auto& st = g_store[k];
        if ((int)st.size() < containerSlots(b)) st.resize(containerSlots(b));
        g_openKey = k;
        g_openBlock = b;
        g_screen = SCR_STATION;
        return true;
    }
    if (isGate(b)) {
        int g = shapeForm(b) - F_GATE;
        BlockId nb = shapedBlock(shapeMat(b), F_GATE + (g ^ 2));
        if (hitsPlayer(x, y, z, nb)) return true;
        W.set(x, y, z, nb);
        sndAt(SND_PLACE, blockCentre(x, y, z), 0.6f, (g & 2) ? 0.8f : 1.1f);
        return true;
    }
    return false;
}

// After a built piece is broken: a door goes as a pair (the broken half dropped the door).
void buildBroken(int x, int y, int z, BlockId b) {
    if (isContainer(b)) {  // what was inside spills out
        int64_t k = blockKey(x, y, z);
        auto st = g_store.find(k);
        if (st != g_store.end()) { giveOrDrop(st->second, blockCentre(x, y, z)); g_store.erase(st); }
        if (g_openKey == k) { g_openKey = -1; if (g_screen == SCR_STATION) g_screen = SCR_NONE; }
        return;
    }
    if (!isDoor(b)) return;
    int other = (b - B_DOOR0) >= 8 ? y - 1 : y + 1;
    if (isDoor(W.get(x, other, z))) W.set(x, other, z, B_AIR);
}

// ---------------- the workbench ----------------
int64_t g_benchKey = -1;
int g_benchInput = -1;  // the item chosen to work, -1 none

static bool hasToolKind(int kind) {
    if (kind == TOOL_NONE) return true;
    for (auto& s : PK.s) if (s.item >= 0 && toolKind(s.item) == kind) return true;
    return false;
}
const char* benchBlocked(const BenchOpt& o) {
    if (o.tool == TOOL_SAW_ITEM) { if (PK.count(IT_SAW) < 1) return "Needs a saw"; }
    else if (!hasToolKind(o.tool)) return o.tool == TOOL_HAMMER ? "Needs a stone hammer" : o.tool == TOOL_AXE ? "Needs a stone axe" : "Needs a flint knife";
    if (PK.count(o.inItem) < o.inN || (o.in2 >= 0 && PK.count(o.in2) < o.in2N)) return "Missing materials";
    Pack t = PK;
    t.remove(o.inItem, o.inN);
    if (o.in2 >= 0) t.remove(o.in2, o.in2N);
    if (t.room(o.out) < o.outN) return "No room in your pack";
    return nullptr;
}
bool benchMake(const BenchOpt& o) {
    if (benchBlocked(o)) return false;
    PK.remove(o.inItem, o.inN);
    if (o.in2 >= 0) PK.remove(o.in2, o.in2N);
    if (o.tool == TOOL_SAW_ITEM)  // (the saw wears with each log)
        for (auto& s : PK.s)
            if (s.item == IT_SAW) {
                if (++s.wear >= fieldToolLife(IT_SAW)) { say("Your saw breaks.", false); s = Slot{}; }
                break;
            }
    PK.add(o.out, o.outN);
    say(std::string("Made ") + (o.outN > 1 ? std::to_string(o.outN) + " " : "") + itemName(o.out) + ".");
    sndAt(SND_PLACE, g_eye, 0.5f, 1.2f);
    return true;
}
