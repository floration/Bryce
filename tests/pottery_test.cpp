// Headless tests for the pottery loop: state, inventory transfers and save/reload. No window or GPU.
// Build and run:  tests\run_tests.bat   (or: g++ -std=c++17 -Isrc tests/pottery_test.cpp src/pottery_core.cpp -o pottery_test)
#include "../src/pottery_core.h"
#include "../src/build.h"
#include <cstdio>
#include <cstdlib>
#include <map>

static int g_fail = 0, g_pass = 0;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

// A small backpack with real stack limits (documents 1, pots 8, the rest 64).
struct FakeInv : pot::Inv {
    std::vector<Slot> s;
    explicit FakeInv(int n) : s(n) {}
    static int maxOf(int item) { return isDocItem(item) || item == IT_FORMER ? 1 : pot::isGreenware(item) || item == IT_POT || item == IT_POT_WATER ? 8 : 64; }
    int count(int item) override { int c = 0; for (auto& x : s) if (x.item == item) c += x.count; return c; }
    bool remove(int item, int n) override {
        if (count(item) < n) return false;
        for (auto& x : s) if (x.item == item && n > 0) { int k = std::min(n, (int)x.count); x.count -= k; n -= k; if (!x.count) x = Slot{}; }
        return true;
    }
    int room(int item) override { int r = 0, m = maxOf(item); for (auto& x : s) r += x.item < 0 ? m : x.item == item ? m - x.count : 0; return r; }
    int add(int item, int n) override {
        int m = maxOf(item);
        for (auto& x : s) if (n > 0 && x.item == item && x.count < m) { int k = std::min(n, m - x.count); x.count += k; n -= k; }
        for (auto& x : s) if (n > 0 && x.item < 0) { int k = std::min(n, m); x = Slot{(int16_t)item, (int16_t)k}; n -= k; }
        return n;
    }
    int docs() { int c = 0; for (auto& x : s) c += isDocItem(x.item); return c; }
    void fillJunk() { for (auto& x : s) if (x.item < 0) x = Slot{(int16_t)IT_DIRT, 64}; }
};

static int kilnCount(const pot::Kiln& k, int item) { int c = 0; for (auto& s : k.ware) if (s.item == item) c += s.count; return c; }

static void testStudy() {
    pot::State st;
    FakeInv inv(6);
    int nb = pot::newDoc(st.docs, pot::NOTEBOOK, "Field notebook");
    std::vector<Slot> table(pot::TABLE_SLOTS);
    table[0] = Slot{(int16_t)nb, 1};
    table[1] = Slot{(int16_t)IT_CLAY, 1};
    auto r = pot::study(table, st, inv);
    CHECK(r.ok);
    CHECK(pot::docFind(st.docs[0], "obs:clay") != nullptr);
    CHECK(inv.count(IT_CLAY) == 1);  // the sample comes back: no net loss
    CHECK(inv.count(nb) == 1);
    CHECK(table[0].item < 0 && table[1].item < 0);
    // Studying again reopens the same entry (no duplicate, still no cost).
    inv.remove(IT_CLAY, 1); inv.remove(nb, 1);
    table[0] = Slot{(int16_t)nb, 1}; table[1] = Slot{(int16_t)IT_CLAY, 1};
    r = pot::study(table, st, inv);
    CHECK(r.ok && st.docs[0].e.size() == 1);
    // Full pack: the items stay on the table, nothing is lost.
    inv.remove(IT_CLAY, 1); inv.remove(nb, 1);
    inv.fillJunk();
    table[0] = Slot{(int16_t)nb, 1}; table[1] = Slot{(int16_t)IT_CLAY, 1};
    r = pot::study(table, st, inv);
    CHECK(r.ok && table[0].item == nb && table[1].item == IT_CLAY);
    // Study never grants a recipe.
    CHECK(!pot::docHasMethod(st.docs[0]));
}

static void testRack() {
    pot::Rack r;
    CHECK(pot::rackPut(r, IT_POT_WET));
    pot::rackTick(r, pot::T.dry * 0.25f, false);
    CHECK(r.s[0].item == IT_POT_WET);
    pot::rackTick(r, pot::T.dry * 0.3f, false);
    CHECK(r.s[0].item == IT_POT_LEATHER);
    float before = r.t[0];
    pot::rackTick(r, 100, true);  // rain: paused
    CHECK(r.t[0] == before);
    // Reload keeps the elapsed drying.
    FILE* f = tmpfile();
    pot::State st;
    st.racks[42] = r;
    pot::save(f, st);
    rewind(f);
    pot::State back;
    CHECK(pot::load(f, back));
    fclose(f);
    CHECK(back.racks.count(42) && back.racks[42].t[0] == before && back.racks[42].s[0].item == IT_POT_LEATHER);
    pot::rackTick(back.racks[42], pot::T.dry, false);
    CHECK(back.racks[42].s[0].item == IT_POT_DRY && pot::rackFrac(back.racks[42], 0) == 1.0f);
    // Taking a leather-hard pot off and putting it back starts it at half dry, not from scratch.
    pot::Rack r2;
    pot::rackPut(r2, IT_POT_LEATHER);
    CHECK(pot::rackFrac(r2, 0) == 0.5f);
    auto out = pot::rackDismantle(r2);
    CHECK(out.size() == 1 && out[0].item == IT_POT_LEATHER && r2.s[0].item < 0);
}

static void testKilnOutcomes() {
    pot::TrialLog log;
    pot::Kiln k;
    CHECK(pot::kilnCantStart(k) != nullptr);
    CHECK(pot::kilnLoad(k, IT_POT_WET));
    CHECK(pot::kilnLoad(k, IT_POT_DRY));
    CHECK(pot::kilnLoad(k, IT_POT_LEATHER));
    CHECK(!pot::kilnLoad(k, IT_POT_DRY));  // three at most
    CHECK(pot::kilnCantStart(k) != nullptr);  // no fuel
    k.fuel = Slot{(int16_t)IT_LOG, 2};
    CHECK(pot::kilnStart(k));
    CHECK(k.fuel.count == 1);  // one log per firing
    CHECK(!pot::kilnLoad(k, IT_POT_DRY));  // closed while firing
    FakeInv inv(4);
    CHECK(pot::kilnTakeSlot(k, 0, inv) == 0);  // can't open it mid-firing
    CHECK(!pot::kilnTick(k, pot::T.steady * 0.5f, log));
    CHECK(pot::kilnTick(k, pot::T.steady, log));
    CHECK(k.phase == pot::DONE);
    CHECK(k.outcome[0] == pot::O_BURST_WET && k.outcome[1] == pot::O_INTACT && k.outcome[2] == pot::O_CRACK_DAMP);
    CHECK(kilnCount(k, IT_POT) == 1 && kilnCount(k, IT_SHARDS) == 2);
    CHECK(!pot::kilnTick(k, 999, log));  // finished: more time makes nothing more
    CHECK(kilnCount(k, IT_POT) == 1 && kilnCount(k, IT_SHARDS) == 2);
    CHECK(log.v.size() == 3);
    // Hard fire cracks even a dry pot in a rough kiln.
    pot::Kiln h;
    pot::kilnLoad(h, IT_POT_DRY);
    h.fuel = Slot{(int16_t)IT_BIRCH_LOG, 1};
    h.mode = pot::HARD;
    CHECK(pot::kilnStart(h) && h.fuel.item < 0);
    pot::kilnTick(h, pot::T.hard, log);
    CHECK(h.outcome[0] == pot::O_CRACK_HEAT && h.ware[0].item == IT_SHARDS);
}

static void testKilnUnloadConservation() {
    pot::TrialLog log;
    pot::Kiln k;
    for (int i = 0; i < 3; i++) pot::kilnLoad(k, IT_POT_DRY);
    k.fuel = Slot{(int16_t)IT_LOG, 1};
    pot::kilnStart(k);
    pot::kilnTick(k, pot::T.steady, log);
    // Pack with room for exactly one pot: one comes out, two stay in the kiln.
    FakeInv inv(2);
    inv.s[0] = Slot{(int16_t)IT_DIRT, 64};
    inv.s[1] = Slot{(int16_t)IT_POT, 7};
    CHECK(pot::kilnTakeAll(k, inv) == 1);
    CHECK(inv.count(IT_POT) == 8 && kilnCount(k, IT_POT) == 2 && k.phase == pot::DONE);
    // Dismantling hands back exactly what is left, once.
    auto out = pot::kilnDismantle(k);
    int pots = 0;
    for (auto& s : out) pots += s.item == IT_POT ? s.count : 0;
    CHECK(pots == 2);
    CHECK(pot::kilnDismantle(k).empty());
    // Dismantling mid-firing returns the unfired ware; the log is already burnt.
    pot::Kiln m;
    pot::kilnLoad(m, IT_POT_DRY);
    m.fuel = Slot{(int16_t)IT_LOG, 3};
    pot::kilnStart(m);
    auto out2 = pot::kilnDismantle(m);
    int dry = 0, logs = 0;
    for (auto& s : out2) { dry += s.item == IT_POT_DRY ? s.count : 0; logs += s.item == IT_LOG ? s.count : 0; }
    CHECK(dry == 1 && logs == 2);
}

static void testReloadMidFiring() {
    pot::State st;
    pot::Kiln& k = st.kilns[7];
    pot::kilnLoad(k, IT_POT_DRY);
    k.fuel = Slot{(int16_t)IT_LOG, 1};
    pot::kilnStart(k);
    pot::kilnTick(k, pot::T.steady * 0.6f, st.trials);
    FILE* f = tmpfile();
    pot::save(f, st);
    rewind(f);
    pot::State b;
    CHECK(pot::load(f, b));
    fclose(f);
    CHECK(b.kilns[7].phase == pot::FIRING && b.kilns[7].t == k.t);
    CHECK(pot::kilnTick(b.kilns[7], pot::T.steady * 0.5f, b.trials));
    CHECK(kilnCount(b.kilns[7], IT_POT) == 1);
    // Saved again after it finished, then reloaded: the pot is there once.
    FILE* g = tmpfile();
    pot::save(g, b);
    rewind(g);
    pot::State c;
    CHECK(pot::load(g, c));
    fclose(g);
    CHECK(kilnCount(c.kilns[7], IT_POT) == 1 && c.kilns[7].phase == pot::DONE);
    CHECK(!pot::kilnTick(c.kilns[7], 100, c.trials) && kilnCount(c.kilns[7], IT_POT) == 1);
}

static void testKnowledge() {
    pot::State st;
    FakeInv inv(10);
    // An experienced player fires a good pot with no notebook along: the result is kept to write up later.
    pot::Kiln k;
    pot::kilnLoad(k, IT_POT_DRY);
    k.fuel = Slot{(int16_t)IT_LOG, 1};
    pot::kilnStart(k);
    pot::kilnTick(k, pot::T.steady, st.trials);
    CHECK(st.trials.hasUnrecorded());
    auto wt = pot::waterTest(st, nullptr);
    CHECK(wt.ok && st.trials.verified());
    // Later, with a notebook at the table: the trial and the method are written in.
    int nb = pot::newDoc(st.docs, pot::NOTEBOOK, "Field notebook");
    inv.add(IT_PAPER, 4);
    std::vector<Slot> table(pot::TABLE_SLOTS);
    table[0] = Slot{(int16_t)nb, 1};
    auto r = pot::study(table, st, inv);
    CHECK(r.ok && pot::docHasMethod(st.docs[0]));
    CHECK(!st.trials.hasUnrecorded());
    // Copy the method onto a page, bind a book: 1 + 3 paper.
    table[0] = Slot{(int16_t)nb, 1};
    inv.remove(nb, 1);
    int mi = -1;
    for (size_t i = 0; i < st.docs[0].e.size(); i++) if (st.docs[0].e[i].key == "method:pot") mi = (int)i;
    CHECK(mi >= 0);
    r = pot::copyToPage(table, st, mi, inv);
    CHECK(r.ok && inv.count(IT_PAPER) == 3 && inv.docs() == 1);
    int page = -1;
    for (auto& s : inv.s) if (isDocItem(s.item)) page = s.item;
    r = pot::bindBook(table, st, inv);
    CHECK(r.ok && inv.count(IT_PAPER) == 0 && inv.docs() == 2);
    pot::Doc* bk = nullptr;
    for (auto& s : inv.s) if (isDocItem(s.item) && s.item != page) bk = pot::docOf(st.docs, s.item);
    CHECK(bk && bk->kind == pot::BOOK && bk->e.size() >= 2 && bk->e[0].type == pot::E_TOC && pot::docHasMethod(*bk));
    // Copies are fixed as of writing: later notebook edits don't change them.
    std::string before = pot::docOf(st.docs, page)->e[0].body;
    for (auto& e : st.docs[0].e) e.body = "scribbled over";
    CHECK(pot::docOf(st.docs, page)->e[0].body == before);
    // Out of paper: no page, nothing taken.
    r = pot::copyToPage(table, st, mi, inv);
    CHECK(!r.ok && inv.docs() == 2);
    // A lost notebook: a fresh one copies the method from the pinned page.
    int nb2 = pot::newDoc(st.docs, pot::NOTEBOOK, "Field notebook");
    pot::Doc* n2 = pot::docOf(st.docs, nb2);
    CHECK(!pot::docHasMethod(*n2));
    r = pot::copyInto(*n2, *pot::docOf(st.docs, page));
    CHECK(r.ok && pot::docHasMethod(*pot::docOf(st.docs, nb2)));
}

static void testShaping() {
    FakeInv inv(4);
    inv.add(IT_CLAY, 5);
    // One pot never needs a notebook.
    auto r = pot::shapePots(inv, 1, false);
    CHECK(r.ok && inv.count(IT_CLAY) == 4 && inv.count(IT_POT_WET) == 1);
    // A batch needs a former and the method at this bench.
    CHECK(!pot::shapePots(inv, 3, true).ok);
    inv.add(IT_FORMER, 1);
    CHECK(!pot::shapePots(inv, 3, false).ok);
    CHECK(inv.count(IT_CLAY) == 4);
    r = pot::shapePots(inv, 3, true);
    CHECK(r.ok && inv.count(IT_CLAY) == 1 && inv.count(IT_POT_WET) == 4 && inv.count(IT_FORMER) == 1);
    // Not enough clay for a batch: nothing changes.
    CHECK(!pot::shapePots(inv, 3, true).ok && inv.count(IT_CLAY) == 1 && inv.count(IT_POT_WET) == 4);
    // Full pack: refused, clay kept.
    FakeInv full(1);
    full.s[0] = Slot{(int16_t)IT_CLAY, 64};
    CHECK(!pot::shapePots(full, 1, false).ok && full.count(IT_CLAY) == 64);
}

static void testTrialCounts() {
    pot::TrialLog log;
    log.add(pot::DRY, pot::STEADY, pot::O_INTACT, 1);
    log.add(pot::DRY, pot::STEADY, pot::O_INTACT, 2);
    CHECK(log.v.size() == 1 && log.v[0].count == 3);
    pot::Doc nb;
    CHECK(pot::recordPending(nb, log) == 1);
    CHECK(pot::recordPending(nb, log) == 0);
    log.add(pot::DRY, pot::STEADY, pot::O_INTACT, 1);
    CHECK(pot::recordPending(nb, log) == 1 && nb.e[0].count == 4);
}

// Sand melts into glass in a hard firing; a steady one leaves it sand. Not a pottery trial.
static void testGlass() {
    for (int mode = 0; mode < 2; mode++) {
        pot::TrialLog log;
        pot::Kiln k;
        for (int i = 0; i < pot::GLASS_SAND + 1; i++) CHECK(pot::kilnLoad(k, IT_SAND));
        CHECK(kilnCount(k, IT_SAND) == pot::GLASS_SAND + 1 && k.ware[0].count == pot::GLASS_SAND && k.ware[1].count == 1);
        k.fuel = Slot{(int16_t)IT_LOG, 1};
        k.mode = (uint8_t)(mode ? pot::HARD : pot::STEADY);
        CHECK(pot::kilnStart(k));
        for (int i = 0; i < 400 && k.phase != pot::DONE; i++) pot::kilnTick(k, 1.0f, log);
        CHECK(k.phase == pot::DONE && log.v.empty());
        if (mode) CHECK(kilnCount(k, IT_GLASS) == pot::GLASS_SAND + 1 && k.outcome[0] == pot::O_GLASS);
        else CHECK(kilnCount(k, IT_SAND) == pot::GLASS_SAND + 1 && k.outcome[0] == pot::O_SAND_COOL);
    }
}

int main() {
    testStudy();
    testRack();
    testKilnOutcomes();
    testKilnUnloadConservation();
    testReloadMidFiring();
    testKnowledge();
    testShaping();
    testTrialCounts();
    testGlass();
    printf("pottery tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
