// The content framework in the world (content.h): PROCESS stations running in loaded chunks, right-click uses of
// content blocks (stations, storage, seats, sundials ...), what breaking one gives back, hints and saving.
#include "bryce.h"
#include "content.h"
#include "content_b4.h"
#include "balance.h"
#include <algorithm>
#include <cmath>

std::unordered_map<int64_t, CProcState> g_cproc;
static std::unordered_map<int64_t, const char*> s_status;

// the world hooks of the chunks (content.h)
static std::vector<ContentHooks>& hooks() { static std::vector<ContentHooks> v; return v; }
ContentHookReg::ContentHookReg(const ContentHooks& h) { hooks().push_back(h); }
// mechanical power (content_b4.h): the world as the power rule sees it
static BlockId pvGet(int x, int y, int z) { return W.get(x, y, z); }
static int pvSky(int x, int z) { return W.skyTop(x, z); }
static bool pvRunning(int x, int y, int z) {
    auto it = g_cproc.find(blockKey(x, y, z));
    const CStation* st = contentStationAt(W.get(x, y, z));
    if (it == g_cproc.end() || !st || st->need == NEED_POWER || !contentNeedMet(*st, x, y, z)) return false;
    auto s = s_status.find(it->first);
    return it->second.burn > 0 || (s != s_status.end() && s->second == nullptr);
}
static float pvDist2(int x, int y, int z) {
    double dx = PL.pos.x - (x + 0.5), dy = PL.pos.y + 0.9 - (y + 0.5), dz = PL.pos.z - (z + 0.5);
    return (float)(dx * dx + dy * dy + dz * dz);
}
static const CPowerView PV{pvGet, pvSky, pvRunning, pvDist2};
// world hooks (content.h): registered at start-up by the chunks' world-side files
static std::vector<ContentWorldHook>& whooks() { static std::vector<ContentWorldHook> h; return h; }
ContentWorldHookReg::ContentWorldHookReg(const ContentWorldHook& h) { whooks().push_back(h); }
void contentPlaced(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    for (auto& h : whooks()) if (h.placed) h.placed(x, y, z, b);
}

static bool loadedAt(int64_t k, int& x, int& y, int& z) {
    unpackKey(k, x, y, z);
    return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr;
}

bool contentNeedMet(const CStation& st, int x, int y, int z) {
    for (auto& h : whooks()) if (h.need) { int r = h.need(st, x, y, z); if (r >= 0) return r > 0; }
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
    switch (st.need) {
    case NEED_WATER:
        for (auto& d : D) if (isWaterLike(W.get(x + d[0], y + d[1], z + d[2]))) return true;
        return false;
    case NEED_SKY: return W.skyTop(x, z) <= y;
    case NEED_SALTWATER:
        for (auto& d : D) { BlockId n = W.get(x + d[0], y + d[1], z + d[2]); if (n == B_SALT_WATER || n == B_BRINE || n == B_BRACKISH_WATER) return true; }
        return false;
    case NEED_LOG:
        for (auto& d : D) if (isLog(W.get(x + d[0], y + d[1], z + d[2]))) return true;
        return false;
    case NEED_POWER: return contentPowerMet(x, y, z, PV);
    case NEED_FIRE:
    case NEED_BLOCK:
        for (int dy = -1; dy <= 1; dy++)
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++) {
                    BlockId b = W.get(x + dx, y + dy, z + dz);
                    if (st.need == NEED_BLOCK ? b == st.needArg : (b == B_CAMPFIRE_LIT || b == B_SMELTER_LIT || isLava(b))) return true;
                }
        return false;
    case NEED_CUSTOM:
        for (auto& h : hooks()) if (h.need) { int r = h.need(st, x, y, z); if (r >= 0) return r > 0; }
        return false;
    default: return true;
    }
}

// (v132) Machine bills follow the hardest difficulty this world has been played at, so dropping to Peaceful to build
// the Seed and the ship, then going back, saves nothing. Kept per world (save.cpp part BILL).
static int s_billDiff = -1, s_lastDiff = -1;
void billSave(FILE* f) { int32_t d = s_billDiff; fwrite(&d, 4, 1, f); }
bool billLoad(FILE* f) { int32_t d = -1; if (fread(&d, 4, 1, f) != 1 || d < -1 || d >= (int)surv::DIFF_N) return false; s_billDiff = d; return true; }
void billClear() { s_billDiff = -1; s_lastDiff = -1; }
int billDifficulty() { return s_billDiff < 0 ? g_surv.diff : s_billDiff; }

void contentWorldUpdate(float dt) {
    if (g_surv.diff > s_billDiff) s_billDiff = g_surv.diff;
    if (s_lastDiff >= 0 && g_surv.diff != s_lastDiff && g_surv.diff < s_billDiff)
        say(TRF("Machine bills stay at %s in this world: they follow the hardest difficulty it has been played at.", TR(surv::diffName(s_billDiff))), false);
    s_lastDiff = g_surv.diff;
    if (balanceDifficulty() != s_billDiff) balanceSetDifficulty(s_billDiff);  // (v122: bills and times follow the difficulty)
    for (auto& h : hooks()) if (h.update) h.update(dt);
    for (auto& h : whooks()) if (h.update) h.update(dt);
    static AwayClock away;  // (v122: stations and machines far away kept working)
    for (auto& kv : g_cproc) {
        int x, y, z;
        if (!loadedAt(kv.first, x, y, z)) continue;
        const CStation* st = contentStationAt(W.get(x, y, z));
        if (!st || st->type != ST_PROCESS) continue;
        bool ok = contentNeedMet(*st, x, y, z);
        float left = dt + away.take(kv.first, dt);
        while (left > 0) {
            float step = std::min(left, 2.0f);
            left -= step;
            s_status[kv.first] = contentProcTick(*st, kv.second, step, ok);
        }
    }
    // the steam mine pump (content_b4_steam.cpp, block 3674) drains flooded workings while it has power: two water
    // blocks every two seconds, nearest first, within 6 blocks (the electric sump pump in world_b5.cpp takes one within 4)
    static float drainT = 0;
    drainT += dt;
    if (drainT < 2.0f) return;
    drainT = 0;
    for (auto& kv : g_cproc) {
        int x, y, z;
        if (!loadedAt(kv.first, x, y, z) || W.get(x, y, z) != (BlockId)3674) continue;
        const CStation* st = contentStationAt(W.get(x, y, z));
        if (!st || !contentNeedMet(*st, x, y, z)) continue;
        int taken = 0;
        for (int r = 1; r <= 6 && taken < 2; r++)
            for (int dy = r; dy >= -r && taken < 2; dy--)
                for (int dz = -r; dz <= r && taken < 2; dz++)
                    for (int dx = -r; dx <= r && taken < 2; dx++)
                        if (isWaterLike(W.get(x + dx, y + dy, z + dz))) { W.set(x + dx, y + dy, z + dz, B_AIR); taken++; }
    }
}
const char* contentStatus(int64_t k) {
    auto it = s_status.find(k);
    return it == s_status.end() ? "Put in something to work" : it->second;
}

static void openScreen(int64_t k, BlockId b) {
    g_openKey = k;
    g_openBlock = b;
    g_screen = SCR_STATION;
}

bool contentUse(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    const CBlock* d = contentBlockDef(b);
    if (!d) return false;
    for (auto& h : whooks()) if (h.use && h.use(x, y, z)) return true;
    int64_t k = blockKey(x, y, z);
    for (auto& h : hooks()) if (h.useBlock && h.useBlock(x, y, z)) return true;
    if (const CStation* st = contentStationAt(b)) {
        if (st->type == ST_PROCESS) g_cproc[k];
        openScreen(k, b);
        return true;
    }
    switch (d->use) {
    case CU_STORAGE: {
        auto& s = g_store[k];
        if ((int)s.size() < d->useArg) s.resize(std::max(1, std::min(64, d->useArg)));
        openScreen(k, b);
        return true;
    }
    case CU_SIT:
        g_surv.rest = std::min(100.0f, g_surv.rest + 3);
        say(TRF("You sit on the %s a moment and catch your breath.", TR(d->name)));
        return true;
    case CU_TIME: {
        if (d->useArg == 1 && W.skyTop(x, z) > y + 1) { say(TRF("The %s is in shade: it needs the open sky.", TR(d->name)), false); return true; }
        int mins = (int)(g_tod * 24 * 60);
        char s[96];
        snprintf(s, sizeof s, "%s: about %d:%02d.", d->name, mins / 60, (mins % 60) / 5 * 5);
        say(s);
        return true;
    }
    case CU_SEASON: {
        float yt = W.gen.yearAt(g_time);
        auto se = W.gen.seasonAt((float)x, (float)z, (float)y, yt);
        // days to the next quarter of the year (yearAt's own scale: one world day further on)
        float perDay = std::fmod(W.gen.yearAt(g_time + surv::DAY_LEN) - yt + 1.0f, 1.0f);
        float q = std::fmod(yt * 4 + 0.5f, 1.0f);  // (the seasons turn at the midpoints between the quarter marks)
        char s[160];
        int left = perDay > 0 ? (int)std::ceil((1 - q) / 4 / perDay) : 0;
        snprintf(s, sizeof s, "%s: %s, about %d day%s to the next season.", d->name, Gen::seasonName(se.season), left, left == 1 ? "" : "s");
        say(s);
        return true;
    }
    case CU_TEXT: {
        if (d->item == 7190 && canvasOpen(x, y, z)) return true;  // (v130: the canvas wall opens the easel)
        const CItem* it = contentItem(d->item);
        say(std::string(TR(d->name)) + ": " + (it && it->desc ? TR(it->desc) : ""));
        return true;
    }
    case CU_MUSIC: {
        static int note = 0;
        static const float P[8] = {1.0f, 1.12f, 1.26f, 1.33f, 1.5f, 1.68f, 1.89f, 2.0f};
        sndAt(SND_CALL_CHIRP, blockCentre(x, y, z), 0.6f, P[note++ % 8] * 0.5f);
        return true;
    }
    default: return false;
    }
}

bool contentUseOn(int held, int x, int y, int z) {
    for (auto& h : hooks()) if (h.useOn && h.useOn(held, x, y, z)) return true;
    return false;
}
bool contentUseHeld(int held) {
    for (auto& h : hooks()) if (h.useHeld && h.useHeld(held)) return true;
    if (!isContentItem(held)) return false;
    for (auto& h : whooks()) if (h.useHeld && h.useHeld(held)) return true;
    if (contentHasTag(held, "music")) {
        static int note = 0;
        static const float P[8] = {1.0f, 1.12f, 1.26f, 1.33f, 1.5f, 1.68f, 1.89f, 2.0f};
        sndPlay(SND_CALL_BIRD, 0.5f, P[note++ % 8] * 0.6f);
        return true;
    }
    if (contentHasTag(held, "firework")) {
        takeHeld(1);
        sndPlay(SND_THUNDER_NEAR, 0.5f, 1.8f);
        notice("Bang! Sparks scatter in the sky.");
        return true;
    }
    return false;
}
float contentWarmthAt(int x, int y, int z, BlockId b) {
    int w = contentBlockWarmth(b);
    if (w <= 0) return 0;
    const CStation* st = contentStationAt(b);
    if (st && st->heater) {
        auto it = g_cproc.find(blockKey(x, y, z));
        if (it == g_cproc.end() || it->second.burn <= 0) return 0;
    }
    return (float)w;
}

void contentGone(int64_t k, int x, int y, int z) {
    for (auto& h : whooks()) if (h.gone) h.gone(k, x, y, z);
    auto it = g_cproc.find(k);
    if (it == g_cproc.end()) return;
    std::vector<Slot> v;
    contentProcSlots(it->second, v);
    giveOrDrop(v, blockCentre(x, y, z));
    g_cproc.erase(it);
    s_status.erase(k);
}

static void moveInto(Slot& dst, Slot& sl) {
    if (dst.item >= 0 && dst.item != sl.item) return;
    int have = dst.item < 0 ? 0 : dst.count, n = std::min((int)sl.count, stackMax(sl.item) - have);
    if (n <= 0) return;
    dst = Slot{sl.item, (int16_t)(have + n), sl.wear};
    sl.count = (int16_t)(sl.count - n);
}
void contentShiftClick(Slot& sl) {
    const CStation* st = contentStationAt(g_openBlock);
    const CBlock* d = contentBlockDef(g_openBlock);
    if (st && st->type == ST_PROCESS) {
        CProcState& s = g_cproc[g_openKey];
        int at = contentStationItem(*st);
        if (contentProcInput(at, sl.item)) for (int i = 0; i < std::max(1, std::min(2, (int)st->inputs)) && sl.count > 0; i++) moveInto(s.in[i], sl);
        else if (st->fuel && contentFuelSecs(sl.item, nullptr) > 0) moveInto(s.fuel, sl);
    } else if (d && d->use == CU_STORAGE) {
        auto& v = g_store[g_openKey];
        sl.count = (int16_t)addSlot(v.data(), (int)v.size(), sl);
    }
    if (sl.count <= 0) sl = Slot{};
}

std::string contentHint(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    const CBlock* d = contentBlockDef(b);
    if (!d) return BLOCKS[b].name ? BLOCKS[b].name : "";
    std::string power = contentPowerHint(x, y, z, PV);
    if (!power.empty()) return power;
    for (auto& h : whooks()) { std::string o; if (h.hint && h.hint(x, y, z, o)) return o; }
    if (const CStation* st = contentStationAt(b)) {
        if (st->type == ST_MAKE) return std::string(st->name) + " (right-click to make things)";
        const char* s = contentStatus(blockKey(x, y, z));
        if (!contentNeedMet(*st, x, y, z) && st->needText && st->needText[0]) s = st->needText;
        return std::string(st->name) + ": " + (s ? s : "working") + " (right-click)";
    }
    switch (d->use) {
    case CU_STORAGE: return std::string(d->name) + " (right-click to open)";
    case CU_SIT: return std::string(d->name) + " (right-click to sit)";
    case CU_TIME: return std::string(d->name) + " (right-click: the time)";
    case CU_SEASON: return std::string(d->name) + " (right-click: the season)";
    case CU_TEXT: return std::string(d->name) + (d->item == 7190 ? " (right-click to draw on it)" : " (right-click to read)");
    case CU_MUSIC: return std::string(d->name) + " (right-click to play)";
    default: return d->name;
    }
}

// ---------------- saving ----------------
template <class T> static void put(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool get(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
static const uint32_t CONTENT_SAVE_TAG = 0x544E4F43;  // "CONT"
void contentSave(FILE* f) {
    put(f, CONTENT_SAVE_TAG);
    put(f, (uint32_t)g_cproc.size());
    for (auto& kv : g_cproc) {
        const CProcState& s = kv.second;
        put(f, kv.first);
        put(f, s.in[0]); put(f, s.in[1]); put(f, s.fuel); put(f, s.out[0]); put(f, s.out[1]);
        put(f, s.prog); put(f, s.burn); put(f, s.burnMax); put(f, s.heat);
    }
    // the hooks' sections: tag, length, data; a zero tag ends them (older saves simply end here)
    for (auto& h : whooks()) {
        if (!h.saveTag || !h.save) continue;
        put(f, h.saveTag); put(f, (uint32_t)0);
        long at = ftell(f);
        h.save(f);
        long end = ftell(f);
        fseek(f, at - 4, SEEK_SET); put(f, (uint32_t)(end - at)); fseek(f, end, SEEK_SET);
    }
    put(f, (uint32_t)0);
}
bool contentLoad(FILE* f) {
    g_cproc.clear();
    s_status.clear();
    uint32_t tag = 0, n = 0;
    if (!get(f, tag) || tag != CONTENT_SAVE_TAG || !get(f, n) || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k;
        CProcState s;
        bool ok = get(f, k) && get(f, s.in[0]) && get(f, s.in[1]) && get(f, s.fuel) && get(f, s.out[0]) && get(f, s.out[1]) &&
                  get(f, s.prog) && get(f, s.burn) && get(f, s.burnMax) && get(f, s.heat);
        if (!ok) return false;
        s.job = -2;  // (the job isn't saved: the first tick picks it again without losing the progress)
        g_cproc[k] = s;
    }
    for (auto& h : whooks()) if (h.clear) h.clear();
    uint32_t t = 0, len = 0;
    while (get(f, t) && t != 0 && get(f, len)) {  // (a section no hook knows is skipped)
        long at = ftell(f);
        for (auto& h : whooks()) if (h.saveTag == t && h.load && !h.load(f) && h.clear) h.clear();
        fseek(f, at + (long)len, SEEK_SET);
    }
    return true;
}
void contentClear() {
    g_cproc.clear(); s_status.clear();
    for (auto& h : whooks()) if (h.clear) h.clear();
}
