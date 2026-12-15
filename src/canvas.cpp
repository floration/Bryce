// Canvas walls (v130). A canvas wall panel (content block 3785) can be drawn on: right-click it to open the easel
// (ui.cpp canvasScreen). Panels side by side in a wall (along x, and stacked) join into one picture, up to 8 wide and
// 6 high. With a paper map in the pack the easel prints your map onto the wall, centred where the wall stands.
// Pictures show in the world (mesh.cpp drawModels) and are kept per world (save.cpp part CANV). Breaking a panel
// wipes its piece of the picture.
#include "bryce.h"
#include <unordered_map>
#include <cstring>

constexpr int CANVAS_BLOCK = 3785;
constexpr int MAXW = 8, MAXH = 6;
CanvasView g_canvasView;
struct Panel { int x, y, z; uint16_t px[CANVAS_RES * CANVAS_RES]; };
static std::unordered_map<int64_t, Panel> s_panels;

bool isCanvasAt(int x, int y, int z) { return W.get(x, y, z) == (BlockId)CANVAS_BLOCK; }

uint16_t* canvasPanel(int x, int y, int z, bool create) {
    int64_t k = blockKey(x, y, z);
    auto it = s_panels.find(k);
    if (it != s_panels.end()) return it->second.px;
    if (!create) return nullptr;
    Panel& p = s_panels[k];
    p.x = x; p.y = y; p.z = z;
    memset(p.px, 0, sizeof p.px);
    return p.px;
}

static uint16_t* viewPanel(int gx, int gy, bool create, int& i, int& j) {
    const CanvasView& v = g_canvasView;
    if (gx < 0 || gy < 0 || gx >= v.w * CANVAS_RES || gy >= v.h * CANVAS_RES) return nullptr;
    i = gx % CANVAS_RES; j = gy % CANVAS_RES;
    return canvasPanel(v.x0 + gx / CANVAS_RES, v.ytop - gy / CANVAS_RES, v.z, create);
}
uint16_t canvasGet(int gx, int gy) {
    int i, j;
    uint16_t* p = viewPanel(gx, gy, false, i, j);
    return p ? p[j * CANVAS_RES + i] : 0;
}
void canvasSet(int gx, int gy, uint16_t c) {
    int i, j;
    uint16_t* p = viewPanel(gx, gy, c != 0, i, j);
    if (p) p[j * CANVAS_RES + i] = c;
}

// The wall around a panel: the row it is in, then as many whole rows above and below as are canvas too.
bool canvasOpen(int x, int y, int z) {
    if (!isCanvasAt(x, y, z)) return false;
    int a = x, b = x;
    while (b - a + 1 < MAXW && isCanvasAt(a - 1, y, z)) a--;
    while (b - a + 1 < MAXW && isCanvasAt(b + 1, y, z)) b++;
    auto rowOk = [&](int yy) { for (int xx = a; xx <= b; xx++) if (!isCanvasAt(xx, yy, z)) return false; return true; };
    int top = y, bot = y;
    while (top - bot + 1 < MAXH && rowOk(top + 1)) top++;
    while (top - bot + 1 < MAXH && rowOk(bot - 1)) bot--;
    g_canvasView = CanvasView{a, top, z, b - a + 1, top - bot + 1};
    g_screen = SCR_CANVAS;
    return true;
}

void canvasBroken(int x, int y, int z, BlockId b) {
    if (b != (BlockId)CANVAS_BLOCK) return;
    s_panels.erase(blockKey(x, y, z));
    if (g_screen == SCR_CANVAS) g_screen = SCR_NONE;
}

void canvasForNear(double cx, double cz, float r, void (*fn)(int x, int y, int z, const uint16_t* px)) {
    for (auto& kv : s_panels) {
        const Panel& p = kv.second;
        double dx = p.x + 0.5 - cx, dz = p.z + 0.5 - cz;
        if (dx * dx + dz * dz > (double)r * r || !isCanvasAt(p.x, p.y, p.z)) continue;
        fn(p.x, p.y, p.z, p.px);
    }
}

// Saved: a count, then each panel's place and pixels. Blank panels are left out.
void canvasSave(FILE* f) {
    uint32_t n = 0;
    for (auto& kv : s_panels) { bool any = false; for (uint16_t c : kv.second.px) any |= c != 0; n += any; }
    fwrite(&n, 4, 1, f);
    for (auto& kv : s_panels) {
        const Panel& p = kv.second;
        bool any = false;
        for (uint16_t c : p.px) any |= c != 0;
        if (!any) continue;
        int32_t xyz[3] = {p.x, p.y, p.z};
        fwrite(xyz, 4, 3, f);
        fwrite(p.px, sizeof p.px, 1, f);
    }
}
bool canvasLoad(FILE* f) {
    s_panels.clear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int32_t xyz[3];
        if (fread(xyz, 4, 3, f) != 3) return false;
        Panel& p = s_panels[blockKey(xyz[0], xyz[1], xyz[2])];
        p.x = xyz[0]; p.y = xyz[1]; p.z = xyz[2];
        if (fread(p.px, sizeof p.px, 1, f) != 1) return false;
    }
    return true;
}
void canvasClear() { s_panels.clear(); }
