// Saving: world.sav in the world's folder ("BRYR"). Version 7 keeps every part after the world in its own tagged section;
// version 8 writes the pack with its length. Versions 6 and 7 (v78-v116) are still read, and backed up the first time.
//
// Keeping old saves loading (for whoever adds to the save next):
//  - a new system gets its own entry in SECTIONS (a new tag); older saves simply don't have it and it starts empty;
//  - a part that needs more data appends it at the end of its own save, and its load reads it only if
//    savePartHasMore(f) says the part has bytes left (older saves of that part end before it);
//  - never change what an existing part writes before its end; give it a new tag instead;
//  - anything before the sections (player, pack, drops, stores, the world) changes only with VERSION, and loadGame
//    keeps reading every older version back to 6.
#include "bryce.h"
#include "content.h"
#include <cstring>

static const uint32_t MAGIC = 0x52595242;  // "BRYR"
static const uint32_t VERSION = 8;  // 8: the pack with its length (a pack that grows or shrinks still loads; v117); 7: everything after the world in tagged sections, each skipped on its own if it can't be read (v113); 6: the survival needs (v78; v6 saves are still read, and kept as world.sav.v6.bak)  // 2: the tall world (Y -3071..+1024, sea at 0); 3: positions in doubles (the 2M-block world); 4: 2-byte block ids; 5: the creatures around the player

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

static std::string savePath() { return g_worldDir + g_saveFile; }  // (v117 ending: dest.sav beside world.sav is the seed ship's world, voyage.cpp)
int g_loadResult = LOAD_NOFILE;
uint32_t g_loadVer = 0;
uint32_t saveVersion() { return VERSION; }

// The end of the tagged part being read (-1: an older save's chained parts, which can't grow).
static long s_partEnd = -1;
bool savePartHasMore(FILE* f) { return s_partEnd >= 0 && ftell(f) < s_partEnd; }  // (each world in its own folder: menu.cpp)

// ---- the tagged sections (version 7): a 4-letter tag, the byte length, then the part's own data ----
// A part that can't be read is cleared and skipped on its own (logged); a part this build doesn't know is skipped.
struct SavePart { const char* tag; void (*save)(FILE*); bool (*load)(FILE*); void (*clear)(); const char* what; };
static void bedSave(FILE* f) { put(f, (uint8_t)g_hasBed); put(f, g_bedPos); }
static bool bedLoad(FILE* f) {
    uint8_t hb = 0;
    if (!get(f, hb) || !get(f, g_bedPos)) return false;
    g_hasBed = hb != 0 && isBed(W.get(g_bedPos[0], g_bedPos[1], g_bedPos[2]));
    return true;
}
static void bedClear() { g_hasBed = false; }
static void smeltersClear() { g_smelters.clear(); }
static void armorClear() { for (auto& t : g_armor) t = Slot{}; }
static void knownClear() { g_known = Known{}; }
static void firesClear() { g_fires.clear(); }
static const SavePart SECTIONS[] = {
    {"MOBS", mobsSave, mobsLoad, mobsClear, "the creatures"},
    {"FIRE", firesSave, firesLoad, firesClear, "campfires"},
    {"BED ", bedSave, bedLoad, bedClear, "your bed"},
    {"SMLT", smeltersSave, smeltersLoad, smeltersClear, "smelters"},
    {"ARMR", armorSave, armorLoad, armorClear, "armour"},
    {"FARM", farmSave, farmLoad, farmClear, "crops"},
    {"MAP ", mapSave, mapLoad, mapClear, "the paper map"},
    {"BEAC", beaconsSave, beaconsLoad, beaconsClear, "nav towers"},
    {"FLUI", fluidsSave, fluidsLoad, fluidsClear, "flowing liquids"},
    {"KNWN", knownSave, knownLoad, knownClear, "what you have come across"},
    {"CONT", contentSave, contentLoad, contentClear, "machines and stations"},
    {"HABT", habitatSave, habitatLoad, habitatClear, "habitat posts"},
    {"MINE", miningSave, miningLoad, miningClear, "ventilation fans"},
    {"RUIN", ruinsSave, ruinsLoad, ruinsClear, "ruins"},
    {"TUTR", tutorialSave, tutorialLoad, tutorialClear, "the first-steps goals"},
    {"CANV", canvasSave, canvasLoad, canvasClear, "pictures on canvas walls"},
    {"BILL", billSave, billLoad, billClear, "the machine bills' difficulty"},
};
static void saveSections(FILE* f) {
    put(f, (uint32_t)(sizeof SECTIONS / sizeof SECTIONS[0]));
    for (auto& sc : SECTIONS) {
        fwrite(sc.tag, 4, 1, f);
        long at = ftell(f);
        put(f, (uint64_t)0);
        sc.save(f);
        long end = ftell(f);
        fseek(f, at, SEEK_SET);
        put(f, (uint64_t)(end - at - 8));
        fseek(f, end, SEEK_SET);
    }
}
// Returns how many parts were lost (0 when all were read).
static int loadSections(FILE* f) {
    for (auto& sc : SECTIONS) sc.clear();  // (a part missing from the file starts empty)
    uint32_t n = 0;
    if (!get(f, n) || n > 4096) { logf("world.sav: the parts list could not be read\n"); return 1; }
    int lost = 0;
    for (uint32_t i = 0; i < n; i++) {
        char tag[4];
        uint64_t len = 0;
        if (fread(tag, 4, 1, f) != 1 || !get(f, len)) { logf("world.sav: the file ends early (part %u of %u)\n", i + 1, n); return lost + 1; }
        long start = ftell(f), end = start + (long)len;
        const SavePart* sc = nullptr;
        for (auto& c : SECTIONS) if (!memcmp(c.tag, tag, 4)) sc = &c;
        if (!sc) { logf("world.sav: skipped an unknown part '%.4s' (%llu bytes)\n", tag, (unsigned long long)len); }
        else if ((s_partEnd = end, !sc->load(f)) || ftell(f) > end) { sc->clear(); lost++; logf("world.sav: %s could not be read; they start empty (the rest of the world is fine)\n", sc->what); }
        s_partEnd = -1;
        fseek(f, end, SEEK_SET);
    }
    return lost;
}

// The parts of a version 6 save, one after another with nothing around them (the self-test writes one to check it still loads).
static bool s_chained = false;
bool saveChainedNow() { return s_chained; }
static void saveChained(FILE* f) {
    s_chained = true;
    mobsSave(f); firesSave(f); bedSave(f); smeltersSave(f); armorSave(f); farmSave(f); mapSave(f); beaconsSave(f);
    fluidsSave(f); knownSave(f); contentSave(f); habitatSave(f); miningSave(f); ruinsSave(f);
    s_chained = false;
}
static bool writeSave(const std::string& path, uint32_t ver) {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    put(f, MAGIC); put(f, ver);
    put(f, W.gen.seed); put(f, g_time); put(f, g_tod); put(f, g_rain);
    put(f, PL.pos); put(f, PL.yaw); put(f, PL.pitch); put(f, PL.hp); put(f, PL.sel);
    surv::save(f, g_surv);
    put(f, (uint8_t)g_hasDeathPos); put(f, g_deathPos);
    {   // the pack, with whatever is in the crafting grid put back in it (v101)
        Pack t = PK;
        for (auto& g : g_grid) if (g.item >= 0) addSlot(t.s, PACK, g);
        if (ver >= 8) put(f, (uint32_t)PACK);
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
    if (ver >= 7) saveSections(f);  // (v113: everything else, in tagged parts)
    else saveChained(f);
    bool ok = !ferror(f);
    fclose(f);
    if (!ok) { DeleteFileA(tmp.c_str()); return false; }
    return MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

bool saveGame() {
    if (g_smoke || g_worldDir.empty()) return false;  // (the title screen's backdrop is never saved)
    if (!writeSave(savePath(), VERSION)) { logf("world.sav could not be written\n"); return false; }
    worldSaved();
    return true;
}
// The self-test: every tagged part's bytes as this build would save them now (in g_worldDir, which must be set).
bool savePartBytes(std::vector<std::pair<std::string, std::string>>& out) {
    out.clear();
    std::string tmp = g_worldDir + "parts.tmp";
    for (auto& sc : SECTIONS) {
        FILE* f = fopen(tmp.c_str(), "w+b");
        if (!f) return false;
        sc.save(f);
        long n = ftell(f);
        std::string b((size_t)std::max(0L, n), '\0');
        fseek(f, 0, SEEK_SET);
        bool ok = n <= 0 || fread(&b[0], 1, b.size(), f) == b.size();
        fclose(f);
        if (!ok) { DeleteFileA(tmp.c_str()); return false; }
        out.push_back({std::string(sc.tag, 4) + " (" + sc.what + ")", b});
    }
    DeleteFileA(tmp.c_str());
    return true;
}
bool saveGameAs(uint32_t ver) { return !g_worldDir.empty() && (ver == 6 || ver == 7 || ver == VERSION) && writeSave(savePath(), ver); }

bool loadGame() {
    g_loadResult = LOAD_NOFILE;
    g_loadVer = 0;
    if (g_worldDir.empty()) return false;
    FILE* f = fopen(savePath().c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0, ver = 0, seed = 0;
    bool head = get(f, magic) && magic == MAGIC && get(f, ver);
    g_loadVer = head ? ver : 0;
    bool ok = head && ver >= 6 && ver <= VERSION && get(f, seed);
    g_loadResult = ok ? LOAD_OK : !head ? LOAD_BAD : ver > VERSION ? LOAD_NEWER : ver < 6 ? LOAD_OLD : LOAD_BAD;
    if (ok && ver < VERSION) {  // (an older save is read and kept as it was, next to the world, before it is saved in the new form)
        char bak[16];
        snprintf(bak, sizeof bak, ".v%u.bak", ver);
        CopyFileA(savePath().c_str(), (savePath() + bak).c_str(), TRUE);
        logf("world.sav is version %u: read with the old reader, kept as world.sav%s\n", ver, bak);
    }
    if (!ok && ver > VERSION) logf("world.sav is version %u, from a newer Bryce than this one (%u)\n", ver, VERSION);
    if (ok) {
        newWorld(seed, false);
        ok = get(f, g_time) && get(f, g_tod) && get(f, g_rain) && getPos(f, PL.pos, ver) && get(f, PL.yaw) && get(f, PL.pitch) && get(f, PL.hp) && get(f, PL.sel);
        uint8_t hd = 0;
        ok = ok && surv::load(f, g_surv) && get(f, hd) && get(f, g_deathPos);
        g_hasDeathPos = hd != 0;
        uint32_t n = PACK;
        if (ver >= 8) ok = ok && get(f, n) && n <= 4096;  // (v117: the pack's length; a pack of another size still loads)
        std::vector<Slot> over;  // (slots past this build's pack: dropped at your feet)
        for (uint32_t i = 0; ok && i < n; i++) {
            Slot s;
            ok = get(f, s);
            if (i < (uint32_t)PACK) PK.s[i] = s;
            else if (s.item >= 0 && s.count > 0) over.push_back(s);
        }
        ok = ok && get(f, PK.cursor);
        ok = ok && get(f, n) && n < 100000;
        for (uint32_t i = 0; ok && i < n; i++) {
            Drop d{};
            ok = getPos(f, d.p, ver) && get(f, d.item) && get(f, d.count) && get(f, d.wear);
            g_drops.push_back(d);
        }
        for (auto& s : over) {
            Drop d{};
            d.p = PL.pos + dv3(0, 0.5, 0); d.item = s.item; d.count = s.count; d.wear = s.wear;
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
        if (ok && ver >= 7) {
            int lost = loadSections(f);
            if (lost) say("Some parts of this save could not be read and start empty (see bryce.log).", false);
        }
        else if (ok && ver >= 5 && !mobsLoad(f)) { mobsClear(); logf("world.sav: the creatures could not be read (the world is fine)\n"); }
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
    if (!ok && g_loadResult == LOAD_OK) g_loadResult = LOAD_BAD;
    if (!ok) { logf("world.sav (version %u) could not be read\n", g_loadVer); return false; }
    if (ver < VERSION) {
        char m[160];
        snprintf(m, sizeof m, "This world was saved by an older Bryce and has been brought up to date (the old file is kept as world.sav.v%u.bak).", ver);
        say(m, false);
    }
    logf("loaded world.sav (version %u, seed %u, %zu edited chunks)\n", ver, W.gen.seed, W.chunks.size());
    return true;
}
