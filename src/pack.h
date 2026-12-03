#pragma once
// The player's pack: 36 slots, the first 9 are the hotbar, plus the stack held on the cursor in menus.
// Every move goes through here so items are never made or lost (tests/core_test.cpp checks it).
#include "pottery_core.h"
#include "slot.h"

constexpr int PACK = 36, HOTBAR = 9;

struct Pack : pot::Inv {
    Slot s[PACK];
    Slot cursor;
    int count(int item) override;
    bool remove(int item, int n) override;  // all or nothing
    int room(int item) override;
    int add(int item, int n) override;      // returns what did not fit
    bool empty() const;
    void clear() { for (auto& x : s) x = Slot{}; cursor = Slot{}; }
    // Menu clicks on slot i: left picks up / puts down / swaps / merges; right takes half or puts one.
    void click(int i, bool right);
    // Shift-click: move the stack between the hotbar and the rest of the pack.
    void quickMove(int i);
};

// Moving a stack into or out of another container (a station's slots).
void slotClick(Slot& s, Slot& cursor, bool right);
int addTo(Slot* slots, int n, int item, int count);  // returns what did not fit
int addSlot(Slot* slots, int n, const Slot& m);      // the same for a whole slot, keeping a used tool's wear
