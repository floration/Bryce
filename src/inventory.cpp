// Slot-based backpack, storage chests and items dropped on the ground.
#include "game.h"
#include <cstring>
#include <algorithm>

std::vector<Slot> pack(HOTBAR + 24);  // slots 0-9 are the hotbar
int packSize = HOTBAR + 24;
std::unordered_map<int64_t, std::vector<Slot>> chests;
std::vector<Drop> drops;

int stackMax(int item) {
    if (isToolItem(item) || isBlueprintItem(item)) return 1;
    if (isDocItem(item) || item == IT_FORMER) return 1;  // every notebook, page and book is its own
    if (item == IT_POT_WET || item == IT_POT_LEATHER || item == IT_POT_DRY || item == IT_POT) return 8;
    if (item == IT_POT_WATER) return 4;
    if (item == IT_SHARDS || item == IT_PAPER) return 64;
    if (isPlantItem(item)) return 64;
    if (isArmorItem(item) || isTrinketItem(item)) return 1;
    if (isSaplingItem(item)) return 64;
    if (isPieceItem(item)) {
        PieceShape sh = PIECES[item - ID_PIECE].shape;
        return sh == SH_SLAB || sh == SH_STAIRS || sh == SH_WIRE || sh == SH_FENCE || sh == SH_STONEWALL ? 99 : 16;
    }
    switch (item) {
    case IT_SAND: case IT_PLANKS: case IT_BRICKS: case IT_COBBLE: case IT_SMOOTH_STONE: case IT_CLAY: case IT_GLASS: case IT_GRAVEL: case IT_RED_BRICKS: return 99;
    case IT_STICK: case IT_BONE: case IT_BONEMEAL: case IT_RAW_MEAT: case IT_COOKED_MEAT: case IT_LEATHER: return 64;
    case IT_BONE_BLOCK: case IT_COPPER_BLOCK: case IT_IRON_BLOCK: case IT_GOLD_BLOCK: case IT_CRYSTAL_BLOCK: case IT_RUBY_BLOCK: return 99;
    case IT_BUCKET: case IT_WATER_BUCKET: return 1;
    case IT_RAW_COPPER: case IT_RAW_IRON: case IT_RAW_GOLD: return 50;
    case IT_WOOD: case IT_STONE: case IT_DIRT: case IT_BIRCH_LOG: case IT_REDWOOD_LOG: case IT_PALM_LOG: case IT_RED_SAND: return 99;
    case IT_COPPER: case IT_IRON: case IT_GOLD: case IT_GEL: return 50;
    default: return 30;  // gems, berries
    }
}

std::vector<Slot> equip(EQUIP_ARMOR + EQUIP_BELT);
float armorHp() {
    static const float TIER_HP[6] = {0, 20, 45, 80, 130, 30}, PART[4] = {0.2f, 0.4f, 0.25f, 0.15f};
    float hp = 0;
    for (int i = 0; i < EQUIP_ARMOR; i++)
        if (isArmorItem(equip[i].item)) hp += TIER_HP[(equip[i].item - ID_ARMOR) / 4 + 1] * PART[armorPart(equip[i].item)];
    return hp;
}
bool hasTrinket(int t) {
    for (int i = EQUIP_ARMOR; i < EQUIP_ARMOR + EQUIP_BELT; i++) if (equip[i].item == ID_TRINKET + t) return true;
    return false;
}
void syncEquip() {
    G.sprintBoots = hasTrinket(TR_SPRINT);
    G.jumpBoots = hasTrinket(TR_JUMP);
    G.dashBoots = hasTrinket(TR_DASH);
    if (P.hp > P.maxHp()) P.hp = P.maxHp();
}
void syncInv() {
    syncEquip();
    for (int i = 0; i < IT_COUNT; i++) inv[i] = 0;
    for (auto& s : pack)
        if (s.item >= 0 && s.item < IT_COUNT) inv[s.item] += s.count;
}

void setPackSize(int n) {
    packSize = n;
    if ((int)pack.size() < n) pack.resize(n);
}

int containerAdd(std::vector<Slot>& c, int item, int n) {
    int mx = stackMax(item);
    for (auto& s : c)  // top up existing stacks first
        if (n > 0 && s.item == item && s.count < mx) {
            int k = std::min(n, mx - s.count);
            s.count += k;
            n -= k;
        }
    for (auto& s : c)
        if (n > 0 && s.item < 0) {
            int k = std::min(n, mx);
            s.item = (int16_t)item;
            s.count = (int16_t)k;
            n -= k;
        }
    return n;
}

int packAdd(int item, int n) {
    int left = containerAdd(pack, item, n);
    syncInv();
    return left;
}

bool packRemove(int item, int n) {
    if (item < 0 || item >= IT_COUNT || inv[item] < n) return false;
    for (int i = (int)pack.size() - 1; i >= 0 && n > 0; i--) {  // take from the last stacks first
        Slot& s = pack[i];
        if (s.item != item) continue;
        int k = std::min(n, (int)s.count);
        s.count -= k;
        n -= k;
        if (s.count <= 0) s = Slot{};
    }
    syncInv();
    return true;
}

int packFreeSlots() {
    int n = 0;
    for (auto& s : pack) n += s.item < 0;
    return n;
}
static bool packRoom(int item) {
    if (packFreeSlots() > 0) return true;
    for (auto& s : pack) if (s.item == item && s.count < stackMax(item)) return true;
    return false;
}
bool takeHeld(int n) {
    if (slot < 0 || slot >= HOTBAR) return false;
    Slot& s = pack[slot];
    if (s.item < 0 || s.count < n) return false;
    s.count = (int16_t)(s.count - n);
    if (s.count <= 0) s = Slot{};
    syncInv();
    return true;
}

void dropItem(v3 p, int item, int count) {
    while (count > 0) {
        int k = std::min(count, stackMax(item));
        Drop d{};
        d.p = p + v3{rng.range(-0.5f, 0.5f), 1.0f, rng.range(-0.5f, 0.5f)};
        d.v = {rng.range(-2, 2), 4, rng.range(-2, 2)};
        d.item = item;
        d.count = k;
        d.t = 0;
        drops.push_back(d);
        count -= k;
    }
}

void updateDrops(float dt) {
    for (auto& d : drops) {
        d.t += dt;
        v3 to = P.pos + v3{0, PLAYER_MID, 0} - d.p;
        float dist = len(to);
        bool canTake = !dead && d.t > 0.8f && packRoom(d.item);
        float pull = hasTrinket(TR_MAGNET) ? 14.0f : 4.5f;
        if (canTake && dist < pull) {  // drift toward the player once they're close
            d.v = d.v * std::exp(-dt * 6.0f) + to * (dt * 40.0f / std::max(dist, 0.5f));
        } else {
            d.v.y -= 20.0f * dt;
            d.v.x *= std::exp(-dt * 3.0f);
            d.v.z *= std::exp(-dt * 3.0f);
        }
        d.p += d.v * dt;
        float g = groundBelow(d.p.x, d.p.y + 0.4f, d.p.z) + 0.35f;  // the floor under it (caves, under roofs), not the column top
        if (d.p.y < g) { d.p.y = g; d.v.y = 0; }
        if (canTake && dist < 1.8f) {
            int left = packAdd(d.item, d.count);
            if (left < d.count) {
                char b[64];
                snprintf(b, sizeof b, "+%d %s", d.count - left, itemName(d.item));
                msg(b, itemColor(d.item));
                audio::play(SFX_PICKUP, 0.6f, 1.1f);
            }
            d.count = left;
        }
    }
    drops.erase(std::remove_if(drops.begin(), drops.end(), [](const Drop& d) { return d.count <= 0 || d.t > 600; }), drops.end());
}

int64_t chestKey(const Piece& p) { return ((int64_t)(p.x & 0xfffff) << 40) ^ ((int64_t)(p.y & 0xfffff) << 20) ^ (int64_t)(p.z & 0xfffff); }

// Stack held on the mouse cursor in the inventory screen.
Slot cursorSlot;
void returnCursor() {
    if (cursorSlot.item < 0) return;
    int left = packAdd(cursorSlot.item, cursorSlot.count);
    if (left > 0) dropItem(P.pos, cursorSlot.item, left);
    cursorSlot = Slot{};
}

// Crafting grid shown in the inventory screen (2x2 by hand, 3x3 at a crafting table or bench).
std::vector<Slot> craftGrid(9);
int craftN = 2;
void returnCraftGrid() {
    for (auto& s : craftGrid)
        if (s.item >= 0) {
            int left = packAdd(s.item, s.count);
            if (left > 0) dropItem(P.pos, s.item, left);
            s = Slot{};
        }
}

// ---------------- furnaces ----------------
std::unordered_map<int64_t, FurnaceState> furnaces;
int64_t openFurnaceKey = -1;
int smeltResult(int item) {
    switch (item) {
    case IT_RAW_COPPER: return IT_COPPER;
    case IT_RAW_IRON: return IT_IRON;
    case IT_RAW_GOLD: return IT_GOLD;
    case IT_COBBLE: return IT_STONE;        // cobblestone -> stone
    case IT_STONE: return IT_SMOOTH_STONE;  // stone -> smooth stone
    case IT_CLAY: return IT_RED_BRICKS;     // clay -> bricks
    case IT_SAND: case IT_RED_SAND: return IT_GLASS;  // sand -> glass
    case IT_RAW_MEAT: return IT_COOKED_MEAT;  // cook meat
    case IT_RAW_FISH: return IT_COOKED_FISH;
    default: return -1;
    }
}
float fuelTime(int item) {
    if (isLogItem(item)) return 15.0f;   // a log smelts 5 items
    if (item == IT_PLANKS) return 4.5f;  // a plank smelts 1.5
    if (item == IT_STICK) return 2.25f;
    if (item == IT_SMOKED_WOOD) return 10.0f;
    if (item == IT_LAVA_BUCKET) return 15.0f * 100.0f;  // a bucket of lava burns as long as 100 logs
    return 0;
}
// Furnaces keep working while you're away: burn fuel while there is something to smelt.
void updateFurnaces(float dt) {
    const float SMELT = 3.0f;  // seconds per item
    for (auto& kv : furnaces) {
        FurnaceState& f = kv.second;
        int res = f.in.item >= 0 ? smeltResult(f.in.item) : -1;
        bool room = res >= 0 && (f.out.item < 0 || (f.out.item == res && f.out.count < stackMax(res)));
        if (f.burn <= 0 && room && f.fuel.item >= 0 && fuelTime(f.fuel.item) > 0) {  // light the next piece of fuel
            f.burnMax = f.burn = fuelTime(f.fuel.item);
            bool lava = f.fuel.item == IT_LAVA_BUCKET;
            if (--f.fuel.count <= 0) f.fuel = Slot{};
            if (lava) { if (f.fuel.item < 0) f.fuel = Slot{IT_BUCKET, 1}; else dropItem(P.pos, IT_BUCKET, 1); }  // the bucket comes back
        }
        if (f.burn > 0) {
            f.burn -= dt;
            if (room) {
                f.prog += dt;
                if (f.prog >= SMELT) {
                    f.prog = 0;
                    if (--f.in.count <= 0) f.in = Slot{};
                    if (f.out.item < 0) { f.out.item = (int16_t)res; f.out.count = 0; }
                    f.out.count++;
                }
            } else f.prog = 0;
        } else f.prog = std::max(0.0f, f.prog - dt * 2);
    }
}
