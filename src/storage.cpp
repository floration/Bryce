// Powered storage: storage crates, the storage terminal and exporters.
// Crates, terminals and exporters that touch (6 directions) form one storage network; its crates' slots are
// pooled. The terminal shows everything in the network, sorted by amount, while it has full power (1, two
// solar panels); without power nothing is lost, it just can't be reached from the terminal. Crates still open
// on their own like chests. An exporter pushes items matching its filter out of the network into whatever is
// in front of it (a container or an item pipe).
#include "game.h"
#include <algorithm>

int64_t g_terminalKey = -1;  // the terminal whose screen is open (-1 none)

static bool storageShape(int sh) { return sh == SH_CRATE || sh == SH_TERMINAL || sh == SH_EXPORTER; }

std::vector<int64_t> storageCrates(int pieceIdx) {
    std::vector<int64_t> crates;
    if (pieceIdx < 0 || pieceIdx >= (int)pieces.size()) return crates;
    std::vector<int> stack{pieceIdx}, seen{pieceIdx};
    while (!stack.empty()) {
        int i = stack.back();
        stack.pop_back();
        const Piece& p = pieces[i];
        if (PIECES[p.def].shape == SH_CRATE) crates.push_back(chestKey(p));
        static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto& d : D) {
            int j = pieceAtCell(p.x + d[0], p.y + d[1], p.z + d[2]);
            if (j < 0 || !storageShape(PIECES[pieces[j].def].shape)) continue;
            if (std::find(seen.begin(), seen.end(), j) != seen.end()) continue;
            seen.push_back(j);
            stack.push_back(j);
        }
    }
    return crates;
}
static std::vector<Slot>& crateSlots(int64_t k) {
    auto& c = chests[k];
    if (c.empty()) c.resize(CRATE_SLOTS);
    return c;
}
std::vector<std::pair<int, int>> storageList(const std::vector<int64_t>& crates) {
    std::unordered_map<int, int> sum;
    for (auto k : crates)
        for (auto& sl : crateSlots(k))
            if (sl.item >= 0) sum[sl.item] += sl.count;
    std::vector<std::pair<int, int>> out(sum.begin(), sum.end());
    std::sort(out.begin(), out.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
    return out;
}
int storageFree(const std::vector<int64_t>& crates) {
    int n = 0;
    for (auto k : crates)
        for (auto& sl : crateSlots(k)) n += sl.item < 0;
    return n;
}
int storageTake(const std::vector<int64_t>& crates, int item, int n) {
    int got = 0;
    for (auto it = crates.rbegin(); it != crates.rend() && got < n; ++it)
        for (int s = CRATE_SLOTS - 1; s >= 0 && got < n; s--) {
            Slot& sl = crateSlots(*it)[s];
            if (sl.item != item) continue;
            int k = std::min(n - got, (int)sl.count);
            sl.count = (int16_t)(sl.count - k);
            got += k;
            if (sl.count <= 0) sl = Slot{};
        }
    return got;
}
int storageAdd(const std::vector<int64_t>& crates, int item, int n) {
    // top up existing stacks first, then fill empty slots
    for (auto k : crates)
        for (auto& sl : crateSlots(k))
            if (n > 0 && sl.item == item && sl.count < stackMax(item)) {
                int put = std::min(n, stackMax(item) - sl.count);
                sl.count = (int16_t)(sl.count + put);
                n -= put;
            }
    for (auto k : crates)
        for (auto& sl : crateSlots(k))
            if (n > 0 && sl.item < 0) {
                int put = std::min(n, stackMax(item));
                sl.item = (int16_t)item;
                sl.count = (int16_t)put;
                n -= put;
            }
    return n;
}
int pieceIndexByKey(int64_t key) {
    for (size_t i = 0; i < pieces.size(); i++)
        if (chestKey(pieces[i]) == key) return (int)i;
    return -1;
}
bool terminalPowered(int64_t key) {
    auto it = powerLevel.find(key);
    return it != powerLevel.end() && it->second >= 0.99f;
}
