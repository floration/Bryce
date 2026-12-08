// The field guide (J) and the survey readout (G).
// Field guide: every natural block, biome and cave type the player has found in this world, with how much of
// each list is complete. A block counts when you look at it within reach or break it; a biome when you stand in
// it; a cave type when you are in an open cave space inside it. Kept per world in that world's folder (codex.txt; v113: an older codex_<seed>.txt next to the exe is read once).
// Survey: a geologist's readout of what you're looking at and where you stand: rock and its hardness layer,
// depth, biome, cave type and danger, the land's age, erosion and volcanism, and the nearest ore in the rock
// around you.
#include "bryce.h"
#include "biomes.h"
#include "mob_data.h"
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

bool g_survey = false;
static std::string s_world = "\x01";  // (the world folder the guide belongs to; empty on the title screen, never saved)
static std::set<int> s_blocks, s_biomes, s_caves, s_mobs;
static std::map<int, int> s_seen, s_hunted;  // creature kind: sightings, kills
static std::map<int, float> s_lastNear;      // (a kind counts as a new sighting after a minute out of view)
static bool s_dirty = false;
static float s_saveT = 0, s_lookT = 0, s_oreT = 0;
static std::vector<std::string> s_lines;
static std::string s_ore = "none in sight";

// Blocks the world makes by itself (not crafted things, stations, unused seasonal leaves or invisible gas)
bool codexNatural(int b) {
    if (b <= B_AIR || b >= B_COUNT) return false;
    if (b == B_PLANKS || b == B_COBBLE || (b >= B_STUDY && b <= B_PINBOARD)) return false;
    if (b == B_AUTUMN_LEAVES || b == B_GOLD_LEAVES || isGas((BlockId)b)) return false;
    return true;
}
static std::vector<int> biomeIds() {  // distinct biomes in the table
    std::vector<int> v;
    std::set<std::string> seen;
    for (int i = 0; i < BI_COUNT; i++) if (seen.insert(biomeDef(i).name).second) v.push_back(i);
    return v;
}

static std::string path(const std::string& world) { return world + "codex.txt"; }
static void save() {
    if (s_world.empty() || s_world == "\x01" || g_smoke) return;
    FILE* f = fopen(path(s_world).c_str(), "w");
    if (!f) return;
    for (int b : s_blocks) fprintf(f, "block %s\n", BLOCKS[b].name);
    for (int b : s_biomes) fprintf(f, "biome %s\n", biomeDef(b).name);
    for (int c : s_caves) fprintf(f, "cave %s\n", Gen::caveThemeName(c));
    for (int m : s_mobs) fprintf(f, "creature %s\n", mobKindName(m));
    for (auto& kv : s_seen) fprintf(f, "seen %d %s\n", kv.second, mobKindName(kv.first));
    for (auto& kv : s_hunted) fprintf(f, "hunted %d %s\n", kv.second, mobKindName(kv.first));
    fclose(f);
    s_dirty = false;
}
static void load(const std::string& world) {
    if (s_dirty) save();
    s_world = world;
    s_blocks.clear(); s_biomes.clear(); s_caves.clear(); s_mobs.clear(); s_seen.clear(); s_hunted.clear(); s_lastNear.clear();
    if (world.empty()) return;  // (the title screen's backdrop)
    FILE* f = fopen(path(world).c_str(), "r");
    if (!f) {  // (before v113 the guide was kept by seed next to the exe: carry it over once)
        f = fopen((g_dir + "codex_" + std::to_string(W.gen.seed) + ".txt").c_str(), "r");
        if (f) s_dirty = true;
    }
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        auto is = [&](const char* k) { size_t n = strlen(k); return s.compare(0, n, k) == 0 ? s.substr(n) : std::string("\x01"); };
        std::string v;
        // (stored by name so ids can move without losing finds)
        if ((v = is("block ")) != "\x01") { for (int b = 0; b < B_COUNT; b++) if (codexNatural(b) && v == BLOCKS[b].name) s_blocks.insert(b); }
        else if ((v = is("biome ")) != "\x01") { for (int b = 0; b < BI_COUNT; b++) if (v == biomeDef(b).name) { s_biomes.insert(b); break; } }
        else if ((v = is("creature ")) != "\x01") { for (int i = 0; i < mobKindCount(); i++) if (v == mobKindName(mobKindByIndex(i))) { s_mobs.insert(mobKindByIndex(i)); break; } }
        else if ((v = is("seen ")) != "\x01" || (v = is("hunted ")) != "\x01") {
            auto& M = s[0] == 's' ? s_seen : s_hunted;
            int n = atoi(v.c_str());
            size_t sp = v.find(' ');
            if (sp == std::string::npos) continue;
            std::string nm = v.substr(sp + 1);
            for (int i = 0; i < mobKindCount(); i++) if (nm == mobKindName(mobKindByIndex(i))) { M[mobKindByIndex(i)] = n; break; }
        }
        else if ((v = is("cave ")) != "\x01") { for (int c = 0; c < Gen::CT_N; c++) if (v == Gen::caveThemeName(c)) s_caves.insert(c); }
    }
    fclose(f);
}

int codexScore(int* best);
const char* codexRank(int score, int* next);
static void found(const std::string& what) {
    s_dirty = true;
    say(TRF("New in your field guide: %s (J)", TR(what.c_str())));
}
static void rankCheck() {  // (after each find: a new rank is announced)
    static std::string last;
    static std::string lastSeed;
    std::string r = codexRank(codexScore(nullptr), nullptr);
    if (lastSeed == s_world && !last.empty() && r != last) say(TRF("Your field guide rank: %s.", TR(r.c_str())));
    last = r; lastSeed = s_world;
}
void codexFoundBlock(BlockId b) {
    if (!codexNatural(b) || s_blocks.count(b)) return;
    s_blocks.insert(b);
    found(BLOCKS[b].name);
}

static const char* compass(float dx, float dz) {
    static const char* N[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    float a = std::atan2(dx, -dz);  // north is -Z (as on the map)
    int i = ((int)std::floor(a / (3.14159265f / 4) + 0.5f) % 8 + 8) % 8;
    return N[i];
}

// The nearest ore or resource in the loaded rock around the player (a cube 48 across).
static void scanOre() {
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
    const int R = 24;
    int best = 1 << 30; BlockId bb = 0; int bx = 0, by = 0, bz = 0;
    for (int y = py - R; y <= py + R; y++) {
        if (y < YMIN || y > YMAX) continue;
        for (int z = pz - R; z <= pz + R; z++)
            for (int x = px - R; x <= px + R; x++) {
                int d = (x - px) * (x - px) + (y - py) * (y - py) + (z - pz) * (z - pz);
                if (d >= best) continue;
                BlockId b = W.get(x, y, z);
                if (!isDeposit(b)) continue;
                best = d; bb = b; bx = x; by = y; bz = z;
            }
    }
    if (!bb) { s_ore = "none within 24 blocks"; return; }
    char t[160];
    int dy = by - py;
    snprintf(t, sizeof t, "%s, %d blocks %s%s", BLOCKS[bb].name, (int)std::sqrt((float)best), compass((float)(bx - px), (float)(bz - pz)),
             dy < -2 ? " and below" : dy > 2 ? " and above" : "");
    s_ore = t;
}

void codexUpdate(float dt) {
    if (g_worldDir != s_world) load(g_worldDir);
    if (g_smoke) return;
    s_saveT += dt;
    if (s_dirty && s_saveT > 20) { s_saveT = 0; save(); }
    s_lookT -= dt;
    if (s_lookT > 0) return;
    s_lookT = 0.25f;
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y + 1), pz = (int)std::floor(PL.pos.z);
    // looked at within reach
    int x, y, z, nx, ny, nz;
    bool aim = aimBlock(x, y, z, nx, ny, nz);
    if (aim) codexFoundBlock(W.get(x, y, z));
    // the biome under the open sky; the cave type in an open cave
    Gen::Fields F = W.gen.fields((float)px, (float)pz);
    int ground = (int)std::floor(F.height);
    bool under = py < ground - 6;
    if (!under && !s_biomes.count(F.biome)) { s_biomes.insert(F.biome); found(biomeDef(F.biome).name); }
    int theme = W.gen.caveTheme(px, py, pz);
    if (under && passable(W.get(px, py, pz)) && !s_caves.count(theme)) {
        s_caves.insert(theme);
        std::string nm = Gen::caveThemeName(theme);
        found(nm.find("cave") != std::string::npos ? nm : nm + " cave");
    }
    {  // creatures seen up close
        static std::vector<int> nearKinds;
        mobsNear(16, nearKinds);
        static float clock = 0;
        clock += 0.25f;
        for (int k : nearKinds) {
            if (!s_mobs.count(k)) { s_mobs.insert(k); found(mobKindName(k)); }
            auto it = s_lastNear.find(k);
            if (it == s_lastNear.end() || clock - it->second > 60) { s_seen[k]++; s_dirty = true; }
            s_lastNear[k] = clock;
        }
    }
    rankCheck();
    if (!g_survey) return;
    s_oreT -= 0.25f;
    if (s_oreT <= 0) { s_oreT = 1.0f; scanOre(); }
    // the readout
    s_lines.clear();
    char t[200];
    if (aim) {
        BlockId b = W.get(x, y, z);
        float hard = BLOCKS[b].hardness;
        if (hard >= 0 && hard < 1e8f) {
            hard += depthHardness(b, x, y, z);
            snprintf(t, sizeof t, "Looking at: %s (hardness %.0f)", BLOCKS[b].name, hard);
        } else snprintf(t, sizeof t, "Looking at: %s%s", BLOCKS[b].name, hard < 0 ? " (unbreakable)" : isLava(b) ? " (molten)" : "");
        s_lines.push_back(t);
        if (isHostRock(b)) {
            static const char* LN[5] = {"1 (softest)", "2", "3", "4", "5 (hardest)"};
            if (gpsOn()) snprintf(t, sizeof t, "Rock layer %s, Y %d", LN[hardnessLayer(x, y, z)], y);
            else snprintf(t, sizeof t, "Rock layer %s", LN[hardnessLayer(x, y, z)]);
            s_lines.push_back(t);
        }
    } else s_lines.push_back("Looking at: nothing in reach");
    if (gpsOn()) snprintf(t, sizeof t, "Here: Y %d, %d blocks %s the ground", py, std::abs(ground - py), py <= ground ? "under" : "over");
    else snprintf(t, sizeof t, "Here: %d blocks %s the ground", std::abs(ground - py), py <= ground ? "under" : "over");
    s_lines.push_back(t);
    {  // the region (named from its geology and biome), re-read every 32 blocks moved
        static char region[96] = "";
        static int rx = 1 << 30, rz = 1 << 30;
        if (std::abs(px - rx) > 32 || std::abs(pz - rz) > 32) { rx = px; rz = pz; W.gen.regionName((float)px, (float)pz, region, sizeof region); }
        s_lines.push_back(std::string("Region: ") + region);
    }
    snprintf(t, sizeof t, "Biome above: %s", biomeDef(F.biome).name);
    s_lines.push_back(t);
    if (under) {
        Gen::CaveHab h = W.gen.caveHabitat(px, py, pz);
        snprintf(t, sizeof t, "Cave type: %s (danger %.1f, creatures x%.1f)", Gen::caveThemeName(h.theme), h.danger, h.spawn);
        s_lines.push_back(t);
    }
    auto word = [](float v, const char* lo, const char* mid, const char* hi) { return v < 0.33f ? lo : v < 0.66f ? mid : hi; };
    snprintf(t, sizeof t, "Land: %s, %s, %s", word(F.age, "young", "middle-aged", "ancient"), word(F.erosion, "little worn", "worn", "deeply eroded"),
             word(F.volcanism, "quiet", "some volcanism", "volcanic"));
    s_lines.push_back(t);
    s_lines.push_back("Nearest ore: " + s_ore);
}

void codexShutdown() { if (s_dirty) save(); }

const std::vector<std::string>& surveyLines() { return s_lines; }

// The guide's contents for the screen: sections of (name, found) and the counts.
void codexSections(std::vector<CodexSection>& out) {
    out.clear();
    CodexSection a{"Rocks, ores and ground", {}, 0, 0};
    for (int b = 0; b < B_COUNT; b++) if (codexNatural(b)) { bool f = s_blocks.count(b) > 0; a.items.push_back({f ? BLOCKS[b].name : "???", f}); a.total++; a.found += f; }
    CodexSection bi{"Biomes", {}, 0, 0};
    for (int b : biomeIds()) { bool f = s_biomes.count(b) > 0; bi.items.push_back({f ? biomeDef(b).name : "???", f}); bi.total++; bi.found += f; }
    CodexSection c{"Cave types", {}, 0, 0};
    for (int t = 0; t < Gen::CT_N; t++) { bool f = s_caves.count(t) > 0; c.items.push_back({f ? Gen::caveThemeName(t) : "???", f}); c.total++; c.found += f; }
    CodexSection mb{"Creatures", {}, 0, 0};
    for (int i = 0; i < mobKindCount(); i++) { int k = mobKindByIndex(i); bool f = s_mobs.count(k) > 0; mb.items.push_back({f ? mobKindName(k) : "???", f, k}); mb.total++; mb.found += f; }
    out.push_back(a); out.push_back(bi); out.push_back(c); out.push_back(mb);
}

// ---------------- creature pages and the discovery score ----------------
void codexHunted(int kind) {
    s_hunted[kind]++;
    s_dirty = true;
}

static std::string titleCase(const char* n) {
    std::string s(n);
    if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]);
    return s;
}
// A creature's page: what the roster knows about it, where it lives, and your own notes.
void codexCreaturePage(int kind, std::vector<std::string>& out) {
    out.clear();
    if (kind < 0 || kind >= SPECIES_N) return;
    const Species& S = SPECIES[kind];
    char t[400];
    static const char* TEMPER[] = {"Pays you no mind.", "Shy: it runs when you come near.", "Leaves you be, but fights back when hurt.",
                                   "Dangerous: it attacks on sight.", "Lives in a herd, and the herd runs together.", "Bolts for its burrow when startled.",
                                   "A flier.", "A swimmer."};
    static const char* WAY[] = {TRN("grazes on open grass"), TRN("browses leaves and shoots"), TRN("forages close to the ground"), TRN("digs burrows"), TRN("climbs"),
                                TRN("hops"), TRN("moves in flocks"), TRN("flies"), TRN("soars on rising air"), TRN("swims"), TRN("swims in schools"), TRN("keeps to the bottom"),
                                TRN("swarms"), TRN("hunts other animals"), TRN("scavenges"), TRN("is hunted by many")};
    out.push_back(titleCase(TR(S.name)));
    std::string line = TR(TEMPER[S.temper < 8 ? S.temper : 0]);
    line += TRF(" It %s.", TR(WAY[S.way < MW_N ? S.way : 0]));
    out.push_back(line);
    if (S.groupHi > 1) snprintf(t, sizeof t, TR("Seen in groups of %d to %d."), std::max<int>(1, S.groupLo), S.groupHi);
    else snprintf(t, sizeof t, "%s", TR("Usually alone."));
    out.push_back(t);
    snprintf(t, sizeof t, TR("Size: %.1f m long, %.1f m tall. Top speed about %.0f m/s. Health %d%s."), S.len, S.height, S.speed, S.hp,
             S.damage ? TRF(", bite or blow %d", S.damage).c_str() : "");
    out.push_back(t);
    std::string notes;
    if (S.flags & MF_NIGHT) notes += std::string(" ") + TRN("Comes out at night.");
    else if (S.flags & MF_DUSK) notes += std::string(" ") + TRN("Most active at dawn and dusk.");
    if (S.flags & MF_VENOM) notes += std::string(" ") + TRN("Venomous.");
    if (S.flags & MF_RARE) notes += std::string(" ") + TRN("Rare.");
    if (S.flags & MF_SUMMER) notes += std::string(" ") + TRN("Only about in summer.");
    if (S.flags & MF_GLOW) notes += std::string(" ") + TRN("It glows.");
    if (S.flags & MF_WHITE_WINTER) notes += std::string(" ") + TRN("Turns white in winter.");
    if (S.flags & MF_PROVOKED) notes += std::string(" ") + TRN("Easily provoked.");
    if (!notes.empty()) {  // (each note looked up on its own)
        std::string tn;
        size_t i = 1;
        while (i < notes.size()) {
            size_t e = notes.find(". ", i);
            std::string one = notes.substr(i, e == std::string::npos ? std::string::npos : e + 1 - i);
            tn += (tn.empty() ? "" : " ") + std::string(TR(one));
            i = e == std::string::npos ? notes.size() : e + 2;
        }
        out.push_back(tn);
    }
    // where it lives: biomes you've found are named, the rest are hinted at
    std::vector<std::string> known;
    int unknown = 0;
    std::set<std::string> named;
    for (const BiomeMob& bm : BIOME_MOBS)
        if (bm.species == kind) {
            const char* bn = biomeDef(bm.biome).name;
            if (!named.insert(bn).second) continue;
            if (s_biomes.count(bm.biome)) known.push_back(TR(bn));
            else unknown++;
        }
    if (!known.empty() || unknown) {
        std::string list;
        for (size_t i = 0; i < known.size(); i++) list += (i ? ", " : "") + known[i];
        if (unknown) list += (known.empty() ? "" : TR(", and ")) + (unknown == 1 ? TRF("%d place you haven't been", unknown) : TRF("%d places you haven't been", unknown));
        line = TRF("Lives in: %s", list.c_str());
        out.push_back(line + ".");
    }
    for (const CaveMob& cm : CAVE_MOBS)
        if (cm.species == kind) {
            snprintf(t, sizeof t, "Lives underground, %d to %d blocks down.", cm.depthLo, cm.depthHi);
            out.push_back(t);
            break;
        }
    if (const char* lt = livestockText(kind)) out.push_back(lt);
    int seen = s_seen.count(kind) ? s_seen[kind] : 0, hunted = s_hunted.count(kind) ? s_hunted[kind] : 0;
    snprintf(t, sizeof t, "Your notes: seen %d %s, hunted %d.", seen, seen == 1 ? "time" : "times", hunted);
    out.push_back(t);
}
bool codexCreatureFound(int kind) { return s_mobs.count(kind) > 0; }

// Discovery: a block is worth 1, a creature 3 (a rare one 10), a biome or a cave type 5.
static int creaturePoints(int k) { return k >= 0 && k < SPECIES_N && (SPECIES[k].flags & MF_RARE) ? 10 : 3; }
int codexScore(int* best) {
    int s = (int)s_blocks.size() + 5 * (int)(s_biomes.size() + s_caves.size()), b = 0;
    for (int k : s_mobs) s += creaturePoints(k);
    if (best) {
        for (int x = 0; x < B_COUNT; x++) b += codexNatural(x);
        b += 5 * ((int)biomeIds().size() + Gen::CT_N);
        for (int i = 0; i < mobKindCount(); i++) b += creaturePoints(mobKindByIndex(i));
        *best = b;
    }
    return s;
}
const char* codexRank(int score, int* next) {
    static const int AT[] = {0, 25, 75, 150, 300, 500, 800, 1200};
    static const char* NAME[] = {"Newcomer", "Wanderer", "Trailfinder", "Naturalist", "Explorer", "Surveyor", "Pathfinder", "Cartographer of the world"};
    int r = 0;
    while (r + 1 < 8 && score >= AT[r + 1]) r++;
    if (next) *next = r + 1 < 8 ? AT[r + 1] : -1;
    return NAME[r];
}
