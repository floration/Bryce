#include "pack.h"
#include <algorithm>

int addTo(Slot* sl, int n, int item, int count) {
    if (count <= 0) return 0;
    int mx = stackMax(item);
    for (int i = 0; i < n && count > 0; i++)
        if (sl[i].item == item && sl[i].count < mx) {
            int k = std::min(count, mx - sl[i].count);
            sl[i].count += k;
            count -= k;
        }
    for (int i = 0; i < n && count > 0; i++)
        if (sl[i].item < 0) {
            int k = std::min(count, mx);
            sl[i] = Slot{(int16_t)item, (int16_t)k};
            count -= k;
        }
    return count;
}

int addSlot(Slot* sl, int n, const Slot& m) {
    if (m.item < 0 || m.count <= 0) return 0;
    if (!m.wear) return addTo(sl, n, m.item, m.count);
    for (int i = 0; i < n; i++) if (sl[i].item < 0) { sl[i] = m; return 0; }
    return m.count;
}

int Pack::count(int item) {
    int c = 0;
    for (auto& x : s) if (x.item == item) c += x.count;
    return c;
}

bool Pack::remove(int item, int n) {
    if (count(item) < n) return false;
    for (int i = PACK - 1; i >= 0 && n > 0; i--)  // take from the back first so the hotbar keeps its stacks
        if (s[i].item == item) {
            int k = std::min(n, (int)s[i].count);
            s[i].count -= k;
            n -= k;
            if (!s[i].count) s[i] = Slot{};
        }
    return true;
}

int Pack::room(int item) {
    int mx = stackMax(item), r = 0;
    for (auto& x : s) {
        if (x.item < 0) r += mx;
        else if (x.item == item) r += mx - x.count;
    }
    return r;
}

int Pack::add(int item, int n) { return addTo(s, PACK, item, n); }

bool Pack::empty() const {
    for (auto& x : s) if (x.item >= 0) return false;
    return cursor.item < 0;
}

void slotClick(Slot& s, Slot& c, bool right) {
    if (c.item < 0) {
        if (s.item < 0) return;
        int k = right ? (s.count + 1) / 2 : s.count;
        c = Slot{s.item, (int16_t)k, s.wear};
        s.count -= k;
        if (!s.count) s = Slot{};
        return;
    }
    if (s.item < 0) {
        int k = right ? 1 : c.count;
        s = Slot{c.item, (int16_t)k, c.wear};
        c.count -= k;
        if (!c.count) c = Slot{};
        return;
    }
    if (s.item == c.item) {
        int k = std::min((int)(right ? 1 : c.count), stackMax(s.item) - s.count);
        s.count += k;
        c.count -= k;
        if (!c.count) c = Slot{};
        return;
    }
    if (!right) std::swap(s, c);
}

void Pack::click(int i, bool right) {
    if (i >= 0 && i < PACK) slotClick(s[i], cursor, right);
}

void Pack::quickMove(int i) {
    if (i < 0 || i >= PACK || s[i].item < 0) return;
    Slot m = s[i];
    s[i] = Slot{};
    int left = i < HOTBAR ? addSlot(s + HOTBAR, PACK - HOTBAR, m) : addSlot(s, HOTBAR, m);
    if (left) {  // whatever didn't fit goes back where it was
        if (s[i].item < 0) s[i] = Slot{m.item, (int16_t)left, m.wear};
        else addTo(s, PACK, m.item, left);
    }
}
