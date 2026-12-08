#pragma once
// Pottery and field notes: the rules and state of the clay-to-pot loop, with no window, GPU or game globals,
// so tests/pottery_test.cpp can drive it headless. The game side (pieces, input, drawing) is in pottery.cpp.
#include "slot.h"
#include "blocks.h"  // item ids
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

// Written documents (notebooks, loose pages, bound books) are unique items: ID_DOC + index (blocks.h).

namespace pot {

// Design targets, kept as data so playtests can change them (pottery.cfg next to the exe overrides these).
struct Tuning {
    float dry = 150;     // seconds on a rack from wet to fully dry (leather-hard at half)
    float steady = 90;   // seconds for a steady firing
    float hard = 45;     // seconds for a hard firing (fast, but too much for a rough kiln)
    int batch = 3;       // pots shaped at once with a former
    int pagePaper = 1, bookPaper = 3;
    float copyRange = 8;  // a pinned copy within this many blocks of a bench counts as "at the station"
};
extern Tuning T;
bool loadTuning(const char* path);  // key = value lines; false if the file isn't there

// What the game's backpack (or a test's fake one) offers the pottery rules.
struct Inv {
    virtual int count(int item) = 0;
    virtual bool remove(int item, int n) = 0;   // all or nothing
    virtual int room(int item) = 0;             // how many more of this item would fit
    virtual int add(int item, int n) = 0;       // returns what did not fit
    virtual ~Inv() {}
};

// ---------------- greenware ----------------
enum Dry : uint8_t { WET, LEATHER, DRY };
bool isGreenware(int item);
int greenItem(int dry);
int dryOf(int item);
const char* dryName(int dry);

// ---------------- drying rack ----------------
constexpr int RACK_SLOTS = 3;
struct Rack {
    Slot s[RACK_SLOTS];
    float t[RACK_SLOTS] = {0, 0, 0};          // seconds of drying so far
    int16_t last[RACK_SLOTS] = {-1, -1, -1};  // item the time belongs to
};
void rackNormalize(Rack& r);          // after slots changed by hand: drying time follows each pot's dryness
void rackTick(Rack& r, float dt, bool paused);
float rackFrac(const Rack& r, int i);  // 0..1
bool rackPut(Rack& r, int item);       // one greenware pot into the first free slot
std::vector<Slot> rackDismantle(Rack& r);

// ---------------- kiln ----------------
constexpr int KILN_SLOTS = 3;
enum Mode : uint8_t { STEADY, HARD };
enum Phase : uint8_t { IDLE, FIRING, DONE };
enum Outcome : uint8_t { O_NONE, O_INTACT, O_BURST_WET, O_CRACK_DAMP, O_CRACK_HEAT, O_GLASS, O_SAND_COOL };
struct Kiln {
    Slot ware[KILN_SLOTS];
    Slot fuel;
    uint8_t mode = STEADY, phase = IDLE;
    uint8_t outcome[KILN_SLOTS] = {0, 0, 0};
    uint8_t loadedDry[KILN_SLOTS] = {0, 0, 0};
    float t = 0, tMax = 0;
};
bool isKilnFuel(int item);
// Sand melts into glass in a hard firing (a steady one isn't hot enough); a kiln slot takes up to GLASS_SAND of it.
constexpr int GLASS_SAND = 8;
bool isGlassSand(int item);
bool kilnLoadable(int item);  // greenware or glass sand
const char* kilnCantStart(const Kiln& k);  // nullptr when it can be lit
struct TrialLog;
bool kilnStart(Kiln& k);
bool kilnTick(Kiln& k, float dt, TrialLog& log);  // true on the tick a firing finishes
const char* outcomeText(int o);
const char* outcomeShort(int o);
bool kilnLoad(Kiln& k, int item);                 // one greenware pot (or one sand) into a free ware slot (idle only)
int kilnTakeSlot(Kiln& k, int i, Inv& inv);       // unload one slot into the pack; returns how many moved
int kilnTakeAll(Kiln& k, Inv& inv);
std::vector<Slot> kilnDismantle(Kiln& k);         // everything inside, exactly once; a firing in progress is lost (the fuel is spent)

// ---------------- trials ----------------
struct Trial {
    uint32_t id = 0;
    uint8_t dry = 0, mode = 0, outcome = 0, verified = 0;
    uint16_t count = 0, recordedCount = 0;  // results seen, and how many of them are written in a notebook
    uint8_t methodRecorded = 0, pad = 0;
};
struct TrialLog {
    std::vector<Trial> v;
    uint32_t next = 1;
    uint32_t add(int dry, int mode, int outcome, int n);  // identical results add to a count
    Trial* intact();                                      // the successful method, if one has been fired
    bool verified() const;
    bool hasUnrecorded() const;
};

// ---------------- written knowledge ----------------
enum DocKind : uint8_t { NOTEBOOK, PAGE, BOOK };
enum EntryType : uint8_t { E_OBS, E_TRIAL, E_METHOD, E_TOC };
struct Entry {
    std::string key, title, body;
    uint8_t type = E_OBS;
    uint16_t count = 1;
};
struct Doc {
    uint8_t kind = NOTEBOOK;
    std::string title;
    std::vector<Entry> e;  // a page or book holds copies fixed as of writing
};
int newDoc(std::vector<Doc>& docs, int kind, const std::string& title);  // returns the item id, -1 if the list is full
Doc* docOf(std::vector<Doc>& docs, int item);
bool docPut(Doc& d, const Entry& e);  // add or update by key; true if anything changed
const Entry* docFind(const Doc& d, const char* key);
bool docHasMethod(const Doc& d);      // a verified pot method
std::string docName(const Doc& d);
Entry studyEntry(int sampleItem, bool* ok);
// (v117) Studying anything else: the game fills the entry (research.cpp); unset in the headless tests.
extern bool (*studyHook)(int item, Entry& e);
Entry trialEntry(const Trial& t);
Entry methodEntry();
int recordPending(Doc& nb, TrialLog& log);  // write up results not yet in any notebook; returns entries changed
Doc makePage(const Entry& e);
Doc makeBook(const Doc& nb);

// Everything pottery keeps, saved with the world.
struct State {
    std::unordered_map<int64_t, Rack> racks;  // by piece key
    std::unordered_map<int64_t, Kiln> kilns;
    TrialLog trials;
    std::vector<Doc> docs;
    void clear() { racks.clear(); kilns.clear(); trials = TrialLog{}; docs.clear(); }
};
void save(FILE* f, const State& s);
bool load(FILE* f, State& s);

// ---------------- actions ----------------
struct Result { bool ok; std::string msg; };
// Study table slots: 0 the field notebook, 1 a sample. Studying never uses up the sample.
constexpr int TABLE_SLOTS = 2;
Result study(std::vector<Slot>& table, State& s, Inv& inv);
Result copyToPage(std::vector<Slot>& table, State& s, int entryIdx, Inv& inv);
Result bindBook(std::vector<Slot>& table, State& s, Inv& inv);
// Copy a page or book's entries into a notebook (makes the method portable).
Result copyInto(Doc& nb, const Doc& src);
// Potter's bench: one pot from one clay, or a batch with a former once the method is known here.
const char* batchBlocked(Inv& inv, bool methodHere);
Result shapePots(Inv& inv, int n, bool methodHere);
// The water test: an intact pot holds water. Confirms the method, and writes it into a carried notebook.
Result waterTest(State& s, Doc* carriedNotebook);
// Results fired with no notebook along: noted in one if the player carries it now.
Result noteResults(State& s, Doc* carriedNotebook);

}  // namespace pot
