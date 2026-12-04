// Saving: one file next to the exe. A fresh format for the rebuilt game ("BRYR"); older Bryce saves are not read.
#include "bryce.h"
#include "content.h"
#include <cstring>

static const uint32_t MAGIC = 0x52595242;  // "BRYR"
static const uint32_t VERSION = 6;  // 6: the survival needs (v78; no older saves are read)  // 2: the tall world (Y -3071..+1024, sea at 0); 3: positions in doubles (the 2M-block world); 4: 2-byte block ids; 5: the creatures around the player

template <class T> static void put(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool get(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
// A position: doubles from version 3, floats before.
static bool getPos(FILE* f, dv3& p, uint32_t ver) {
    if (ver >= 3) return get(f, p);
    v3 q;
    if (!get(f, q)) return false;
    p = q;
    return true;
}

static std::string savePath() { return g_worldDir + "world.sav"; }  // (each world in its own folder: menu.cpp)

bool saveGame() {
    if (g_smoke || g_worldDir.empty()) return false;  // (the title screen's backdrop is never saved)
    std::string tmp = savePath() + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    put(f, MAGIC); put(f, VERSION);
    put(f, W.gen.seed); put(f, g_time); put(f, g_tod); put(f, g_rain);
    put(f, PL.pos); put(f, PL.yaw); put(f, PL.pitch); put(f, PL.hp); put(f, PL.sel);
    surv::save(f, g_surv);
    put(f, (uint8_t)g_hasDeathPos); put(f, g_deathPos);
    {   // the pack, with whatever is in the crafting grid put back in it (v101)
        Pack t = PK;
        for (auto& g : g_grid) if (g.item >= 0) addSlot(t.s, PACK, g);
        for (auto& s : t.s) put(f, s);
        put(f, t.cursor);
    }
    put(f, (uint32_t)g_drops.size());
    for (auto& d : g_drops) { put(f, d.p); put(f, d.item); put(f, d.count); put(f, d.wear); }
    put(f, (uint32_t)g_store.size());
    for (auto& kv : g_store) {
        put(f, kv.first); put(f, (uint32_t)kv.second.size());
        for (auto& s : kv.second) put(f, s);
    }
    put(f, (uint32_t)g_facing.size());
    for (auto& kv : g_facing) { put(f, kv.first); put(f, kv.second); }
    pot::save(f, g_pot);
    W.save(f);
    mobsSave(f);
    firesSave(f);
    put(f, (uint8_t)g_hasBed); put(f, g_bedPos);  // (v82: your bed, the respawn point)
    smeltersSave(f);
    armorSave(f);
    farmSave(f);  // (phase 8: crops and saplings growing)
    mapSave(f);   // (v99: the paper map and pins)
    beaconsSave(f);  // (v92: nav towers and GPS)
    fluidsSave(f);   // (v95: flowing water and lava)
    knownSave(f);    // (v101: what you have come across, for the recipe lists)
    contentSave(f);  // (the tech tree's PROCESS stations, content.h)
    habitatSave(f);  // (v107: habitat posts)
    miningSave(f);   // (v111: ventilation fans)
    ruinsSave(f);    // (v112: the ruins built, found and quieted)
    bool ok = !ferror(f);
    fclose(f);
    if (!ok) return false;
    MoveFileExA(tmp.c_str(), savePath().c_str(), MOVEFILE_REPLACE_EXISTING);
    worldSaved();
    return true;
}

bool loadGame() {
    if (g_worldDir.empty()) return false;
    FILE* f = fopen(savePath().c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0, ver = 0, seed = 0;
    bool ok = get(f, magic) && magic == MAGIC && get(f, ver) && ver == VERSION && get(f, seed);
    if (ok) {
        newWorld(seed, false);
        ok = get(f, g_time) && get(f, g_tod) && get(f, g_rain) && getPos(f, PL.pos, ver) && get(f, PL.yaw) && get(f, PL.pitch) && get(f, PL.hp) && get(f, PL.sel);
        uint8_t hd = 0;
        ok = ok && surv::load(f, g_surv) && get(f, hd) && get(f, g_deathPos);
        g_hasDeathPos = hd != 0;
        for (auto& s : PK.s) ok = ok && get(f, s);
        ok = ok && get(f, PK.cursor);
        uint32_t n = 0;
        ok = ok && get(f, n) && n < 100000;
        for (uint32_t i = 0; ok && i < n; i++) {
            Drop d{};
            ok = getPos(f, d.p, ver) && get(f, d.item) && get(f, d.count) && get(f, d.wear);
            g_drops.push_back(d);
        }
        ok = ok && get(f, n) && n < 1000000;
        for (uint32_t i = 0; ok && i < n; i++) {
            int64_t k; uint32_t m = 0;
            ok = get(f, k) && get(f, m) && m < 4096;
            std::vector<Slot> v(ok ? m : 0);
            for (auto& s : v) ok = ok && get(f, s);
            if (ok) g_store[k] = v;
        }
        ok = ok && get(f, n) && n < 1000000;
        for (uint32_t i = 0; ok && i < n; i++) {
            int64_t k; uint8_t v;
            ok = get(f, k) && get(f, v);
            if (ok) g_facing[k] = v;
        }
        ok = ok && pot::load(f, g_pot) && W.load(f, ver);
        if (ok && ver >= 5 && !mobsLoad(f)) { mobsClear(); logf("world.sav: the creatures could not be read (the world is fine)\n"); }
        else if (ok && !firesLoad(f)) { g_fires.clear(); logf("world.sav: no campfires saved (older v78 save)\n"); }
        else if (ok) {  // (v82 on: your bed)
            uint8_t hb = 0;
            if (get(f, hb) && get(f, g_bedPos)) {
                g_hasBed = hb != 0 && isBed(W.get(g_bedPos[0], g_bedPos[1], g_bedPos[2]));
                // each later part only if the one before it was there (older saves stop early)
                if (!smeltersLoad(f)) g_smelters.clear();  // (v84 on)
                else if (!armorLoad(f)) {}                 // (v85 on: armour)
                else if (!farmLoad(f)) farmClear();        // (v87 on: crops)
                else if (!mapLoad(f)) mapClear();          // (v99 on: the paper map)
                else if (!beaconsLoad(f)) {}               // (v92 on: nav towers)
                else if (!fluidsLoad(f)) {}                // (v95 on: flowing liquids)
                else if (!knownLoad(f)) {}                 // (v101 on: what you have come across)
                else if (!contentLoad(f)) contentClear();  // (v102 on: the tech tree's stations)
                else if (!habitatLoad(f)) habitatClear();  // (v107 on: habitat posts)
                else if (!miningLoad(f)) {}                // (v111 on: ventilation fans)
                else if (!ruinsLoad(f)) ruinsClear();      // (v112 on: ruins)
            }
        }
        PL.fallFrom = PL.pos.y;
        PL.sel = std::max(0, std::min(HOTBAR - 1, PL.sel));
        if (PL.hp <= 0) PL.hp = 100;
    }
    fclose(f);
    if (!ok) { logf("world.sav could not be read; starting a new world\n"); return false; }
    logf("loaded world.sav (seed %u, %zu edited chunks)\n", W.gen.seed, W.chunks.size());
    return true;
}
