// Pottery rules and state (no window, GPU or game globals; see pottery_core.h).
#include "lang.h"
#include "pottery_core.h"
#include "build.h"  // IT_GLASS
#include <algorithm>
#include <cstring>

namespace pot {

Tuning T;

bool loadTuning(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return false;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char key[64] = {};
        float v = 0;
        if (line[0] == '#' || sscanf(line, " %63[a-z_] = %f", key, &v) != 2) continue;
        if (!strcmp(key, "dry_seconds")) T.dry = std::max(1.0f, v);
        else if (!strcmp(key, "steady_seconds")) T.steady = std::max(1.0f, v);
        else if (!strcmp(key, "hard_seconds")) T.hard = std::max(1.0f, v);
        else if (!strcmp(key, "batch")) T.batch = std::max(2, std::min(KILN_SLOTS, (int)v));
        else if (!strcmp(key, "page_paper")) T.pagePaper = std::max(0, (int)v);
        else if (!strcmp(key, "book_paper")) T.bookPaper = std::max(0, (int)v);
        else if (!strcmp(key, "copy_range")) T.copyRange = std::max(2.0f, v);
    }
    fclose(f);
    return true;
}

// ---------------- greenware ----------------
bool isGreenware(int item) { return item == IT_POT_WET || item == IT_POT_LEATHER || item == IT_POT_DRY; }
int greenItem(int dry) { return dry == WET ? IT_POT_WET : dry == LEATHER ? IT_POT_LEATHER : IT_POT_DRY; }
int dryOf(int item) { return item == IT_POT_DRY ? DRY : item == IT_POT_LEATHER ? LEATHER : WET; }
const char* dryName(int dry) { return dry == DRY ? "fully dried" : dry == LEATHER ? "leather-hard (still damp)" : "wet"; }

// ---------------- rack ----------------
void rackNormalize(Rack& r) {
    for (int i = 0; i < RACK_SLOTS; i++) {
        Slot& s = r.s[i];
        if (s.item < 0 || !isGreenware(s.item)) { r.t[i] = 0; r.last[i] = s.item; continue; }
        if (s.item == r.last[i]) continue;  // the same pot, still drying
        int d = dryOf(s.item);
        r.t[i] = d == WET ? 0.0f : d == LEATHER ? T.dry * 0.5f : T.dry;
        r.last[i] = s.item;
    }
}
void rackTick(Rack& r, float dt, bool paused) {
    rackNormalize(r);
    for (int i = 0; i < RACK_SLOTS; i++) {
        Slot& s = r.s[i];
        if (s.item < 0 || !isGreenware(s.item) || s.item == IT_POT_DRY) continue;
        if (!paused) r.t[i] += dt;
        int want = r.t[i] >= T.dry ? DRY : r.t[i] >= T.dry * 0.5f ? LEATHER : WET;
        if (want > dryOf(s.item)) { s.item = (int16_t)greenItem(want); r.last[i] = s.item; }
    }
}
float rackFrac(const Rack& r, int i) {
    if (r.s[i].item < 0 || !isGreenware(r.s[i].item)) return 0;
    if (r.s[i].item == IT_POT_DRY) return 1;
    return std::min(1.0f, r.t[i] / T.dry);
}
bool rackPut(Rack& r, int item) {
    if (!isGreenware(item)) return false;
    for (int i = 0; i < RACK_SLOTS; i++)
        if (r.s[i].item < 0) { r.s[i] = Slot{(int16_t)item, 1}; rackNormalize(r); return true; }
    return false;
}
std::vector<Slot> rackDismantle(Rack& r) {
    std::vector<Slot> out;
    for (auto& s : r.s) if (s.item >= 0 && s.count > 0) out.push_back(s);
    r = Rack{};
    return out;
}

// ---------------- kiln ----------------
bool isKilnFuel(int item) { return isLogItem(item); }
const char* kilnCantStart(const Kiln& k) {
    if (k.phase == FIRING) return "Already firing";
    if (k.phase == DONE) return "Unload the last firing first";
    bool any = false;
    for (auto& s : k.ware) any |= s.item >= 0;
    if (!any) return "Load a pot or sand first";
    if (k.fuel.item < 0 || !isKilnFuel(k.fuel.item) || k.fuel.count < 1) return "Needs a log for fuel";
    return nullptr;
}
bool kilnStart(Kiln& k) {
    if (kilnCantStart(k)) return false;
    if (--k.fuel.count <= 0) k.fuel = Slot{};  // one log per firing, however full the kiln is
    k.phase = FIRING;
    k.t = 0;
    k.tMax = k.mode == HARD ? T.hard : T.steady;
    for (int i = 0; i < KILN_SLOTS; i++) { k.outcome[i] = O_NONE; k.loadedDry[i] = (uint8_t)(k.ware[i].item >= 0 ? dryOf(k.ware[i].item) : 0); }
    return true;
}
bool isGlassSand(int item) { return item == IT_SAND || item == blockItem(B_SILICA_SAND); }
bool kilnLoadable(int item) { return isGreenware(item) || isGlassSand(item); }
bool kilnTick(Kiln& k, float dt, TrialLog& log) {
    if (k.phase != FIRING) return false;
    k.t += dt;
    if (k.t < k.tMax) return false;
    k.t = k.tMax;
    int tally[3][5] = {};
    for (int i = 0; i < KILN_SLOTS; i++) {
        Slot& s = k.ware[i];
        if (s.item < 0) { k.outcome[i] = O_NONE; continue; }
        if (isGlassSand(s.item)) {  // (not a pottery trial)
            k.loadedDry[i] = 0;
            if (k.mode == HARD) { k.outcome[i] = O_GLASS; s.item = (int16_t)IT_GLASS; }
            else k.outcome[i] = O_SAND_COOL;
            continue;
        }
        int d = dryOf(s.item);
        int o = d == WET ? O_BURST_WET : d == LEATHER ? O_CRACK_DAMP : k.mode == HARD ? O_CRACK_HEAT : O_INTACT;
        k.outcome[i] = (uint8_t)o;
        k.loadedDry[i] = (uint8_t)d;
        s = Slot{(int16_t)(o == O_INTACT ? IT_POT : IT_SHARDS), 1};
        tally[d][o]++;
    }
    for (int d = 0; d < 3; d++)
        for (int o = 0; o < 5; o++)
            if (tally[d][o]) log.add(d, k.mode, o, tally[d][o]);
    k.phase = DONE;
    return true;
}
const char* outcomeText(int o) {
    switch (o) {
    case O_INTACT: return "Intact: a hard, ringing pot. Fill it with water to test it.";
    case O_BURST_WET: return "Burst: the wet clay boiled inside the walls and blew the pot apart.";
    case O_CRACK_DAMP: return "Cracked: it was still damp at the core; steam split the base as it heated.";
    case O_CRACK_HEAT: return "Uneven heat: the hard fire ran hotter on the firebox side than this rough kiln can even out.";
    case O_GLASS: return "Glass: the sand ran together in the hard fire and set clear as it cooled.";
    case O_SAND_COOL: return "Still sand: a steady fire isn't hot enough to melt it. Fire it hard.";
    default: return "";
    }
}
const char* outcomeShort(int o) {
    switch (o) {
    case O_INTACT: return "intact";
    case O_BURST_WET: return "burst (wet)";
    case O_CRACK_DAMP: return "cracked (damp)";
    case O_CRACK_HEAT: return "cracked (uneven heat)";
    case O_GLASS: return "glass";
    case O_SAND_COOL: return "not hot enough";
    default: return "";
    }
}
bool kilnLoad(Kiln& k, int item) {
    if (k.phase != IDLE || !kilnLoadable(item)) return false;
    if (isGlassSand(item))
        for (auto& s : k.ware)
            if (s.item == item && s.count < GLASS_SAND) { s.count++; return true; }
    for (auto& s : k.ware)
        if (s.item < 0) { s = Slot{(int16_t)item, 1}; return true; }
    return false;
}
int kilnTakeSlot(Kiln& k, int i, Inv& inv) {
    if (k.phase == FIRING || i < 0 || i >= KILN_SLOTS) return 0;
    Slot& s = k.ware[i];
    if (s.item < 0) return 0;
    int n = std::min((int)s.count, inv.room(s.item));
    if (n <= 0) return 0;
    int left = inv.add(s.item, n);
    n -= left;
    s.count = (int16_t)(s.count - n);
    if (s.count <= 0) { s = Slot{}; k.outcome[i] = O_NONE; }
    if (k.phase == DONE) {
        bool any = false;
        for (auto& w : k.ware) any |= w.item >= 0;
        if (!any) { k.phase = IDLE; k.t = 0; }
    }
    return n;
}
int kilnTakeAll(Kiln& k, Inv& inv) {
    int n = 0;
    for (int i = 0; i < KILN_SLOTS; i++) n += kilnTakeSlot(k, i, inv);
    return n;
}
std::vector<Slot> kilnDismantle(Kiln& k) {
    std::vector<Slot> out;
    for (auto& s : k.ware) if (s.item >= 0 && s.count > 0) out.push_back(s);
    if (k.fuel.item >= 0 && k.fuel.count > 0) out.push_back(k.fuel);
    k = Kiln{};
    return out;
}

// ---------------- trials ----------------
uint32_t TrialLog::add(int dry, int mode, int outcome, int n) {
    for (auto& t : v)
        if (t.dry == dry && t.mode == mode && t.outcome == outcome) { t.count = (uint16_t)std::min(60000, t.count + n); return t.id; }
    Trial t;
    t.id = next++;
    t.dry = (uint8_t)dry; t.mode = (uint8_t)mode; t.outcome = (uint8_t)outcome;
    t.count = (uint16_t)n;
    v.push_back(t);
    return t.id;
}
Trial* TrialLog::intact() {
    for (auto& t : v) if (t.outcome == O_INTACT) return &t;
    return nullptr;
}
bool TrialLog::verified() const {
    for (auto& t : v) if (t.outcome == O_INTACT && t.verified) return true;
    return false;
}
bool TrialLog::hasUnrecorded() const {
    for (auto& t : v) if (t.recordedCount < t.count || (t.verified && !t.methodRecorded)) return true;
    return false;
}

// ---------------- documents ----------------
int newDoc(std::vector<Doc>& docs, int kind, const std::string& title) {
    if ((int)docs.size() >= MAX_DOCS) return -1;
    Doc d;
    d.kind = (uint8_t)kind;
    d.title = title;
    docs.push_back(d);
    return ID_DOC + (int)docs.size() - 1;
}
Doc* docOf(std::vector<Doc>& docs, int item) {
    if (!isDocItem(item) || item == ID_NEW_NOTEBOOK) return nullptr;
    int k = item - ID_DOC;
    return k < (int)docs.size() ? &docs[k] : nullptr;
}
bool docPut(Doc& d, const Entry& e) {
    for (auto& x : d.e)
        if (x.key == e.key) {
            if (x.title == e.title && x.body == e.body && x.count == e.count) return false;
            x = e;
            return true;
        }
    d.e.push_back(e);
    return true;
}
const Entry* docFind(const Doc& d, const char* key) {
    for (auto& x : d.e) if (x.key == key) return &x;
    return nullptr;
}
bool docHasMethod(const Doc& d) { return docFind(d, "method:pot") != nullptr; }
std::string docName(const Doc& d) {
    int n = 0;
    for (auto& e : d.e) n += e.type != E_TOC;
    char b[160];
    if (d.kind == NOTEBOOK) snprintf(b, sizeof b, "Field notebook (%d %s)", n, n == 1 ? "entry" : "entries");
    else if (d.kind == PAGE) snprintf(b, sizeof b, "Page: %s", d.e.empty() ? "blank" : d.e[0].title.c_str());
    else snprintf(b, sizeof b, "Book: %s (%d %s)", d.title.c_str(), n, n == 1 ? "entry" : "entries");
    return b;
}

bool (*studyHook)(int item, Entry& e) = nullptr;
Entry studyEntry(int item, bool* ok) {
    Entry e;
    *ok = true;
    e.type = E_OBS;
    if (item == IT_CLAY) {
        e.key = "obs:clay";
        e.title = "Common clay (riverbank)";
        e.body = "Grey-brown, fine and sticky when wet. It takes and holds a shape, and stiffens as it dries in the air. "
                 "A dried lump softens again in water; a lump that has been in a fire stays hard.\n"
                 "Worth trying: shaping a pot, letting it dry right through, then firing it. "
                 "Also: daubing the stones of a kiln so it holds its heat.";
    } else if (item == IT_POT || item == IT_POT_WATER) {
        e.key = "obs:pot";
        e.title = "Fired clay pot";
        e.body = "Hard, rings when tapped, and no longer softens in water. Pots like this could carry and store water.";
    } else if (item == IT_SHARDS) {
        e.key = "obs:shards";
        e.title = "Pottery shards";
        e.body = "Fired clay, broken. The break shows the core: a dark, blistered core means it went into the fire damp. "
                 "Crushed, it might temper fresh clay.";
    } else if (isGreenware(item)) {
        e.key = "obs:greenware";
        e.title = "Unfired pot";
        e.body = "Wet clay is dark; as it dries it turns pale and light. Leather-hard pots are firm but still cool and damp to the touch.";
    } else if (item == IT_SAND) {
        e.key = "obs:sand";
        e.title = "Sand";
        e.body = "Gritty and loose; it won't hold a shape by itself. Mixed into clay it might keep pots from shrinking and cracking.";
    } else if (item == IT_STONE) {
        e.key = "obs:stone";
        e.title = "River stone";
        e.body = "Hard and heavy; it doesn't burn or crack in a campfire. Good for a fire pit or the walls of a kiln.";
    } else if (!(studyHook && studyHook(item, e))) {
        *ok = false;
    }
    return e;
}
Entry trialEntry(const Trial& t) {
    Entry e;
    e.type = E_TRIAL;
    char k[48];
    snprintf(k, sizeof k, "trial:pot:%d:%d", t.dry, t.mode);
    e.key = k;
    e.title = std::string("Trial: pot, ") + (t.dry == DRY ? "dried" : t.dry == LEATHER ? "leather-hard" : "wet") + ", " + (t.mode == HARD ? "hard fire" : "steady fire");
    char b[400];
    snprintf(b, sizeof b, "Sample: common clay, one lump.\nDrying: %s.\nFiring: %s, rough stone-and-clay kiln, one log.\nResult: %s\nSeen %d time%s.",
             dryName(t.dry), t.mode == HARD ? "hard and fast" : "steady", outcomeText(t.outcome), t.count, t.count == 1 ? "" : "s");
    e.body = b;
    e.count = t.count;
    return e;
}
Entry methodEntry() {
    Entry e;
    e.type = E_METHOD;
    e.key = "method:pot";
    e.title = "Verified: clay pot";
    e.body = "1. Shape one lump of common clay on the potter's bench.\n"
             "2. Dry it on a rack until it is pale all over (wet, then leather-hard, then dry).\n"
             "3. Fire it steady in the kiln: one log per firing, up to three pots.\n"
             "Tested: the fired pot holds water.\n"
             "With a pot former, three can be shaped at once by this method.";
    return e;
}
int recordPending(Doc& nb, TrialLog& log) {
    int n = 0;
    for (auto& t : log.v) {
        if (t.recordedCount < t.count) { n += docPut(nb, trialEntry(t)); t.recordedCount = t.count; }
        if (t.verified && !t.methodRecorded) { n += docPut(nb, methodEntry()); t.methodRecorded = 1; }
    }
    return n;
}
Doc makePage(const Entry& e) {
    Doc d;
    d.kind = PAGE;
    d.title = e.title;
    d.e.push_back(e);
    return d;
}
Doc makeBook(const Doc& nb) {
    Doc d;
    d.kind = BOOK;
    bool potNotes = docFind(nb, "method:pot") || docFind(nb, "obs:clay");
    d.title = potNotes ? "Clay and pottery" : "Workshop notes";
    std::vector<const Entry*> pick;
    for (auto& e : nb.e) if (e.type == E_OBS || e.type == E_METHOD) pick.push_back(&e);
    if (pick.empty()) for (auto& e : nb.e) if (e.type != E_TOC) pick.push_back(&e);
    Entry toc;
    toc.type = E_TOC;
    toc.key = "toc";
    toc.title = "Contents";
    for (size_t i = 0; i < pick.size(); i++) {
        char b[160];
        snprintf(b, sizeof b, "%d. %s\n", (int)i + 1, pick[i]->title.c_str());
        toc.body += b;
    }
    d.e.push_back(toc);
    for (auto* e : pick) d.e.push_back(*e);
    return d;
}

// ---------------- save / load ----------------
template <class X> static void W1(FILE* f, const X& v) { fwrite(&v, sizeof(X), 1, f); }
template <class X> static bool R1(FILE* f, X& v) { return fread(&v, sizeof(X), 1, f) == 1; }
static void WS(FILE* f, const std::string& s) { uint32_t n = (uint32_t)s.size(); W1(f, n); if (n) fwrite(s.data(), 1, n, f); }
static bool RS(FILE* f, std::string& s) {
    uint32_t n = 0;
    if (!R1(f, n) || n > (1u << 20)) return false;
    s.assign(n, ' ');
    return n == 0 || fread(&s[0], 1, n, f) == n;
}
void save(FILE* f, const State& s) {
    uint32_t magic = 0x31544F50, ver = 1;  // "POT1"
    W1(f, magic); W1(f, ver);
    uint32_t n = (uint32_t)s.racks.size();
    W1(f, n);
    for (auto& kv : s.racks) { W1(f, kv.first); W1(f, kv.second); }
    n = (uint32_t)s.kilns.size();
    W1(f, n);
    for (auto& kv : s.kilns) { W1(f, kv.first); W1(f, kv.second); }
    W1(f, s.trials.next);
    n = (uint32_t)s.trials.v.size();
    W1(f, n);
    for (auto& t : s.trials.v) W1(f, t);
    n = (uint32_t)s.docs.size();
    W1(f, n);
    for (auto& d : s.docs) {
        W1(f, d.kind);
        WS(f, d.title);
        uint32_t m = (uint32_t)d.e.size();
        W1(f, m);
        for (auto& e : d.e) { WS(f, e.key); WS(f, e.title); WS(f, e.body); W1(f, e.type); W1(f, e.count); }
    }
}
bool load(FILE* f, State& s) {
    s.clear();
    uint32_t magic = 0, ver = 0, n = 0;
    if (!R1(f, magic) || !R1(f, ver) || magic != 0x31544F50 || ver != 1) return false;
    if (!R1(f, n) || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) { int64_t k; Rack r; if (!R1(f, k) || !R1(f, r)) return false; s.racks[k] = r; }
    if (!R1(f, n) || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) { int64_t k; Kiln kl; if (!R1(f, k) || !R1(f, kl)) return false; s.kilns[k] = kl; }
    if (!R1(f, s.trials.next) || !R1(f, n) || n > 100000) return false;
    s.trials.v.resize(n);
    for (auto& t : s.trials.v) if (!R1(f, t)) return false;
    if (!R1(f, n) || n > (uint32_t)MAX_DOCS) return false;
    s.docs.resize(n);
    for (auto& d : s.docs) {
        uint32_t m = 0;
        if (!R1(f, d.kind) || !RS(f, d.title) || !R1(f, m) || m > 10000) return false;
        d.e.resize(m);
        for (auto& e : d.e) if (!RS(f, e.key) || !RS(f, e.title) || !RS(f, e.body) || !R1(f, e.type) || !R1(f, e.count)) return false;
    }
    return true;
}

// ---------------- actions ----------------
static Doc* tableNotebook(std::vector<Slot>& table, State& s) {
    if (table.size() < TABLE_SLOTS) table.resize(TABLE_SLOTS);
    Doc* d = docOf(s.docs, table[0].item);
    return d && d->kind == NOTEBOOK ? d : nullptr;
}
// Hand the table's notebook and sample back if they fit; otherwise they stay safely on the table.
static bool returnFromTable(std::vector<Slot>& table, Inv& inv) {
    bool all = true;
    for (int i = 0; i < TABLE_SLOTS; i++) {
        Slot& sl = table[i];
        if (sl.item < 0) continue;
        if (inv.room(sl.item) >= sl.count) { inv.add(sl.item, sl.count); sl = Slot{}; }
        else all = false;
    }
    return all;
}
Result study(std::vector<Slot>& table, State& s, Inv& inv) {
    Doc* nb = tableNotebook(table, s);
    if (!nb) return {false, "Put your field notebook on the table first."};
    std::string m;
    int wrote = recordPending(*nb, s.trials);
    if (wrote) m = TR("You write up your kiln results. ");
    if (table[1].item >= 0) {
        bool ok;
        Entry e = studyEntry(table[1].item, &ok);
        if (!ok) m += TR("Nothing useful to note about that yet. ");
        else if (docFind(*nb, e.key.c_str())) { docPut(*nb, e); m += TRF("You reopen your notes: %s. ", TR(e.title.c_str())); }
        else { docPut(*nb, e); m += TRF("New notebook entry: %s. ", TR(e.title.c_str())); }
    } else if (!wrote) return {false, "Put a sample next to the notebook to study it."};
    m += TR(returnFromTable(table, inv) ? "You pick everything back up." : "Your pack is full, so it stays on the table.");
    return {true, m};
}
Result copyToPage(std::vector<Slot>& table, State& s, int idx, Inv& inv) {
    Doc* nb = tableNotebook(table, s);
    if (!nb) return {false, "Put your field notebook on the table first."};
    if (idx < 0 || idx >= (int)nb->e.size()) return {false, "Pick an entry to copy."};
    if (inv.count(IT_PAPER) < T.pagePaper) return {false, "You need blank paper."};
    if (inv.room(ID_DOC) < 1) return {false, "No room in your pack for the page."};
    if ((int)s.docs.size() >= MAX_DOCS) return {false, "No more pages can be written."};
    Entry e = nb->e[idx];  // copy before the document list grows
    inv.remove(IT_PAPER, T.pagePaper);
    int id = newDoc(s.docs, PAGE, e.title);
    s.docs.back() = makePage(e);
    inv.add(id, 1);
    return {true, TRF("You copy \"%s\" onto a loose page. Pin it up in an item frame.", TR(e.title.c_str()))};
}
Result bindBook(std::vector<Slot>& table, State& s, Inv& inv) {
    Doc* nb = tableNotebook(table, s);
    if (!nb) return {false, "Put your field notebook on the table first."};
    if (nb->e.empty()) return {false, "Your notebook has nothing to copy yet."};
    if (inv.count(IT_PAPER) < T.bookPaper) return {false, TRF("Binding a book takes %d blank paper.", (int)T.bookPaper)};
    if (inv.room(ID_DOC) < 1) return {false, "No room in your pack for the book."};
    if ((int)s.docs.size() >= MAX_DOCS) return {false, "No more books can be written."};
    Doc b = makeBook(*nb);
    inv.remove(IT_PAPER, T.bookPaper);
    int id = newDoc(s.docs, BOOK, b.title);
    s.docs.back() = b;
    inv.add(id, 1);
    return {true, TRF("You bind \"%s\" with a table of contents. Put it somewhere in the workshop.", TR(b.title.c_str()))};
}
Result copyInto(Doc& nb, const Doc& src) {
    if (nb.kind != NOTEBOOK) return {false, "That isn't a notebook."};
    int n = 0;
    for (auto& e : src.e) if (e.type != E_TOC) n += docPut(nb, e);
    return {n > 0, n > 0 ? (n == 1 ? TRF("Copied %d entry into your notebook.", n) : TRF("Copied %d entries into your notebook.", n)) : std::string(TR("Your notebook already has all of that."))};
}
const char* batchBlocked(Inv& inv, bool methodHere) {
    if (inv.count(IT_FORMER) < 1) return "Needs a pot former in your pack";
    if (!methodHere) return "Needs the verified method: in your notebook, or a written copy pinned near this bench";
    if (inv.count(IT_CLAY) < T.batch) return "Not enough clay";
    if (inv.room(IT_POT_WET) < T.batch) return "No room in your pack";
    return nullptr;
}
Result shapePots(Inv& inv, int n, bool methodHere) {
    if (n > 1) {
        if (const char* why = batchBlocked(inv, methodHere)) return {false, why};
        n = T.batch;
    }
    if (inv.count(IT_CLAY) < n) return {false, "You need clay. Dig it from a riverbank."};
    if (inv.room(IT_POT_WET) < n) return {false, "No room in your pack."};
    inv.remove(IT_CLAY, n);
    inv.add(IT_POT_WET, n);
    return {true, n > 1 ? "You press three pots in the former. Set them on a rack to dry." : "You throw a pot. It's wet: set it on a drying rack."};
}
Result waterTest(State& s, Doc* nb) {
    Trial* t = s.trials.intact();
    if (!t) return {true, "The pot holds water."};
    bool first = !t->verified;
    t->verified = 1;
    std::string m = first ? "The pot holds water: the method works. " : "The pot holds water. ";
    if (nb && nb->kind == NOTEBOOK) {
        int w = recordPending(*nb, s.trials);
        if (!docHasMethod(*nb)) { docPut(*nb, methodEntry()); w++; }
        t->methodRecorded = 1;
        if (w) m += "You note the method in your notebook.";
    } else if (first) m += "Nothing to write in: note it at the study table with your notebook.";
    return {true, m};
}
Result noteResults(State& s, Doc* nb) {
    if (!s.trials.hasUnrecorded()) return {false, ""};
    if (!nb || nb->kind != NOTEBOOK) return {false, "Not written down: you carry no notebook. Write it up at the study table later."};
    int w = recordPending(*nb, s.trials);
    return {w > 0, w > 0 ? "You note the results in your notebook." : ""};
}

}  // namespace pot
