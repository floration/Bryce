// Balance: see balance.h. The stage curves below are the tuning; tools/pacing.cpp prints the timing they give.
#include "balance.h"
#include "survival.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "balance_data.h"

void contentRebalance();  // content.cpp: resolve the tables again

//                                   stage:  0  1  2  3    4    5    6    7    8    9   10   11   12   13   14
static const float BILL[15] = {1, 1, 1, 1, 10.0f, 16.0f, 16.0f, 10.0f, 5.0f, 4.0f, 2.0f, 5.0f, 12.0f, 14.0f, 4.0f};
static const float TIME[15] = {1, 1, 1, 1, 1.5f, 1.5f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 3.0f, 3.0f, 2.0f};
static const float DIFF_K[surv::DIFF_N] = {0.0f, 0.5f, 1.0f, 1.25f, 1.5f};  // how much of the growth applies
static int s_diff = surv::NORMAL;

int balanceStage(int item) {
    static std::unordered_map<int, int> m;
    if (m.empty()) for (auto& b : BAL_STAGE) m[b.item] = b.stage;
    auto it = m.find(item);
    return it == m.end() ? -1 : it->second;
}
static float grow(const float* t, int stage) {
    if (stage < 0 || stage > 14) return 1;
    return 1 + (t[stage] - 1) * DIFF_K[s_diff];
}
float balanceBillMul(int stage) { return grow(BILL, stage); }
float balanceTimeMul(int stage) { return grow(TIME, stage); }
int balanceScaleIn(int stage, int n, int stackMax) {
    float m = balanceBillMul(stage);
    if (m <= 1.0f || n <= 0) return n;
    int s = (int)std::ceil(n * m - 1e-4f);
    return std::max(n, std::min(s, 3 * std::max(1, stackMax)));
}
void balanceSetDifficulty(int d) {
    d = std::max(0, std::min((int)surv::DIFF_N - 1, d));
    if (d == s_diff) return;
    s_diff = d;
    contentRebalance();
}
int balanceDifficulty() { return s_diff; }
