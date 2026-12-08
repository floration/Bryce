// Creature models (see mob_models.h).
#include "mob_models.h"
#include "atlas_data.h"
#include "biomes.h"
#include "mob_data.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

MobLook speciesLook(int s) {
    const Species& S = SPECIES[s];
    static const uint8_t PLAN[MP_N] = {PN_QUAD, PN_BIRD, PN_BIRD, PN_FLYER, PN_FLYER, PN_QUAD, PN_QUAD, PN_LOW, PN_SNAKE, PN_LOW, PN_LOW, PN_FROG,
                                       PN_FISH, PN_FISH, PN_FISH, PN_SNAKE, PN_SLUG, PN_SLUG, PN_FISH, PN_FISH, PN_FISH, PN_CRAB, PN_SLUG, PN_BUG, PN_FLYER};
    MobLook b{};
    b.name = S.name; b.species = s; b.mp = S.plan; b.way = S.way;
    b.plan = S.plan < MP_N ? PLAN[S.plan] : PN_QUAD;
    if (b.plan == PN_QUAD && S.len >= 2.5f) b.plan = PN_BIG;
    b.len = S.len; b.hgt = S.height;
    if (b.len < 0.25f) { float k = 0.25f / std::max(0.01f, b.len); b.len *= k; b.hgt = std::min(b.hgt * k, 0.3f); }  // (tiny creatures: drawn at a visible size)
    b.wid = b.plan == PN_FLYER ? b.len * 2.0f : b.plan == PN_FISH ? std::max(0.12f, S.height * 0.7f) : std::max(0.12f, b.len * 0.35f);
    if (S.plan == MP_WHALE) b.wid = S.height;
    b.c1 = {S.c1[0] / 255.f, S.c1[1] / 255.f, S.c1[2] / 255.f};
    b.c2 = {S.c2[0] / 255.f, S.c2[1] / 255.f, S.c2[2] / 255.f};
    return b;
}

static void oldModel(const MobLook& b, const MobPose& m, std::vector<MobBox>& out) {
    float L = b.len, H = b.hgt, Wd = b.wid, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = m.hurt ? v3{1, 0.4f, 0.4f} : b.c1, c2 = m.hurt ? v3{1, 0.5f, 0.5f} : b.c2;
    auto has = [&](const char* w) { return strstr(b.name, w) != nullptr; };
    // the creature's covering: fur, short hair, feathers, scales, chitin, bare skin, fish scales or shell (on the
    // bigger boxes; eyes, horns and other small parts stay plain)
    int tx = -1;
    switch (b.plan) {
    case PN_QUAD: case PN_BIG:
        tx = has("elephant") || has("rhino") || has("hippo") || has("pig") || has("warthog") || has("walrus") || has("mole-rat") ? MT_TEX_SKIN
           : has("deer") || has("elk") || has("horse") || has("zebra") || has("cattle") || has("cow") || has("antelope") || has("gazelle") || has("giraffe") || has("camel") || has("impala") || has("saiga") ? MT_TEX_SHORTHAIR : MT_TEX_FUR;
        break;
    case PN_BIRD: tx = MT_TEX_FEATHER; break;
    case PN_FLYER: tx = b.len >= 0.4f && !has("bat") ? MT_TEX_FEATHER : has("bat") ? MT_TEX_FUR : MT_TEX_CHITIN; break;
    case PN_FISH: tx = has("whale") || has("dolphin") || has("seal") || has("walrus") || has("shark") ? MT_TEX_SKIN : MT_TEX_FISH; break;
    case PN_LOW: tx = has("turtle") || has("tortoise") ? MT_TEX_SHELL : has("salamander") || has("olm") || has("newt") ? MT_TEX_SKIN : MT_TEX_SCALE; break;
    case PN_SNAKE: tx = has("worm") || has("wyrm") ? MT_TEX_SKIN : MT_TEX_SCALE; break;
    case PN_BUG: case PN_CRAB: tx = MT_TEX_CHITIN; break;
    case PN_SLUG: tx = has("snail") ? MT_TEX_SHELL : MT_TEX_SKIN; break;
    case PN_FROG: tx = MT_TEX_SKIN; break;
    }
    auto box = [&](float fx, float fy, float fz, float hx, float hy, float hz, v3 col, float pitch = 0) {
        MobBox mb{m.p, {fx, fy, fz}, {hx, hy, hz}, m.yaw, pitch, col};
        mb.tex = std::min(hx, std::min(hy, hz)) > 0.045f ? tx : -1;
        out.push_back(mb);
    };
    switch (b.plan) {
    case PN_QUAD: case PN_BIG: {
        // a body, a neck and a head with a snout and ears, legs, a tail; by kind: horns, antlers, tusks, a trunk, a hump,
        // a mane, stripes
        const bool giraffe = has("giraffe");
        float legH = H * (b.plan == PN_BIG ? 0.42f : 0.45f), bodyH = H - legH, lw = std::max(0.06f, Wd * 0.18f);
        if (giraffe) { legH = H * 0.45f; bodyH = H * 0.2f; }
        if (has("mole") || has("badger") || has("rat") || has("weasel") || has("otter") || has("ferret")) { legH = H * 0.25f; bodyH = H * 0.75f; }
        const float bodyY = legH + bodyH * 0.5f;
        v3 dark = c1 * 0.78f, headC = c1 * 0.92f;  // (the roster's second colour is the belly or markings)
        box(0, bodyY, 0, Wd * 0.5f, bodyH * 0.5f, L * 0.4f, c1);
        box(0, legH + bodyH * 0.08f, 0, Wd * 0.42f, bodyH * 0.1f, L * 0.32f, c2);  // belly
        if (has("zebra") || has("tiger") || has("okapi") || has("bongo")) for (int k = -2; k <= 2; k++)  // stripes
            box(0, bodyY, k * L * 0.15f, Wd * 0.52f, bodyH * 0.45f, L * 0.03f, has("zebra") ? v3{0.1f, 0.1f, 0.1f} : c2 * 0.3f);
        if (has("camel") || has("bison") || has("buffalo") || has("zebu") || has("yak"))  // hump
            box(0, legH + bodyH * 1.05f, has("camel") ? 0 : L * 0.2f, Wd * 0.35f, bodyH * 0.25f, L * 0.15f, c1);
        float headS = std::max(0.1f, Wd * 0.36f);
        float neckTop = giraffe ? H - headS : legH + bodyH * (b.plan == PN_BIG ? 0.95f : 1.1f);
        float hz = L * 0.42f + headS * 0.9f;  // (head centre ahead)
        if (giraffe || has("camel") || has("horse") || has("llama") || has("deer") || has("elk") || has("antelope") || has("gazelle")) {
            float nb = legH + bodyH * 0.7f;
            box(0, (nb + neckTop) * 0.5f, L * 0.4f, Wd * 0.17f, (neckTop - nb) * 0.5f + headS * 0.3f, Wd * 0.17f, c1, 0.25f);  // neck
        }
        const bool grazing = m.grazing;  // (head down to the grass when standing calm)
        float hy = grazing && legH > 0.3f ? legH * 0.6f + headS : neckTop;
        box(0, hy, hz, headS, headS, headS * 1.1f, headC);
        float snoutL = has("cat") || has("lion") || has("tiger") || has("leopard") || has("lynx") || has("cougar") || has("jaguar") ? 0.25f : has("mole") ? 0.7f : 0.5f;
        box(0, hy - headS * 0.3f, hz + headS * (1.1f + snoutL), headS * 0.55f, headS * 0.45f, headS * snoutL, c2);  // snout
        box(0, hy - headS * 0.15f, hz + headS * (1.1f + 2 * snoutL), headS * 0.25f, headS * 0.15f, 0.02f, c2 * 0.4f);  // nose
        for (int e = -1; e <= 1; e += 2) box(e * headS * 0.45f, hy + headS * 0.3f, hz + headS * 0.6f, 0.03f, 0.03f, 0.03f, v3{0.05f, 0.05f, 0.05f});  // eyes
        // ears: long (hares, rabbits), round (bears, mice), pointed (the rest)
        {
            float eh = has("hare") || has("rabbit") ? headS * 1.4f : has("bear") || has("panda") || has("mouse") ? headS * 0.3f : has("elephant") || has("mammoth") ? headS * 0.9f : headS * 0.45f;
            float ew = has("elephant") ? headS * 0.7f : headS * 0.22f;
            if (!has("mole") && !has("hippo"))
                for (int e = -1; e <= 1; e += 2) box(e * headS * (has("elephant") ? 1.1f : 0.6f), hy + headS + eh * 0.5f - (has("elephant") ? headS : 0), hz - headS * 0.3f, ew, eh * 0.5f, headS * 0.12f, headC * 0.9f);
        }
        // antlers: branched, wide in the moose; horns: up and curving in cattle and goats, back in antelope, one on the nose in rhinos
        if (has("deer") || has("elk") || has("moose") || has("caribou") || has("reindeer") || has("wapiti")) {
            float aw = has("moose") ? headS * 1.6f : headS * 1.2f, ah = has("moose") ? headS * 0.7f : headS * 1.6f;
            for (int e = -1; e <= 1; e += 2) {
                box(e * headS * 0.5f, hy + headS + ah * 0.5f, hz - headS * 0.2f, 0.05f, ah * 0.5f, 0.05f, v3{0.75f, 0.68f, 0.55f});
                box(e * (headS * 0.5f + aw * 0.5f), hy + headS + ah, hz - headS * 0.2f, aw * 0.5f, has("moose") ? 0.12f : 0.05f, has("moose") ? headS * 0.5f : 0.05f, v3{0.75f, 0.68f, 0.55f});
                if (!has("moose")) box(e * headS * 0.9f, hy + headS + ah * 0.6f, hz + headS * 0.2f, 0.04f, 0.04f, headS * 0.4f, v3{0.75f, 0.68f, 0.55f});
            }
        } else if (has("rhino")) {
            box(0, hy + headS * 0.2f, hz + headS * 1.8f, headS * 0.18f, headS * 0.6f, headS * 0.18f, v3{0.8f, 0.78f, 0.7f});
        } else if (has("bison") || has("buffalo") || has("cattle") || has("cow") || has("ox") || has("yak") || has("aurochs") || has("wildebeest") || has("gnu") || has("goat") || has("ibex") || has("sheep") || has("mouflon") || has("antelope") || has("gazelle") || has("oryx") || has("saiga") || has("impala") || has("kudu") || has("eland") || has("pronghorn")) {
            const bool back = has("antelope") || has("gazelle") || has("oryx") || has("impala") || has("kudu") || has("eland") || has("ibex") || has("goat") || has("saiga") || has("pronghorn");
            const bool curl = has("sheep") || has("mouflon");
            v3 hc{0.82f, 0.78f, 0.68f};
            for (int e = -1; e <= 1; e += 2) {
                if (curl) box(e * headS * 0.9f, hy + headS * 0.4f, hz - headS * 0.3f, headS * 0.25f, headS * 0.45f, headS * 0.45f, hc);
                else if (back) box(e * headS * 0.35f, hy + headS * 1.5f, hz - headS * 0.5f, 0.05f, headS * (has("oryx") || has("kudu") ? 1.4f : 0.8f), 0.05f, hc, -0.5f);
                else { box(e * headS * 1.1f, hy + headS * 0.7f, hz, headS * 0.45f, 0.06f, 0.06f, hc); box(e * headS * 1.45f, hy + headS * 1.0f, hz, 0.06f, headS * 0.3f, 0.06f, hc); }
            }
        }
        if (has("elephant") || has("mammoth")) {
            box(0, hy - headS * 1.2f, hz + headS * 1.3f, headS * 0.25f, headS * 1.0f, headS * 0.25f, headC);  // trunk
            for (int e = -1; e <= 1; e += 2) box(e * headS * 0.45f, hy - headS * 0.9f, hz + headS * 1.6f, 0.07f, 0.07f, headS * (has("mammoth") ? 1.1f : 0.6f), v3{0.95f, 0.93f, 0.85f}, has("mammoth") ? -0.5f : 0);  // tusks
        }
        if (has("boar") || has("warthog") || has("walrus")) for (int e = -1; e <= 1; e += 2) box(e * headS * 0.4f, hy - headS * 0.25f, hz + headS * 1.4f, 0.04f, headS * 0.3f, 0.04f, v3{0.95f, 0.93f, 0.85f});
        if (has("lion") || has("horse") || has("zebra") || has("bison"))  // mane
            box(0, hy + headS * 0.2f, hz - headS * 1.1f, headS * (has("lion") ? 1.3f : 0.3f), headS * (has("lion") ? 1.3f : 0.9f), headS * (has("lion") ? 0.5f : 0.9f), has("lion") ? c1 * 0.6f : dark * 0.7f);
        for (int i = 0; i < 4; i++) {
            float sx = (i & 1) ? 1.f : -1.f, sz = (i & 2) ? 1.f : -1.f, swing = (i == 0 || i == 3) ? sw : -sw;
            box(sx * (Wd * 0.5f - lw), legH * 0.5f, sz * (L * 0.38f - lw), lw, legH * 0.5f, lw, dark, swing * 0.5f);
            box(sx * (Wd * 0.5f - lw), 0.04f, sz * (L * 0.38f - lw) + 0.02f, lw * 1.1f, 0.04f, lw * 1.2f, dark * 0.6f, swing * 0.5f);  // hoof or paw
        }
        // tail: long in cats and monkeys, bushy in foxes and wolves, short in deer and bears
        float tl = has("cat") || has("lion") || has("tiger") || has("leopard") || has("monkey") || has("jaguar") || has("rat") || has("kangaroo") ? L * 0.35f
                 : has("fox") || has("wolf") || has("horse") || has("zebra") || has("squirrel") ? L * 0.25f : has("bear") || has("deer") || has("hare") || has("rabbit") ? L * 0.05f : L * 0.12f;
        float tw = has("fox") || has("squirrel") ? lw * 1.6f : lw * 0.6f;
        box(0, legH + bodyH * 0.75f - tl * 0.3f, -L * 0.42f - tl * 0.5f, tw, tw, tl * 0.5f, has("fox") ? c1 : c1 * 0.9f, 0.6f + 0.15f * sw);
        break;
    }
    case PN_BIRD: {  // legs, a round body, a neck and head (long in the tall birds), a beak
        const bool tall = H > 1.0f;  // (ostrich, emu, flamingo, heron, stork: long pale legs and a long neck)
        float legH = H * (tall ? 0.45f : 0.3f), lw = tall ? std::max(0.05f, H * 0.035f) : std::max(0.03f, L * 0.04f);
        float bodyY = legH + H * 0.15f;
        if (tall) {
            // a compact body on long legs, thighs, a slim neck rising well above it and a small head
            box(0, bodyY, 0, std::min(Wd * 0.5f, H * 0.17f), H * 0.13f, L * 0.3f, c1);
            box(0, bodyY + H * 0.06f, -L * 0.3f, Wd * 0.3f, H * 0.07f, L * 0.1f, c1);  // tail plumes
            float headY = H * 0.93f, headS = std::max(0.07f, H * 0.045f), nw = std::max(0.04f, H * 0.03f);
            box(0, (bodyY + headY) * 0.5f, L * 0.26f, nw, (headY - bodyY) * 0.5f, nw, c2);  // neck
            box(0, headY, L * 0.27f, headS, headS, headS * 1.2f, c2);
            box(0, headY - headS * 0.2f, L * 0.27f + headS * 1.6f, headS * 0.4f, headS * 0.25f, headS * 0.7f, v3{0.85f, 0.7f, 0.5f});  // beak
            for (int i = 0; i < 2; i++) {
                float s = i ? 1.f : -1.f, swing = (i ? sw : -sw) * 0.6f;
                box(s * H * 0.07f, legH + H * 0.03f, 0, lw * 1.8f, H * 0.07f, lw * 1.8f, c1, swing);  // thigh
                box(s * H * 0.07f, legH * 0.5f, 0, lw, legH * 0.5f, lw, c2, swing);
            }
            break;
        }
        box(0, bodyY, 0, Wd * 0.5f, H * 0.16f, L * 0.4f, c1);
        box(0, bodyY + H * 0.05f, -L * 0.42f, Wd * 0.35f, H * 0.08f, L * 0.1f, c1);  // tail
        float headY = H * 0.9f, headS = std::max(0.08f, Wd * 0.3f);
        if (H > 1.0f) box(0, (bodyY + headY) * 0.5f, L * 0.32f, lw * 1.3f, (headY - bodyY) * 0.5f, lw * 1.3f, c1);  // neck
        box(0, headY, L * 0.34f, headS, headS, headS * 1.1f, c1);
        box(0, headY - headS * 0.2f, L * 0.34f + headS * 1.6f, headS * 0.35f, headS * 0.25f, headS * 0.6f, c2);  // beak
        for (int i = 0; i < 2; i++) box((i ? 1 : -1) * Wd * 0.22f, legH * 0.5f, 0, lw, legH * 0.5f, lw, c2, (i ? sw : -sw) * 0.6f);
        break;
    }
    case PN_FLYER: {
        float flap = std::sin(m.t * (b.len < 0.4f ? 18.f : 6.f)) * 0.5f;
        box(0, 0, 0, L * 0.18f, H * 0.4f, L * 0.5f, c1);
        box(0, H * 0.2f, L * 0.5f, L * 0.16f, H * 0.3f, L * 0.18f, c2);
        for (int i = 0; i < 2; i++) {
            float s = i ? 1.f : -1.f;
            out.push_back({m.p, {s * Wd * 0.28f, flap * s * Wd * 0.2f, 0}, {Wd * 0.25f, 0.03f, L * 0.3f}, m.yaw, 0, c1});
        }
        break;
    }
    case PN_FISH: {
        float wig = std::sin(m.t * 6) * 0.25f;
        box(0, 0, 0, Wd * 0.5f, H * 0.5f, L * 0.4f, c1);
        box(0, H * 0.05f, L * 0.42f, Wd * 0.4f, H * 0.4f, L * 0.12f, c2);
        box(wig * Wd, 0, -L * 0.48f, 0.03f, H * 0.4f, L * 0.1f, c1);  // tail fin
        box(0, H * 0.45f, 0, 0.03f, H * 0.2f, L * 0.12f, c1);           // dorsal fin
        break;
    }
    case PN_LOW: case PN_SNAKE: {
        int segs = b.plan == PN_SNAKE ? 6 : 1;
        if (segs == 1) {
            box(0, H * 0.5f, 0, Wd * 0.5f, H * 0.5f, L * 0.35f, c1);
            box(0, H * 0.5f, L * 0.42f, Wd * 0.35f, H * 0.4f, L * 0.12f, c2);
            box(0, H * 0.35f, -L * 0.45f, Wd * 0.2f, H * 0.25f, L * 0.15f, c1);
            for (int i = 0; i < 4; i++) {
                float sx = (i & 1) ? 1.f : -1.f, sz = (i & 2) ? 1.f : -1.f;
                box(sx * Wd * 0.6f, H * 0.2f, sz * L * 0.25f + ((i == 0 || i == 3) ? sw : -sw) * 0.08f, Wd * 0.15f, H * 0.2f, Wd * 0.15f, c2);
            }
        } else if (has("worm") || has("wyrm")) {  // a ringed, segmented worm, crawling in a wave
            int n = std::max(6, std::min(20, (int)(L * 2.5f)));
            for (int k = 0; k < n; k++) {
                float z = L * (0.5f - (k + 0.5f) / n), wv = std::sin(m.anim * 2 - k * 0.8f);
                float r = 0.5f * (k == 0 ? 0.8f : k == n - 1 ? 0.6f : 1.0f);
                box(wv * Wd * 0.3f, H * 0.5f + std::max(0.0f, wv) * H * 0.2f, z, Wd * r, H * r, L / n * 0.55f, k == 0 ? c2 : (k % 3 == 1) ? c1 * 0.8f : c1);
            }
            if (has("wyrm")) for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.3f, H * 0.6f, L * 0.52f, 0.06f, 0.06f, L * 0.04f, v3{1.0f, 0.6f, 0.2f});  // glowing jaws
        } else {
            int n = std::max(6, std::min(14, (int)(L * 4)));
            for (int k = 0; k < n; k++) {
                float z = L * (0.5f - (k + 0.5f) / n), x = std::sin(m.anim * 2 + k * 0.9f) * Wd * 1.5f;
                float r = k == 0 ? 0.6f : k == n - 1 ? 0.3f : 0.5f;
                box(x, H * 0.5f, z, Wd * r, H * r, L / n * 0.55f, k == 0 ? c2 : c1);
            }
            for (int e = -1; e <= 1; e += 2) box(std::sin(m.anim * 2 + 0.45f) * Wd * 1.5f + e * Wd * 0.2f, H * 0.75f, L * 0.48f, 0.02f, 0.02f, 0.02f, v3{0.05f, 0.05f, 0.05f});  // eyes
        }
        break;
    }
    case PN_BUG: {
        // a thorax and abdomen, a head with antennae; six legs (eight in spiders, many in centipedes and millipedes);
        // by kind: horns, mandibles, raised forelegs, a stinger
        const bool spider = has("spider") || has("tarantula") || has("tick") || has("mite"), scorp = has("scorpion");
        const bool centi = has("centipede") || has("millipede") || has("worm") || has("crawler");
        if (centi) {
            int segs = std::max(5, (int)(L * 5));
            for (int k = 0; k < segs; k++) {
                float z = L * (0.5f - (k + 0.5f) / segs), x = std::sin(m.anim * 1.5f + k * 0.7f) * Wd * 0.25f;
                box(x, H * 0.5f, z, Wd * 0.45f, H * 0.4f, L / segs * 0.5f, k == 0 ? c2 : (k & 1) ? c1 : c1 * 0.85f);
                for (int e = -1; e <= 1; e += 2) box(x + e * Wd * 0.6f, H * 0.2f, z + ((k & 1) ? sw : -sw) * 0.03f, Wd * 0.25f, 0.025f, 0.025f, c2);
            }
            for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.2f, H * 0.7f, L * 0.55f, 0.02f, 0.02f, L * 0.1f, c2, -0.3f);
            break;
        }
        float ab = spider ? 0.32f : 0.4f;
        box(0, H * 0.55f, -L * 0.12f, Wd * 0.5f, H * 0.35f, L * ab * 0.75f, c1);         // abdomen
        box(0, H * 0.55f, L * 0.25f, Wd * 0.35f, H * 0.25f, L * 0.13f, c1 * 0.85f);       // thorax
        box(0, H * 0.5f, L * 0.42f, Wd * 0.26f, H * 0.22f, L * 0.08f, c2);                // head
        int legs = spider ? 8 : 6;
        for (int i = 0; i < legs; i++) {
            float sx = (i & 1) ? 1.f : -1.f, sz = ((i / 2) - (legs / 4.0f - 0.5f)) * L * (spider ? 0.16f : 0.22f) + L * 0.1f;
            box(sx * Wd * 0.62f, H * 0.3f, sz + (((i / 2) & 1) ? sw : -sw) * 0.05f, Wd * 0.3f, 0.025f, 0.025f, c2, sx * 0.3f);
        }
        if (!spider && !scorp) for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.15f, H * 0.8f, L * 0.55f, 0.015f, 0.015f, L * 0.15f, c2, -0.5f);  // antennae
        if (has("stag")) for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.18f, H * 0.6f, L * 0.6f, 0.04f, 0.04f, L * 0.18f, c2, -0.2f);  // antler jaws
        if (has("rhinoceros beetle") || has("giant beetle")) box(0, H * 0.85f, L * 0.5f, 0.05f, H * 0.35f, 0.05f, c2, -0.6f);
        if (has("ant") || has("termite")) for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.12f, H * 0.45f, L * 0.52f, 0.03f, 0.03f, L * 0.06f, c2 * 0.5f);
        if (has("mantis")) for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.3f, H * 0.95f, L * 0.4f, 0.04f, H * 0.3f, 0.04f, c1, 0.4f);  // raised forelegs
        if (scorp) {
            for (int e = -1; e <= 1; e += 2) box(e * Wd * 0.45f, H * 0.4f, L * 0.62f, Wd * 0.14f, H * 0.12f, L * 0.1f, c2);  // pincers
            box(0, H * 0.9f, -L * 0.5f, 0.05f, H * 0.5f, 0.05f, c1, 0.4f);   // the tail raised over the back
            box(0, H * 1.35f, -L * 0.35f, 0.06f, 0.06f, L * 0.08f, c2);      // the sting
        }
        break;
    }
    case PN_SLUG: {
        float sq = 1 + std::sin(m.t * 3) * 0.08f;
        box(0, H * 0.35f, 0, Wd * 0.5f, H * 0.35f * sq, L * 0.45f / sq, c1);
        box(0, H * 0.7f, L * 0.1f, Wd * 0.35f, H * 0.25f, L * 0.25f, c2);
        break;
    }
    case PN_CRAB: {
        box(0, H * 0.6f, 0, Wd * 0.5f, H * 0.3f, L * 0.4f, c1);
        for (int i = 0; i < 2; i++) box((i ? 1 : -1) * Wd * 0.45f, H * 0.6f, L * 0.5f, Wd * 0.15f, H * 0.2f, L * 0.15f, c2);
        for (int i = 0; i < 6; i++) box(((i & 1) ? 1 : -1) * Wd * 0.6f, H * 0.25f, (i / 2 - 1) * L * 0.25f, Wd * 0.18f, 0.03f, 0.03f, c2);
        break;
    }
    case PN_FROG: {
        float hop = std::max(0.0f, std::sin(m.anim)) * 0.3f;
        box(0, H * 0.5f + hop, 0, Wd * 0.5f, H * 0.5f, L * 0.45f, c1);
        box(0, H * 0.85f + hop, L * 0.3f, Wd * 0.35f, H * 0.2f, L * 0.2f, c2);
        break;
    }
    }
}

// ---------------- the model kit ----------------
// Boxes in the creature's frame: x to its left/right, y up from its feet (swimmers and flyers: from its centre), z ahead.
namespace {
const v3 BLACK{0.06f, 0.05f, 0.05f}, WHITE{0.93f, 0.92f, 0.88f}, IVORY{0.93f, 0.9f, 0.8f}, HORN{0.35f, 0.3f, 0.25f}, PINK{0.85f, 0.6f, 0.58f};
inline v3 mixc(v3 a, v3 b, float t) { return a * (1 - t) + b * t; }
struct Kit {
    const MobPose& m;
    std::vector<MobBox>& out;
    int tex;
    bool hurt;
    v3 tint(v3 c) const { return hurt ? mixc(c, v3{1, 0.3f, 0.3f}, 0.6f) : c; }
    // an axis-aligned box (pitched about its own centre)
    void box(float x, float y, float z, float hx, float hy, float hz, v3 col, float pitch = 0, bool tx = true) {
        MobBox mb{m.p, {x, y, z}, {hx, hy, hz}, m.yaw, pitch, tint(col)};
        mb.tex = tx && std::min(hx, std::min(hy, hz)) > 0.04f ? tex : -1;
        out.push_back(mb);
    }
    // a bar from (y0, z0) to (y1, z1) at side offset x: hw wide, hh thick (in the plane of the bar)
    void seg(float x, float y0, float z0, float y1, float z1, float hw, float hh, v3 col, bool tx = true) {
        float dy = y1 - y0, dz = z1 - z0, l = std::sqrt(dy * dy + dz * dz);
        if (l < 1e-4f) { box(x, y0, z0, hw, hh, hh, col, 0, tx); return; }
        box(x, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f, hw, hh, l * 0.5f, col, std::atan2(-dy, dz), tx);
    }
    // a bar across the body: from (x0, y0) to (x1, y1) at depth z, hw thick front to back, hh thick (a box turned a quarter
    // about the vertical, then pitched: sloping legs out to the side)
    void barX(float z, float x0, float y0, float x1, float y1, float hw, float hh, v3 col, bool tx = false) {
        float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
        float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
        MobBox mb{m.p, {z, cy, -cx}, {hw, hh, l * 0.5f + hh * 0.5f}, m.yaw + 1.5707963f, std::atan2(-dy, -dx), tint(col)};
        mb.tex = tx ? tex : -1;
        out.push_back(mb);
    }
    // a bar between two points anywhere in the creature's frame (turned about the vertical, then pitched)
    void bar3(v3 p0, v3 p1, float hw, float hh, v3 col, bool tx = false) {
        float dx = p1.x - p0.x, dy = p1.y - p0.y, dz = p1.z - p0.z, hl = std::sqrt(dx * dx + dz * dz), l = std::sqrt(hl * hl + dy * dy);
        if (l < 1e-5f) { box(p0.x, p0.y, p0.z, hw, hh, hh, col, 0, tx); return; }
        float a = std::atan2(-dx, dz), ca = std::cos(a), sa = std::sin(a);
        float cx = (p0.x + p1.x) * 0.5f, cy = (p0.y + p1.y) * 0.5f, cz = (p0.z + p1.z) * 0.5f;
        MobBox mb{m.p, {cx * ca + cz * sa, cy, -cx * sa + cz * ca}, {hw, hh, l * 0.5f + hh * 0.5f}, m.yaw + a, std::atan2(-dy, hl), tint(col)};
        mb.tex = tx ? tex : -1;
        out.push_back(mb);
    }
    // move the boxes added since index n0 by (dx, dy, dz) in the creature's frame (whatever each box's own turn)
    void shift(size_t n0, float dx, float dy, float dz) {
        for (size_t j = n0; j < out.size(); j++) {
            float a = out[j].yaw - m.yaw, ca = std::cos(a), sa = std::sin(a);
            out[j].off.x += dx * ca + dz * sa; out[j].off.y += dy; out[j].off.z += -dx * sa + dz * ca;
        }
    }
    // a pair, mirrored left and right
    void pair(float x, float y, float z, float hx, float hy, float hz, v3 col, float pitch = 0, bool tx = true) {
        box(-x, y, z, hx, hy, hz, col, pitch, tx); box(x, y, z, hx, hy, hz, col, pitch, tx);
    }
    void segPair(float x, float y0, float z0, float y1, float z1, float hw, float hh, v3 col, bool tx = true) {
        seg(-x, y0, z0, y1, z1, hw, hh, col, tx); seg(x, y0, z0, y1, z1, hw, hh, col, tx);
    }
    // a chain of bars through points (y, z), tapering from w0 to w1
    void chain(float x, std::initializer_list<v2> pts, float w0, float w1, v3 col, float thick = -1) {
        int n = (int)pts.size() - 1, i = 0;
        const v2* p = pts.begin();
        for (; i < n; i++) {
            float w = w0 + (w1 - w0) * (i + 0.5f) / n;
            seg(x, p[i].x, p[i].y, p[i + 1].x, p[i + 1].y, w, thick > 0 ? thick : w, col);
        }
    }
};
bool hasw(const char* name, const char* w) { return std::strstr(name, w) != nullptr; }
}

// ---------------- four-footed animals ----------------
namespace {
enum Ears : uint8_t { E_POINT, E_ROUND, E_LONG, E_TUFT, E_FLAP, E_NONE, E_SIDE, E_TALL };
enum Horns : uint8_t { H_NONE, H_ANTLER, H_PALM, H_CARIBOU, H_SPIKE, H_COW, H_BISON, H_BOSS, H_CURL, H_BACK, H_LONG, H_PRONG, H_RHINO, H_OSSICONE, H_GOAT, H_WILDEBEEST, H_SWEEP };
enum Tail : uint8_t { T_THIN, T_BUSHY, T_TUFT, T_STUB, T_NONE, T_PADDLE, T_RING, T_CURLUP, T_HEAVY, T_LONGCAT, T_FLATV, T_HORSE };
enum Mark : uint16_t { M_MASK = 1, M_PANDA = 2, M_SKUNK = 4, M_SPOTS = 8, M_STRIPES = 16, M_FACESTRIPE = 32, M_TEAR = 64, M_SADDLE = 128, M_RUMP = 256, M_BLAZE = 512, M_ZEBRA = 1024, M_DARKLEGS = 2048, M_SIDESTRIPE = 4096, M_THROAT = 8192, M_GIRAFFE = 16384 };
enum Extra : uint16_t { X_SHAGGY = 1, X_QUILLS = 2, X_SPINES = 4, X_BANDS = 8, X_MANE = 16, X_LIONMANE = 32, X_HUMP = 64, X_HUMP2 = 128, X_TRUNK = 256, X_TUSKS = 512, X_BOARTUSK = 1024, X_FANGS = 2048, X_BEARD = 4096, X_CLAWS = 8192, X_DIGPAWS = 16384, X_BUCKTEETH = 32768 };
struct Quad {
    float leg = 0.45f, body = 0.38f, slope = 0, neckL = 0.2f, neckA = 0.6f, neckW = 0.55f, head = 0.17f, snout = 0.55f, snoutW = 0.6f;
    float bodyW = 1, legW = 1, tailL = 0.25f, earS = 1, bodyL = 1;
    uint8_t ears = E_POINT, horns = H_NONE, tail = T_THIN, pose = 0;  // pose: 0 standing, 1 upright on hind legs, 2 sitting hunched, 3 hopping
    uint16_t mark = 0, extra = 0;
    int snoutCol = 0;  // 0 the second colour, 1 the body's, 2 dark, 3 pink
    float noseUp = 0;  // a bulbous or raised nose (saiga, proboscis monkey: drooping)
};
Quad quadSpec(const char* n, uint8_t mp, float L, float H) {
    Quad q;
    auto has = [&](const char* w) { return hasw(n, w); };
    if (mp == MP_PRIMATE) {  // monkeys and sloths: on all fours with long arms, a short muzzle, long tail
        q.leg = 0.5f; q.body = 0.34f; q.slope = 0.12f; q.neckL = 0.06f; q.head = 0.19f; q.snout = 0.25f; q.ears = E_SIDE; q.tail = T_LONGCAT; q.tailL = 0.8f; q.snoutCol = 3;
        if (has("proboscis")) { q.noseUp = -1; q.snoutCol = 3; q.bodyW = 1.3f; }
        if (has("golden")) q.snoutCol = 4;
        if (has("sloth")) { q.tail = T_NONE; q.extra |= X_CLAWS; q.leg = 0.55f; q.body = 0.3f; q.slope = 0.05f; q.head = 0.13f; q.snout = 0.3f; q.ears = E_NONE; q.mark |= M_MASK; q.snoutCol = 4; q.legW = 0.7f; }
        // the apes: no tail, long arms (a steep back), a heavy brow; the gorilla huge-chested with a crest
        if (has("gorilla")) { q.tail = T_NONE; q.leg = 0.55f; q.body = 0.42f; q.bodyW = 1.5f; q.slope = 0.32f; q.head = 0.16f; q.snout = 0.2f; q.snoutCol = 2; q.legW = 1.6f; q.ears = E_NONE; q.extra |= X_HUMP; }
        if (has("chimp")) { q.tail = T_NONE; q.leg = 0.55f; q.body = 0.36f; q.slope = 0.25f; q.head = 0.2f; q.snout = 0.35f; q.snoutCol = 3; q.ears = E_FLAP; q.earS = 0.7f; }
        if (has("orangutan")) { q.tail = T_NONE; q.leg = 0.62f; q.body = 0.38f; q.bodyW = 1.3f; q.slope = 0.2f; q.head = 0.17f; q.snout = 0.25f; q.snoutCol = 2; q.legW = 0.8f; q.extra |= X_SHAGGY; q.ears = E_NONE; }
        if (has("lemur")) { q.tail = T_RING; q.tailL = 1.3f; q.snout = 0.7f; q.snoutW = 0.5f; q.snoutCol = 2; q.mark |= M_MASK; q.ears = E_POINT; q.earS = 0.8f; q.slope = 0; }
        if (has("baboon")) { q.leg = 0.48f; q.slope = 0.05f; q.snout = 1.0f; q.snoutW = 0.6f; q.snoutCol = 3; q.tail = T_CURLUP; q.tailL = 0.5f; q.extra |= X_MANE | X_FANGS; q.ears = E_NONE; }
        return q;
    }
    if (mp == MP_HOP) { q.pose = 3; q.ears = E_TALL; q.earS = 1.2f; q.tail = T_HEAVY; q.tailL = 0.6f; q.head = 0.11f; q.snout = 0.7f; return q; }
    // v70 kinds
    if (has("koala")) { q.pose = 2; q.head = 0.32f; q.snout = 0.15f; q.snoutW = 0.9f; q.ears = E_ROUND; q.earS = 1.9f; q.tail = T_NONE; q.snoutCol = 2; q.extra |= X_SHAGGY | X_CLAWS; q.bodyW = 1.1f; return q; }
    if (has("platypus")) { q.leg = 0.15f; q.body = 0.75f; q.bodyW = 1.3f; q.neckL = 0; q.head = 0.22f; q.snout = 1.2f; q.snoutW = 1.1f; q.ears = E_NONE; q.tail = T_PADDLE; q.tailL = 0.4f; q.snoutCol = 2; return q; }
    if (has("wombat")) { q.leg = 0.22f; q.body = 0.7f; q.bodyW = 1.4f; q.neckL = 0; q.head = 0.3f; q.snout = 0.35f; q.snoutW = 0.9f; q.ears = E_ROUND; q.earS = 0.7f; q.tail = T_NONE; q.snoutCol = 2; q.extra |= X_DIGPAWS; return q; }
    if (has("echidna")) { q.leg = 0.18f; q.body = 0.75f; q.bodyW = 1.4f; q.neckL = 0; q.head = 0.2f; q.snout = 1.6f; q.snoutW = 0.3f; q.ears = E_NONE; q.tail = T_NONE; q.extra |= X_SPINES | X_DIGPAWS; q.snoutCol = 2; return q; }
    if (has("hippo")) { q.leg = 0.34f; q.body = 0.6f; q.bodyW = 1.25f; q.neckL = 0.02f; q.head = 0.3f; q.snout = 0.9f; q.snoutW = 1.5f; q.ears = E_ROUND; q.earS = 0.35f; q.tail = T_STUB; q.legW = 0.9f; q.snoutCol = 1; q.extra |= X_TUSKS; return q; }
    if (has("okapi")) { q.leg = 0.52f; q.body = 0.3f; q.slope = 0.12f; q.neckL = 0.3f; q.neckA = 0.8f; q.head = 0.1f; q.snout = 1.0f; q.horns = H_OSSICONE; q.ears = E_TALL; q.earS = 1.4f; q.tail = T_TUFT; q.tailL = 0.35f; q.mark |= M_ZEBRA | M_DARKLEGS; q.snoutCol = 1; return q; }
    if (has("pangolin")) { q.leg = 0.2f; q.body = 0.62f; q.bodyW = 1.35f; q.slope = -0.1f; q.neckL = 0.03f; q.head = 0.14f; q.snout = 1.0f; q.snoutW = 0.4f; q.ears = E_NONE; q.tail = T_HEAVY; q.tailL = 1.0f; q.extra |= X_CLAWS; q.snoutCol = 3; return q; }
    if (has("anteater")) { q.leg = 0.4f; q.body = 0.42f; q.neckL = 0.05f; q.neckA = -0.2f; q.head = 0.1f; q.snout = 3.5f; q.snoutW = 0.3f; q.ears = E_ROUND; q.earS = 0.5f; q.tail = T_BUSHY; q.tailL = 0.6f; q.mark |= M_SIDESTRIPE; q.extra |= X_CLAWS | X_SHAGGY; q.snoutCol = 2; return q; }
    if (has("mongoose") || has("weasel")) { q.leg = 0.2f; q.body = 0.65f; q.bodyL = 1.1f; q.bodyW = 0.7f; q.neckL = 0.15f; q.neckA = 0.5f; q.head = 0.18f; q.snout = 0.5f; q.snoutW = 0.5f; q.ears = E_ROUND; q.earS = 0.6f; q.tail = has("weasel") ? T_THIN : T_BUSHY; q.tailL = has("weasel") ? 0.45f : 0.75f; q.snoutCol = 1; if (has("weasel")) { q.mark |= M_THROAT; q.bodyL = 1.35f; q.bodyW = 0.55f; q.leg = 0.28f; q.body = 0.55f; q.head = 0.2f; } return q; }
    if (has("prairie dog") || has("marmot")) { q.pose = 1; q.head = 0.22f; q.snout = 0.35f; q.ears = E_ROUND; q.earS = 0.4f; q.tail = has("marmot") ? T_BUSHY : T_STUB; q.tailL = 0.3f; q.bodyW = 1.25f; q.snoutCol = has("marmot") ? 2 : 1; return q; }
    if (has("mouse") || has("vole")) { q.leg = 0.2f; q.body = 0.6f; q.neckL = 0; q.head = 0.3f; q.snout = has("vole") ? 0.35f : 0.7f; q.snoutW = 0.5f; q.ears = E_ROUND; q.earS = has("vole") ? 0.5f : 1.6f; q.tail = T_THIN; q.tailL = has("vole") ? 0.3f : 1.0f; q.snoutCol = 3; return q; }
    if (has("dingo")) { q.leg = 0.5f; q.body = 0.33f; q.neckL = 0.14f; q.neckA = 0.6f; q.head = 0.14f; q.snout = 0.9f; q.snoutW = 0.5f; q.ears = E_TALL; q.tail = T_BUSHY; q.tailL = 0.4f; q.snoutCol = 1; q.mark |= M_THROAT | M_DARKLEGS; return q; }
    if (has("wild dog")) { q.leg = 0.55f; q.body = 0.3f; q.neckL = 0.14f; q.neckA = 0.6f; q.head = 0.14f; q.snout = 0.7f; q.snoutW = 0.55f; q.ears = E_ROUND; q.earS = 2.8f; q.tail = T_BUSHY; q.tailL = 0.4f; q.snoutCol = 2; q.mark |= M_SPOTS | M_MASK; return q; }
    if (has("pig")) { q.leg = 0.3f; q.body = 0.55f; q.bodyW = 1.25f; q.neckL = 0.02f; q.head = 0.18f; q.snout = 0.6f; q.snoutW = 0.7f; q.ears = E_FLAP; q.earS = 0.7f; q.tail = T_CURLUP; q.tailL = 0.15f; q.snoutCol = 3; return q; }
    if (has("yak")) { q.leg = 0.33f; q.body = 0.5f; q.slope = 0.18f; q.neckL = 0.02f; q.neckA = -0.3f; q.head = 0.17f; q.snout = 0.5f; q.snoutW = 0.8f; q.horns = H_COW; q.tail = T_HORSE; q.tailL = 0.45f; q.extra |= X_SHAGGY | X_HUMP; q.ears = E_SIDE; q.snoutCol = 1; q.mark |= M_BLAZE; return q; }
    if (has("water buffalo")) { q.leg = 0.38f; q.body = 0.45f; q.bodyW = 1.15f; q.neckL = 0.05f; q.neckA = 0.1f; q.head = 0.15f; q.snout = 0.6f; q.snoutW = 0.8f; q.horns = H_SWEEP; q.tail = T_TUFT; q.tailL = 0.4f; q.ears = E_SIDE; q.snoutCol = 2; return q; }
    if (has("donkey")) { q.leg = 0.5f; q.body = 0.36f; q.neckL = 0.3f; q.neckA = 0.85f; q.neckW = 0.55f; q.head = 0.14f; q.snout = 1.3f; q.snoutW = 0.75f; q.tail = T_TUFT; q.tailL = 0.4f; q.extra |= X_MANE; q.ears = E_LONG; q.earS = 2.2f; q.snoutCol = 4; q.bodyW = 0.8f; return q; }
    if (has("moose")) { q.leg = 0.55f; q.body = 0.32f; q.slope = 0.08f; q.neckL = 0.12f; q.neckA = 0.4f; q.head = 0.12f; q.snout = 1.3f; q.snoutW = 0.7f; q.snoutCol = 1; q.horns = H_PALM; q.tail = T_STUB; q.extra |= X_BEARD | X_HUMP; return q; }
    if (has("deer") || has("elk") || has("muntjac") || has("reindeer")) {
        q.leg = 0.56f; q.body = 0.28f; q.neckL = 0.3f; q.neckA = 0.95f; q.neckW = 0.45f; q.head = 0.13f; q.snout = 0.85f; q.snoutW = 0.55f; q.tail = T_STUB; q.ears = E_TALL; q.earS = 0.9f; q.snoutCol = 1;
        q.horns = has("reindeer") ? H_CARIBOU : has("muntjac") ? H_SPIKE : H_ANTLER;
        if (has("white-tailed")) { q.mark |= M_RUMP; q.tail = T_NONE; }
        if (has("mule")) { q.earS = 2.3f; q.tail = T_NONE; }
        if (has("roe")) { q.horns = H_SPIKE; q.mark |= M_RUMP; q.tail = T_NONE; q.leg = 0.52f; q.snout = 0.6f; }
        if (has("reindeer")) { q.extra |= X_MANE; q.leg = 0.5f; }
        if (has("muntjac")) { q.leg = 0.52f; q.body = 0.32f; q.slope = -0.08f; q.extra |= X_FANGS; q.bodyW = 0.62f; q.legW = 0.65f; q.earS = 1.1f; }
        return q;
    }
    if (has("musk ox")) { q.leg = 0.3f; q.body = 0.5f; q.slope = 0.12f; q.neckL = 0; q.neckA = -0.2f; q.head = 0.2f; q.snout = 0.5f; q.horns = H_BOSS; q.tail = T_NONE; q.extra |= X_SHAGGY | X_HUMP; q.ears = E_NONE; q.snoutCol = 4; return q; }
    if (has("bison")) { q.leg = 0.36f; q.body = 0.5f; q.slope = 0.25f; q.neckL = 0; q.neckA = -0.4f; q.head = 0.2f; q.snout = 0.45f; q.snoutW = 0.8f; q.horns = H_BISON; q.tail = T_TUFT; q.tailL = 0.2f; q.extra |= X_HUMP | X_BEARD | X_SHAGGY; q.ears = E_NONE; q.snoutCol = 2; return q; }
    if (has("cattle")) { q.leg = 0.42f; q.body = 0.42f; q.neckL = 0.1f; q.neckA = 0.25f; q.head = 0.15f; q.snout = 0.6f; q.snoutW = 0.8f; q.horns = H_COW; q.tail = T_TUFT; q.tailL = 0.45f; q.ears = E_SIDE; q.snoutCol = 3; q.mark |= M_BLAZE; return q; }
    if (has("sheep")) { q.leg = 0.44f; q.body = 0.4f; q.bodyW = 1.25f; q.neckL = 0.12f; q.neckA = 0.7f; q.head = 0.15f; q.snout = 0.6f; q.horns = H_CURL; q.tail = T_STUB; q.ears = E_SIDE; q.snoutCol = 2; q.mark |= M_DARKLEGS; return q; }
    if (has("mountain goat")) { q.leg = 0.45f; q.body = 0.42f; q.slope = 0.1f; q.neckL = 0.12f; q.head = 0.12f; q.snout = 0.7f; q.horns = H_GOAT; q.tail = T_STUB; q.extra |= X_BEARD | X_SHAGGY; q.snoutCol = 1; return q; }
    if (has("pronghorn")) { q.leg = 0.55f; q.body = 0.3f; q.neckL = 0.26f; q.neckA = 0.85f; q.head = 0.11f; q.snout = 0.8f; q.horns = H_PRONG; q.tail = T_STUB; q.mark |= M_RUMP | M_THROAT; q.snoutCol = 2; return q; }
    if (has("saiga")) { q.leg = 0.48f; q.body = 0.36f; q.neckL = 0.12f; q.neckA = 0.4f; q.head = 0.13f; q.snout = 0.6f; q.snoutW = 0.9f; q.noseUp = 1; q.horns = H_BACK; q.extra |= X_SHAGGY; q.tail = T_STUB; q.snoutCol = 1; q.bodyW = 0.8f; q.legW = 0.7f; return q; }
    if (has("wildebeest")) { q.leg = 0.55f; q.body = 0.32f; q.bodyW = 0.8f; q.legW = 0.8f; q.slope = 0.28f; q.neckL = 0.14f; q.neckA = 0.2f; q.head = 0.13f; q.snout = 1.1f; q.snoutW = 0.8f; q.horns = H_WILDEBEEST; q.tail = T_HORSE; q.tailL = 0.45f; q.extra |= X_MANE | X_BEARD; q.snoutCol = 2; return q; }
    if (has("zebra") || has("horse")) { q.leg = 0.52f; q.body = 0.33f; q.neckL = 0.36f; q.neckA = 0.95f; q.neckW = 0.5f; q.head = 0.12f; q.snout = 1.5f; q.snoutW = 0.7f; q.tail = T_HORSE; q.tailL = 0.45f; q.extra |= X_MANE; q.ears = E_TALL; q.earS = 0.7f; q.snoutCol = 2; if (has("zebra")) q.mark |= M_ZEBRA; return q; }
    if (has("camel")) { q.leg = 0.55f; q.body = 0.28f; q.neckL = 0.5f; q.neckA = 0.2f; q.neckW = 0.45f; q.head = 0.08f; q.snout = 1.2f; q.tail = T_TUFT; q.tailL = 0.3f; q.extra |= X_HUMP2; q.ears = E_ROUND; q.snoutCol = 1; return q; }
    if (has("llama")) { q.leg = 0.45f; q.body = 0.3f; q.neckL = 0.42f; q.neckA = 1.35f; q.neckW = 0.5f; q.head = 0.09f; q.snout = 0.9f; q.tail = T_STUB; q.ears = E_TALL; q.earS = 1.3f; q.extra |= X_SHAGGY; q.snoutCol = 1; return q; }
    if (has("giraffe")) { q.leg = 0.38f; q.body = 0.2f; q.slope = 0.08f; q.neckL = 0.5f; q.neckA = 1.15f; q.neckW = 0.5f; q.head = 0.055f; q.snout = 1.1f; q.horns = H_OSSICONE; q.tail = T_TUFT; q.tailL = 0.4f; q.mark |= M_GIRAFFE; q.extra |= X_MANE; q.snoutCol = 1; return q; }
    if (has("elephant") || has("mammoth")) {
        q.leg = 0.42f; q.body = 0.45f; q.neckL = 0.02f; q.head = 0.2f; q.snout = 0.2f; q.ears = E_FLAP; q.tail = T_TUFT; q.tailL = 0.2f; q.extra |= X_TRUNK | X_TUSKS; q.legW = 1.5f; q.snoutCol = 1;
        if (has("mammoth")) { q.ears = E_ROUND; q.earS = 0.6f; q.extra |= X_SHAGGY | X_HUMP; q.slope = 0.12f; }
        return q;
    }
    if (has("rhino")) { q.leg = 0.33f; q.body = 0.5f; q.slope = 0.1f; q.neckL = 0.03f; q.neckA = -0.3f; q.head = 0.17f; q.snout = 0.8f; q.snoutW = 0.8f; q.horns = H_RHINO; q.tail = T_STUB; q.extra |= X_SHAGGY | X_HUMP; q.legW = 1.4f; q.snoutCol = 1; return q; }
    if (has("tapir")) { q.leg = 0.4f; q.body = 0.48f; q.neckL = 0.05f; q.neckA = 0.2f; q.head = 0.15f; q.snout = 0.8f; q.snoutW = 0.5f; q.noseUp = -1; q.tail = T_STUB; q.ears = E_ROUND; q.mark |= M_SADDLE; q.snoutCol = 1; return q; }
    if (has("capybara")) { q.leg = 0.26f; q.body = 0.55f; q.neckL = 0.02f; q.head = 0.27f; q.snout = 1.1f; q.snoutW = 0.95f; q.tail = T_NONE; q.ears = E_ROUND; q.earS = 0.4f; q.snoutCol = 1; return q; }
    if (has("boar")) { q.leg = 0.36f; q.body = 0.5f; q.slope = 0.18f; q.neckL = 0.02f; q.neckA = -0.3f; q.head = 0.17f; q.snout = 0.9f; q.snoutW = 0.6f; q.tail = T_THIN; q.tailL = 0.15f; q.extra |= X_BOARTUSK | X_MANE; q.snoutCol = 3; return q; }
    if (has("rabbit") || has("hare")) { q.pose = 2; q.head = 0.3f; q.snout = 0.3f; q.ears = E_LONG; q.earS = has("hare") ? 1.3f : 1.0f; q.tail = T_STUB; q.snoutCol = 1; return q; }
    if (has("ground squirrel")) { q.pose = 1; q.head = 0.22f; q.snout = 0.4f; q.ears = E_ROUND; q.earS = 0.5f; q.tail = T_THIN; q.tailL = 0.35f; q.mark |= M_STRIPES; q.snoutCol = 1; return q; }
    if (has("squirrel")) { q.pose = 2; q.head = 0.28f; q.snout = 0.4f; q.ears = E_TUFT; q.tail = T_CURLUP; q.tailL = 0.9f; q.snoutCol = 1; return q; }
    if (has("hyrax")) { q.leg = 0.25f; q.body = 0.55f; q.bodyW = 1.1f; q.neckL = 0.02f; q.head = 0.24f; q.snout = 0.35f; q.ears = E_ROUND; q.earS = 0.5f; q.tail = T_NONE; q.snoutCol = 2; return q; }
    if (has("pika") || has("lemming")) { q.pose = 2; q.head = 0.24f; q.snout = 0.25f; q.ears = has("lemming") ? E_NONE : E_ROUND; q.earS = has("pika") ? 1.4f : 0.8f; q.tail = has("lemming") ? T_STUB : T_NONE; q.bodyW = 1.0f; q.snoutCol = 1; if (has("lemming")) q.mark |= M_FACESTRIPE; return q; }
    if (has("beaver")) { q.leg = 0.22f; q.body = 0.7f; q.bodyW = 1.2f; q.neckL = 0.02f; q.head = 0.3f; q.snout = 0.45f; q.ears = E_ROUND; q.earS = 0.6f; q.tail = T_PADDLE; q.tailL = 0.55f; q.extra |= X_BUCKTEETH; q.snoutCol = 1; return q; }
    if (has("muskrat")) { q.leg = 0.2f; q.body = 0.7f; q.bodyW = 1.25f; q.neckL = 0.02f; q.head = 0.26f; q.snout = 0.45f; q.ears = E_ROUND; q.earS = 0.5f; q.tail = T_FLATV; q.tailL = 0.7f; q.snoutCol = 1; return q; }
    if (has("sea otter")) { q.leg = 0.2f; q.body = 0.62f; q.bodyL = 1.0f; q.neckL = 0.08f; q.neckA = 0.5f; q.head = 0.24f; q.snout = 0.35f; q.ears = E_NONE; q.tail = T_HEAVY; q.tailL = 0.35f; q.snoutCol = 0; q.mark |= M_BLAZE; return q; }
    if (has("otter") || has("marten")) { q.leg = 0.28f; q.body = 0.58f; q.bodyL = 1.0f; q.bodyW = 0.85f; q.neckL = 0.15f; q.neckA = 0.5f; q.head = 0.22f; q.snout = 0.4f; q.ears = E_ROUND; q.earS = has("marten") ? 1.3f : 0.6f; q.tail = has("marten") ? T_BUSHY : T_HEAVY; q.tailL = has("marten") ? 0.45f : 0.55f; q.snoutCol = has("marten") ? 1 : 0; q.mark |= M_THROAT; return q; }
    if (has("badger")) { q.leg = 0.25f; q.body = 0.65f; q.bodyW = 1.5f; q.neckL = 0.02f; q.head = 0.25f; q.snout = 0.7f; q.snoutW = 0.5f; q.ears = E_ROUND; q.earS = 0.6f; q.tail = T_STUB; q.mark |= M_FACESTRIPE; q.snoutCol = 4; q.extra |= X_CLAWS; return q; }
    if (has("hedgehog")) { q.pose = 0; q.leg = 0.18f; q.body = 0.75f; q.bodyW = 1.5f; q.neckL = 0; q.head = 0.25f; q.snout = 0.7f; q.snoutW = 0.4f; q.ears = E_ROUND; q.earS = 0.5f; q.tail = T_NONE; q.extra |= X_SPINES; q.snoutCol = 0; return q; }
    if (has("porcupine")) { q.leg = 0.25f; q.body = 0.62f; q.bodyW = 1.3f; q.slope = -0.1f; q.neckL = 0; q.head = 0.2f; q.snout = 0.4f; q.ears = E_NONE; q.tail = T_STUB; q.extra |= X_QUILLS; q.snoutCol = 2; return q; }
    if (has("armadillo")) { q.leg = 0.2f; q.body = 0.65f; q.bodyW = 1.3f; q.neckL = 0.02f; q.head = 0.18f; q.snout = 0.9f; q.snoutW = 0.4f; q.ears = E_TALL; q.earS = 0.6f; q.tail = T_THIN; q.tailL = 0.45f; q.extra |= X_BANDS; q.snoutCol = 3; return q; }
    if (has("raccoon")) { q.leg = 0.35f; q.body = 0.5f; q.bodyW = 1.2f; q.slope = -0.08f; q.neckL = 0.03f; q.head = 0.22f; q.snout = 0.5f; q.ears = E_POINT; q.earS = 0.8f; q.tail = T_RING; q.tailL = 0.5f; q.mark |= M_MASK; q.snoutCol = 4; return q; }
    if (has("red panda")) { q.leg = 0.33f; q.body = 0.45f; q.neckL = 0.03f; q.head = 0.22f; q.snout = 0.35f; q.ears = E_POINT; q.tail = T_RING; q.tailL = 0.6f; q.mark |= M_DARKLEGS | M_MASK; q.snoutCol = 4; return q; }
    if (has("skunk")) { q.leg = 0.25f; q.body = 0.6f; q.bodyW = 1.2f; q.slope = -0.1f; q.neckL = 0.02f; q.head = 0.22f; q.snout = 0.5f; q.ears = E_ROUND; q.earS = 0.6f; q.tail = T_CURLUP; q.tailL = 0.7f; q.mark |= M_SKUNK; q.snoutCol = 1; return q; }
    if (has("aardvark")) { q.leg = 0.33f; q.body = 0.55f; q.slope = -0.22f; q.neckL = 0.05f; q.neckA = -0.4f; q.head = 0.13f; q.snout = 2.2f; q.snoutW = 0.35f; q.ears = E_TALL; q.earS = 1.8f; q.tail = T_HEAVY; q.tailL = 0.5f; q.snoutCol = 3; q.extra |= X_CLAWS; return q; }
    if (has("meerkat")) { q.pose = 1; q.head = 0.16f; q.snout = 0.6f; q.snoutW = 0.5f; q.ears = E_ROUND; q.earS = 0.6f; q.tail = T_THIN; q.tailL = 0.5f; q.mark |= M_MASK; q.snoutCol = 1; return q; }
    if (has("tree shrew")) { q.leg = 0.38f; q.body = 0.42f; q.bodyW = 0.7f; q.legW = 0.7f; q.slope = -0.12f; q.neckL = 0.08f; q.head = 0.2f; q.snout = 0.95f; q.snoutW = 0.32f; q.ears = E_ROUND; q.earS = 0.5f; q.tail = T_BUSHY; q.tailL = 0.9f; q.snoutCol = 1; return q; }
    if (has("mole") && !has("rat")) { q.leg = 0.12f; q.body = 0.85f; q.bodyW = 1.2f; q.neckL = 0; q.head = 0.28f; q.snout = 0.8f; q.snoutW = 0.45f; q.ears = E_NONE; q.tail = T_STUB; q.extra |= X_DIGPAWS; q.snoutCol = 3; if (has("star")) q.noseUp = 2; return q; }
    if (has("mole-rat")) { q.leg = 0.18f; q.body = 0.75f; q.neckL = 0; q.head = 0.3f; q.snout = 0.4f; q.ears = E_NONE; q.tail = T_THIN; q.tailL = 0.25f; q.extra |= X_BUCKTEETH; q.snoutCol = 1; return q; }
    if (has("rat")) { q.leg = 0.3f; q.body = 0.55f; q.neckL = 0.03f; q.head = 0.22f; q.snout = 0.8f; q.snoutW = 0.5f; q.ears = E_ROUND; q.earS = 1.2f; q.tail = T_THIN; q.tailL = 1.0f; q.snoutCol = 3; return q; }
    if (has("ground sloth")) { q.pose = 0; q.leg = 0.42f; q.body = 0.55f; q.slope = 0.1f; q.head = 0.12f; q.snout = 0.5f; q.ears = E_NONE; q.tail = T_HEAVY; q.tailL = 0.3f; q.extra |= X_CLAWS | X_SHAGGY; q.legW = 1.4f; q.snoutCol = 4; return q; }
    if (has("panda") || has("bear")) {
        q.leg = 0.4f; q.body = 0.5f; q.bodyW = 1.25f; q.slope = 0.06f; q.neckL = 0.06f; q.neckA = 0.3f; q.head = 0.17f; q.snout = 0.5f; q.snoutW = 0.6f; q.ears = E_ROUND; q.tail = T_STUB; q.legW = 1.4f; q.snoutCol = has("black") || has("brown") ? 4 : 1;
        if (has("polar")) { q.neckL = 0.2f; q.neckA = 0.25f; q.head = 0.13f; q.snout = 0.7f; q.snoutCol = 1; }
        if (has("brown")) { q.slope = 0.15f; q.extra |= X_HUMP; }
        if (has("panda")) { q.mark |= M_PANDA; q.snout = 0.35f; q.head = 0.2f; q.snoutCol = 1; }
        return q;
    }
    if (has("wolf") || has("coyote") || has("fox") || has("jackal") || has("dog") || has("dhole")) {
        q.leg = 0.5f; q.body = 0.33f; q.neckL = 0.14f; q.neckA = 0.6f; q.head = 0.14f; q.snout = 0.9f; q.snoutW = 0.5f; q.ears = E_TALL; q.earS = 1.0f; q.tail = T_BUSHY; q.tailL = 0.4f; q.snoutCol = 1; q.mark |= M_THROAT;
        if (has("fox")) { q.leg = 0.42f; q.tailL = 0.6f; q.earS = 1.2f; q.snout = 1.0f; q.snoutW = 0.4f; q.mark |= M_DARKLEGS; }
        if (has("arctic")) { q.earS = 0.7f; q.snout = 0.7f; q.mark &= ~M_DARKLEGS; q.extra |= X_SHAGGY; }
        return q;
    }
    if (has("hyena")) { q.leg = 0.5f; q.body = 0.36f; q.slope = 0.22f; q.neckL = 0.14f; q.neckA = 0.4f; q.head = 0.16f; q.snout = 0.7f; q.snoutW = 0.65f; q.ears = E_ROUND; q.earS = 1.3f; q.tail = T_TUFT; q.tailL = 0.25f; q.mark |= M_SPOTS; q.extra |= X_MANE; q.snoutCol = 2; return q; }
    if (has("wolverine")) { q.leg = 0.33f; q.body = 0.5f; q.bodyW = 1.2f; q.slope = -0.05f; q.neckL = 0.03f; q.head = 0.2f; q.snout = 0.5f; q.ears = E_ROUND; q.earS = 0.7f; q.tail = T_BUSHY; q.tailL = 0.4f; q.mark |= M_SIDESTRIPE | M_MASK; q.snoutCol = 2; q.extra |= X_CLAWS | X_SHAGGY; return q; }
    if (has("lynx") || has("cougar") || has("leopard") || has("jaguar") || has("tiger") || has("lion") || has("cheetah") || has("cat")) {
        q.leg = 0.46f; q.body = 0.34f; q.neckL = 0.1f; q.neckA = 0.45f; q.head = 0.14f; q.snout = 0.3f; q.snoutW = 0.7f; q.ears = E_ROUND; q.earS = 0.8f; q.tail = T_LONGCAT; q.tailL = 0.5f; q.snoutCol = 4; q.bodyL = 1.05f;
        if (has("lynx")) { q.leg = 0.54f; q.legW = 1.1f; q.body = 0.3f; q.bodyW = 0.85f; q.head = 0.13f; q.mark |= M_SPOTS; q.slope = -0.06f; q.tail = T_STUB; q.ears = E_TUFT; q.earS = 1.4f; q.extra |= X_BEARD; q.bodyL = 0.85f; q.mark &= ~M_SPOTS; }
        if (has("cougar")) { q.tailL = 0.6f; q.head = 0.13f; }
        if (has("snow leopard")) { q.tailL = 0.7f; q.mark |= M_SPOTS; q.extra |= X_SHAGGY; q.leg = 0.4f; }
        else if (has("leopard") || has("jaguar")) q.mark |= M_SPOTS;
        if (has("jaguar")) { q.head = 0.16f; q.bodyW = 1.15f; q.tailL = 0.5f; }
        if (has("cheetah")) { q.leg = 0.58f; q.body = 0.28f; q.head = 0.11f; q.mark |= M_SPOTS | M_TEAR; q.bodyW = 0.85f; }
        if (has("tiger")) { q.mark |= M_STRIPES; q.bodyW = 1.15f; }
        if (has("lion")) { q.extra |= X_LIONMANE; q.tail = T_TUFT; q.tailL = 0.6f; q.snoutCol = 1; }
        if (has("saber")) { q.extra |= X_FANGS; q.tail = T_STUB; q.leg = 0.46f; q.bodyW = 1.05f; q.body = 0.34f; q.head = 0.16f; q.slope = 0.12f; q.ears = E_POINT; q.earS = 0.7f; }
        return q;
    }
    if (has("stalker")) { q.leg = 0.55f; q.body = 0.3f; q.slope = 0.1f; q.neckL = 0.18f; q.neckA = 0.2f; q.head = 0.14f; q.snout = 0.9f; q.ears = E_NONE; q.tail = T_THIN; q.tailL = 0.8f; q.extra |= X_CLAWS | X_FANGS; q.legW = 0.7f; q.snoutCol = 1; return q; }
    return q;
}

void buildQuad(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    Quad q = quadSpec(n, b.mp, b.len, b.hgt);
    const float L = b.len * q.bodyL, H = b.hgt, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2, dark = c1 * 0.6f;
    float Wd = std::max(0.05f, b.wid * q.bodyW);
    if (hasw(n, "sloth") && !hasw(n, "ground")) {  // hanging upside down from a branch by its hooked claws, face turned forward
        float by = H * 1.6f, r = std::max(0.08f, H * 0.32f);
        k.box(0, by, 0, std::max(0.04f, r * 0.25f), std::max(0.04f, r * 0.25f), L * 0.75f, v3{0.42f, 0.3f, 0.2f});  // the branch
        float bodyY = by - r * 1.6f;
        k.box(0, bodyY, 0, r * 0.75f, r * 0.7f, L * 0.4f, c1);                                       // the shaggy body, slung below
        k.box(0, bodyY - r * 0.5f, 0, r * 0.8f, r * 0.35f, L * 0.42f, c1 * 0.85f);                    // hanging fur
        for (int s = -1; s <= 1; s += 2) for (int f = -1; f <= 1; f += 2) {
            float z = f * L * 0.3f, sx = s * r * 0.55f;
            k.seg(sx, bodyY + r * 0.3f, z, by - r * 0.1f, z + f * L * 0.08f, r * 0.18f, r * 0.18f, c1 * 0.9f);  // long arms reaching up
            k.box(sx * 0.6f, by + r * 0.2f, z + f * L * 0.08f, 0.012f, r * 0.25f, r * 0.05f, IVORY, 0, false);   // hooked claws over the branch
        }
        float hz = L * 0.42f, hy = bodyY - r * 0.1f, hs = r * 0.55f;
        k.box(0, hy, hz, hs, hs * 0.9f, hs * 0.8f, mixc(c1, WHITE, 0.35f));                           // pale round face
        k.pair(hs * 0.45f, hy + hs * 0.1f, hz + hs * 0.81f, hs * 0.28f, hs * 0.15f, 0.01f, BLACK, 0, false);  // the dark eye stripes
        k.box(0, hy - hs * 0.35f, hz + hs * 0.81f, hs * 0.2f, hs * 0.12f, 0.01f, BLACK, 0, false);
        return;
    }
    if (hasw(n, "koala")) {  // in the fork of a gum tree, hugging the trunk: a round grey body, white chest, a big round head with
        // huge fluffy white-fringed ears out to the sides and a large black nose
        v3 bark{0.62f, 0.58f, 0.52f}, leaf{0.45f, 0.62f, 0.45f};
        float r = H * 0.3f;
        k.box(0, H * 1.0f, -r * 1.25f, r * 0.45f, H * 1.0f, r * 0.45f, bark);                                // the trunk at its back
        k.box(0, r * 0.15f, r * 0.2f, r * 0.25f, r * 0.15f, r * 1.4f, bark);                                 // the branch it sits on
        k.box(0, H * 1.95f, -r * 1.0f, r * 1.4f, r * 0.5f, r * 1.0f, leaf, 0, false);                          // gum leaves above
        k.box(0, H * 0.5f, r * 0.1f, r * 0.95f, r * 1.25f, r * 0.85f, c1);                                    // the body, upright
        k.box(0, H * 0.5f, r * 0.75f, r * 0.6f, r * 0.9f, r * 0.2f, c2, 0, false);                            // the white chest
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            k.bar3(v3{s2 * r * 0.8f, H * 0.75f, r * 0.3f}, v3{s2 * r * 0.6f, r * 0.4f, r * 0.9f}, r * 0.26f, r * 0.26f, c1 * 0.95f, true);  // arms down to the branch
            k.bar3(v3{s2 * r * 0.7f, H * 0.3f, r * 0.2f}, v3{s2 * r * 0.7f, r * 0.3f, r * 0.7f}, r * 0.3f, r * 0.3f, c1 * 0.95f, true);    // legs gripping
        }
        float hy2 = H * 0.5f + r * 1.9f, hz2 = r * 0.4f, hr = r * 0.85f;
        k.box(0, hy2, hz2, hr, hr * 0.85f, hr * 0.8f, c1);                                                    // the head, turned to look out sideways
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            k.box(s2 * hr * 1.35f, hy2 + hr * 0.55f, hz2, hr * 0.6f, hr * 0.65f, hr * 0.25f, c1);              // big round ears
            k.box(s2 * hr * 1.45f, hy2 + hr * 0.55f, hz2 + hr * 0.15f, hr * 0.5f, hr * 0.55f, hr * 0.12f, WHITE); // white fluff
        }
        k.box(0, hy2 - hr * 0.15f, hz2 + hr * 0.85f, hr * 0.32f, hr * 0.48f, hr * 0.15f, BLACK, 0, false);   // the big black nose
        k.pair(hr * 0.5f, hy2 + hr * 0.25f, hz2 + hr * 0.81f, hr * 0.1f, hr * 0.1f, 0.01f, BLACK, 0, false);
        return;
    }
    if (q.pose == 1 || q.pose == 2 || q.pose == 3) {
        // small sitters (hunched: rabbits, squirrels, pikas), sentinels standing up (meerkats), and hoppers (kangaroos)
        float hs, hy, hz;
        v3 belly = mixc(c2, c1, 0.2f);
        if (q.pose == 2) {
            k.box(0, H * 0.4f, -L * 0.04f, Wd * 0.5f, H * 0.3f, L * 0.3f, c1, -0.3f);
            k.box(0, H * 0.33f, L * 0.08f, Wd * 0.4f, H * 0.22f, L * 0.2f, belly, -0.3f);
            k.pair(Wd * 0.42f, H * 0.24f, -L * 0.14f, Wd * 0.15f, H * 0.2f, L * 0.18f, c1);           // haunches
            k.pair(Wd * 0.32f, 0.02f, -L * 0.02f, Wd * 0.12f, 0.02f, L * 0.18f, dark);                 // hind feet
            k.segPair(Wd * 0.22f, H * 0.35f, L * 0.2f, 0.02f, L * 0.26f, Wd * 0.08f, Wd * 0.08f, c1 * 0.9f);  // forelegs
            hs = std::max(0.04f, H * 0.24f * q.head / 0.3f); hy = H * 0.68f; hz = L * 0.27f;
        } else if (q.pose == 1) {
            k.box(0, H * 0.45f, 0, Wd * 0.45f, H * 0.27f, Wd * 0.5f, c1, -0.12f);
            k.box(0, H * 0.45f, Wd * 0.15f, Wd * 0.35f, H * 0.24f, Wd * 0.4f, belly, -0.12f);
            k.pair(Wd * 0.38f, H * 0.12f, -Wd * 0.1f, Wd * 0.16f, H * 0.12f, Wd * 0.35f, c1);           // haunches
            k.pair(Wd * 0.3f, 0.02f, Wd * 0.25f, Wd * 0.1f, 0.02f, Wd * 0.35f, dark);
            k.segPair(Wd * 0.3f, H * 0.6f, Wd * 0.45f, H * 0.45f, Wd * 0.65f, Wd * 0.07f, Wd * 0.07f, c1 * 0.9f);  // arms held in front
            hs = std::max(0.04f, H * 0.12f); hy = H * 0.8f; hz = Wd * 0.25f;
        } else {
            k.seg(0, H * 0.32f, -L * 0.12f, H * 0.68f, L * 0.12f, Wd * 0.5f, Wd * 0.5f, c1);         // body, leaning forward
            k.seg(0, H * 0.34f, -L * 0.06f, H * 0.62f, L * 0.16f, Wd * 0.4f, Wd * 0.42f, belly);
            k.pair(Wd * 0.4f, H * 0.28f, -L * 0.1f, Wd * 0.16f, H * 0.15f, L * 0.16f, c1);            // great thighs
            k.segPair(Wd * 0.35f, H * 0.2f, -L * 0.02f, 0.05f, -L * 0.14f, Wd * 0.1f, Wd * 0.1f, c1);
            k.pair(Wd * 0.32f, 0.025f, 0, Wd * 0.1f, 0.025f, L * 0.16f, dark);                          // long feet
            k.segPair(Wd * 0.3f, H * 0.62f, L * 0.14f, H * 0.45f, L * 0.22f, Wd * 0.06f, Wd * 0.06f, c1 * 0.9f);  // short arms
            hs = std::max(0.04f, H * 0.075f); hy = H * 0.86f; hz = L * 0.2f;
            k.seg(0, H * 0.66f, L * 0.12f, hy - hs * 0.3f, hz - hs * 0.3f, Wd * 0.25f, Wd * 0.25f, c1);  // neck
        }
        k.box(0, hy, hz, hs * 0.9f, hs, hs, c1);
        float sl = hs * q.snout * 1.6f;
        k.box(0, hy - hs * 0.3f, hz + hs + sl * 0.5f, hs * 0.5f, hs * 0.45f, sl * 0.5f + 0.005f, q.snoutCol == 1 ? c1 * 0.9f : c2);
        k.box(0, hy - hs * 0.15f, hz + hs + sl + 0.005f, hs * 0.22f, hs * 0.15f, 0.008f, BLACK, 0, false);
        k.pair(hs * 0.91f, hy + hs * 0.25f, hz + hs * 0.45f, 0.008f, hs * 0.16f, hs * 0.16f, BLACK, 0, false);
        if (q.mark & M_MASK) k.pair(hs * 0.92f, hy + hs * 0.2f, hz + hs * 0.4f, 0.006f, hs * 0.3f, hs * 0.35f, BLACK, 0, false);
        switch (q.ears) {
        case E_LONG: case E_TALL: k.segPair(hs * 0.4f, hy + hs * 0.8f, hz - hs * 0.3f, hy + hs * (0.8f + 2.0f * q.earS), hz - hs * (0.7f + 0.5f * q.earS), hs * 0.25f, hs * 0.09f, c1); break;
        case E_TUFT: k.pair(hs * 0.55f, hy + hs * 1.2f, hz - hs * 0.3f, hs * 0.2f, hs * 0.35f, hs * 0.08f, c1); k.pair(hs * 0.55f, hy + hs * 1.7f, hz - hs * 0.3f, hs * 0.07f, hs * 0.2f, hs * 0.07f, dark); break;
        case E_ROUND: k.pair(hs * 0.6f, hy + hs * 1.0f, hz - hs * 0.3f, hs * 0.3f * q.earS, hs * 0.3f * q.earS, hs * 0.08f, c1 * 0.85f); break;
        default: break;
        }
        float tl = L * q.tailL;
        switch (q.tail) {
        case T_HEAVY: k.chain(0, {{H * 0.3f, -L * 0.2f}, {H * 0.1f, -L * 0.2f - tl * 0.5f}, {0.04f, -L * 0.2f - tl}}, Wd * 0.25f, Wd * 0.1f, c1); break;
        case T_CURLUP: k.chain(0, {{H * 0.2f, -L * 0.3f}, {H * 0.5f, -L * 0.5f}, {H * 0.85f, -L * 0.42f}, {H * 1.0f, -L * 0.22f}}, Wd * 0.33f, Wd * 0.3f, c1); break;
        case T_BUSHY: k.chain(0, {{H * 0.15f, -L * 0.25f}, {H * 0.06f, -L * 0.25f - tl}}, Wd * 0.22f, Wd * 0.22f, c1); break;
        case T_THIN: k.chain(0, {{H * 0.12f, -Wd * 0.4f}, {0.03f, -Wd * 0.4f - tl * 0.6f}, {0.02f, -Wd * 0.4f - tl}}, 0.02f, 0.015f, c1); break;
        case T_STUB: k.box(0, H * 0.3f, -L * 0.33f, Wd * 0.18f, Wd * 0.18f, Wd * 0.15f, q.ears == E_LONG ? WHITE : c1); break;
        default: break;
        }
        if (q.mark & M_STRIPES) for (int i = -2; i <= 2; i++) k.box(i * Wd * 0.16f, H * 0.5f, -Wd * 0.48f, Wd * 0.04f, H * 0.2f, 0.01f, (i & 1) ? mixc(c1, BLACK, 0.5f) : mixc(c1, WHITE, 0.5f), 0, false);  // ground squirrel's stripes
        if (hasw(n, "lemming")) { k.box(0, H * 0.72f, -L * 0.04f, Wd * 0.3f, 0.01f, L * 0.26f, BLACK, -0.3f, false); k.box(0, hy + hs, hz, hs * 0.86f, 0.01f, hs * 1.01f, BLACK, 0, false); }  // the dark cap and back
        if (hasw(n, "pika")) k.pair(hs * 0.6f, hy + hs * 1.0f, hz - hs * 0.28f, hs * 0.3f * q.earS * 0.8f, hs * 0.3f * q.earS * 0.8f, 0.01f, WHITE, 0, false);  // the pale ear rims
        if (hasw(n, "hyrax")) { k.box(0, H * 0.72f, -L * 0.08f, Wd * 0.1f, 0.01f, L * 0.06f, mixc(c1, BLACK, 0.6f), -0.3f, false); k.pair(Wd * 0.3f, 0.02f, L * 0.08f, Wd * 0.12f, 0.03f, Wd * 0.1f, BLACK, 0, false); }
        if (hasw(n, "ground sloth")) {  // reared up on its heavy tail, long arms hooking a leafy branch down to its mouth
            k.box(0, H * 1.25f, Wd * 0.7f, 0.05f, 0.05f, Wd * 1.2f, v3{0.42f, 0.3f, 0.2f}, 0.3f);
            k.box(0, H * 1.2f, Wd * 1.3f, Wd * 0.35f, H * 0.1f, Wd * 0.4f, v3{0.3f, 0.5f, 0.25f});
            for (int s2 = -1; s2 <= 1; s2 += 2) { k.seg(s2 * Wd * 0.4f, H * 0.65f, Wd * 0.3f, H * 1.15f, Wd * 0.6f, Wd * 0.14f, Wd * 0.14f, c1); for (int c = -1; c <= 1; c++) k.box(s2 * Wd * 0.4f + c * 0.03f, H * 1.25f, Wd * 0.66f, 0.012f, H * 0.06f, 0.012f, IVORY, 0, false); }
            k.chain(0, {{H * 0.2f, -Wd * 0.3f}, {0.05f, -Wd * 0.8f}}, Wd * 0.3f, Wd * 0.15f, c1);
        }
        return;
    }
    // standing on four legs
    float legH = H * q.leg, bodyH = H * q.body;
    const float lw = std::max(std::min(0.03f, H * 0.1f), Wd * 0.13f * q.legW);
    const float bl = L * 0.32f;                                  // half the trunk's length
    const float sh = q.slope * H;                                // shoulders above hips
    const float midY = legH + bodyH * 0.5f;
    const float bodyPitch = std::atan2(sh, bl * 2);              // (tilts up toward the front)
    // trunk: chest and hindquarters, so a sloped back reads
    k.box(0, midY + sh * 0.5f, bl * 0.45f, Wd * 0.5f, bodyH * 0.5f + sh * 0.25f, bl * 0.55f, c1);
    k.box(0, midY + sh * 0.05f, -bl * 0.45f, Wd * 0.47f, bodyH * 0.47f, bl * 0.55f, c1, bodyPitch * 0.5f);
    if (!(q.mark & M_PANDA) && !(q.extra & X_SHAGGY && b.hgt > 1)) k.box(0, legH + bodyH * 0.1f, 0, Wd * 0.4f, bodyH * 0.12f, bl * 0.75f, c2);  // belly
    float topF = legH + bodyH + sh;  // top of the shoulders
    // humps
    if (q.extra & X_HUMP) k.box(0, topF - bodyH * 0.05f, bl * 0.55f, Wd * 0.4f, bodyH * 0.25f + sh * 0.2f, bl * 0.35f, c1 * 0.9f);
    if (q.extra & X_HUMP2) { k.box(0, topF + bodyH * 0.25f, bl * 0.35f, Wd * 0.35f, bodyH * 0.35f, bl * 0.22f, c1); k.box(0, topF + bodyH * 0.2f, -bl * 0.35f, Wd * 0.35f, bodyH * 0.3f, bl * 0.22f, c1); }
    // coat
    if (q.extra & X_SHAGGY) {  // long hair hanging from the flanks
        float skirt = H > 1.0f ? legH * 0.55f : legH * 0.3f;
        k.box(0, legH + bodyH * 0.35f - skirt * 0.5f, bl * 0.1f, Wd * 0.53f, bodyH * 0.35f + skirt * 0.5f, bl * 0.95f, c1 * 0.8f);
    }
    if (q.extra & X_QUILLS) for (int i = 0; i < 7; i++) for (int s = -1; s <= 1; s++) {
        float z = bl * (0.6f - i * 0.25f), y = topF - sh * 0.5f + bodyH * 0.1f;
        k.seg(s * Wd * 0.3f, y, z, y + bodyH * (0.6f + 0.1f * (i & 1)), z - bl * 0.6f, 0.018f, 0.018f, i & 1 ? WHITE : mixc(c1, WHITE, 0.5f), false);
    }
    if (q.extra & X_SPINES) for (int i = 0; i < 5; i++) for (int s = -2; s <= 2; s++) {
        float z = bl * (0.5f - i * 0.25f), y = legH + bodyH * (0.75f + 0.25f * std::cos(s * 0.6f)), x = s * Wd * 0.2f;
        k.seg(x, y, z, y + bodyH * 0.35f, z - bl * 0.25f, 0.02f, 0.02f, (i + s) & 1 ? mixc(c1, WHITE, 0.6f) : c1 * 0.7f, false);
    }
    if (q.extra & X_BANDS) for (int i = -3; i <= 3; i++) k.box(0, midY + bodyH * 0.05f, i * bl * 0.27f, Wd * 0.53f, bodyH * 0.53f, bl * 0.05f, mixc(c1, BLACK, 0.4f), 0, false);
    if (hasw(b.name, "pangolin"))  // overlapping scale plates like a pine cone: staggered rows of jutting tiles, light edges
        for (int i = 0; i < 6; i++) for (int s = -2; s <= 2; s++) {
            float z = bl * (0.85f - i * 0.33f) + (s & 1) * bl * 0.15f, a = s * 0.55f;
            k.box(std::sin(a) * Wd * 0.5f, legH + bodyH * (0.55f + 0.47f * std::cos(a)), z, Wd * 0.17f, bodyH * 0.1f, bl * 0.13f, (i + s) & 1 ? mixc(c1, WHITE, 0.25f) : c1 * 0.85f, -0.35f);
        }
    // markings on the trunk
    if (q.mark & M_ZEBRA) for (int i = -4; i <= 4; i++) k.box(0, midY + sh * 0.3f, i * bl * 0.22f, Wd * 0.52f, bodyH * 0.52f, bl * 0.045f, BLACK, 0, false);
    if (q.mark & M_STRIPES) for (int i = -3; i <= 3; i++) k.box(0, midY + bodyH * 0.15f, i * bl * 0.27f, Wd * 0.52f, bodyH * 0.38f, bl * 0.04f, BLACK, 0, false);
    if (q.mark & (M_SPOTS | M_GIRAFFE)) {
        const bool gir = (q.mark & M_GIRAFFE) != 0;
        for (int i = 0; i < (gir ? 14 : 18); i++) {
            float u = ((i * 37) % 17) / 17.0f, v = ((i * 53) % 13) / 13.0f;
            float s = (i & 1) ? 1.f : -1.f, z = bl * (0.85f - 1.7f * u), y = legH + bodyH * (0.25f + 0.65f * v) + sh * 0.5f;
            float r = gir ? bodyH * 0.16f : bodyH * 0.07f;
            k.box(s * Wd * 0.505f, y, z, 0.01f, r, r, gir ? mixc(c1, BLACK, 0.55f) : BLACK, 0, false);
        }
    }
    if (q.mark & M_SKUNK) k.box(0, topF + 0.005f, 0, Wd * 0.22f, 0.02f, bl * 0.95f, WHITE, 0, false), k.pair(Wd * 0.2f, topF - bodyH * 0.1f, 0, Wd * 0.1f, bodyH * 0.15f, bl * 0.9f, WHITE, 0, false);
    if (q.mark & M_SADDLE) k.box(0, midY + sh * 0.3f, -bl * 0.25f, Wd * 0.51f, bodyH * 0.51f, bl * 0.35f, WHITE);
    if (q.mark & M_RUMP) k.box(0, midY + bodyH * 0.1f, -bl * 1.0f, Wd * 0.35f, bodyH * 0.35f, 0.02f, WHITE, 0, false);
    if (q.mark & M_SIDESTRIPE) k.pair(Wd * 0.505f, midY + bodyH * 0.1f, 0, 0.01f, bodyH * 0.1f, bl * 0.9f, mixc(c1, WHITE, 0.6f), 0, false);
    if (q.mark & M_PANDA) {  // white with a black band over the shoulders and black legs
        k.box(0, midY + sh * 0.5f, bl * 0.6f, Wd * 0.52f, bodyH * 0.52f, bl * 0.2f, BLACK, 0, false);
    }
    // neck and head
    float hs = std::max(std::min(0.05f, H * 0.32f), H * q.head);  // (a floor so small heads still show, but not a big head on a small animal)
    float nx0 = bl * 0.9f, ny0 = topF - bodyH * 0.35f;
    float na = (m.grazing && q.leg > 0.4f && q.neckL > 0.1f) ? -0.9f : q.neckA;
    float nl = H * q.neckL;
    float nx1 = nx0 + std::cos(na) * nl, ny1 = ny0 + std::sin(na) * nl;
    if (nl > 0.01f) {
        float nw = std::max(0.04f, Wd * 0.5f * q.neckW);
        k.seg(0, ny0, nx0, ny1, nx1, nw * 0.9f, nw, c1);
        if (q.extra & X_MANE) k.seg(0, ny0 + nw * 0.9f, nx0 - nw * 0.3f, ny1 + nw * 0.8f, nx1 - nw * 0.3f, nw * 0.35f, nw * 0.45f, (q.mark & M_ZEBRA) ? BLACK : mixc(c1, BLACK, 0.5f));
        if (q.mark & M_ZEBRA) for (int i = 1; i < 4; i++) { float t = i / 4.0f; k.box(0, ny0 + (ny1 - ny0) * t, nx0 + (nx1 - nx0) * t, nw * 0.92f, nw * 1.02f, 0.025f, BLACK, std::atan2(-(ny1 - ny0), nx1 - nx0) + 1.57f, false); }
        if (q.mark & M_GIRAFFE) for (int i = 1; i < 6; i++) { float t = i / 6.0f; k.pair(nw * 0.92f, ny0 + (ny1 - ny0) * t, nx0 + (nx1 - nx0) * t, 0.01f, nw * 0.5f, nw * 0.5f, mixc(c1, BLACK, 0.55f), 0, false); }
    }
    // the head: a skull box tilted with the neck's end; the muzzle ahead of it
    float hy = ny1 + hs * 0.2f, hz = nx1 + hs * 0.6f;
    if (nl <= 0.01f) { hy = ny0 + hs * 0.1f; hz = bl * 1.0f + hs * 0.85f; }
    if (q.neckA < -0.1f && nl > 0) { hy = ny1 - hs * 0.2f; }
    float hp = (q.neckA < 0 || (m.grazing && nl > 0.1f)) ? 0.5f : 0.0f;  // (a low head points its nose down a little)
    v3 headC = c1 * 0.95f;
    if (q.mark & M_PANDA) headC = WHITE;
    k.box(0, hy, hz, hs * 0.85f, hs, hs, headC, hp);
    float sl = hs * 2 * q.snout, sw2 = hs * q.snoutW;
    v3 snC = q.snoutCol == 0 ? c2 : q.snoutCol == 1 ? c1 * 0.88f : q.snoutCol == 2 ? mixc(c1, BLACK, 0.6f) : q.snoutCol == 3 ? PINK : mixc(c1, c2, 0.5f);
    float sy = hy - hs * 0.35f - std::sin(hp) * sl * 0.5f, sz = hz + hs * 0.9f + std::cos(hp) * sl * 0.5f;
    k.box(0, sy, sz, sw2, hs * 0.5f, sl * 0.5f + 0.01f, snC, hp);
    float tipY = sy - std::sin(hp) * sl * 0.5f, tipZ = sz + std::cos(hp) * sl * 0.5f;
    k.box(0, tipY + hs * 0.15f, tipZ + 0.005f, sw2 * 0.6f, hs * 0.18f, 0.012f, BLACK, 0, false);  // nose
    if (q.noseUp > 0.5f && q.noseUp < 1.5f) k.box(0, tipY + hs * 0.1f, tipZ, sw2 * 1.05f, hs * 0.4f, hs * 0.3f, c1 * 0.85f);             // saiga's bulbous nose
    if (q.noseUp < -0.5f) k.seg(0, tipY, tipZ, tipY - hs * 1.0f, tipZ + hs * 0.25f, sw2 * 0.6f, sw2 * 0.6f, b.mp == MP_PRIMATE ? PINK : c1 * 0.85f);  // drooping nose or short trunk
    if (q.noseUp > 1.5f) for (int i = 0; i < 6; i++) k.box(std::cos(i * 1.05f) * sw2 * 0.9f, tipY + hs * 0.1f + std::sin(i * 1.05f) * sw2 * 0.9f, tipZ + 0.02f, 0.02f, 0.02f, 0.03f, PINK, 0, false);  // star nose
    // eyes
    float ey = hy + hs * 0.3f, ez = hz + hs * 0.55f;
    if (q.mark & (M_MASK | M_PANDA)) k.pair(hs * 0.55f, ey - hs * 0.05f, ez - hs * 0.05f, hs * 0.32f, hs * 0.28f, hs * 0.45f, BLACK, 0, false);
    if (q.mark & M_MASK && !(q.mark & M_PANDA)) k.box(0, hy - hs * 0.05f, hz + hs * 0.5f, hs * 0.75f, hs * 0.18f, hs * 0.52f, WHITE, 0, false);
    k.pair(hs * 0.86f, ey, ez, 0.02f, hs * 0.13f, hs * 0.13f, BLACK, 0, false);
    if (q.mark & M_FACESTRIPE) { k.box(0, hy + hs * 0.05f, hz + hs * 0.2f, hs * 0.25f, hs * 1.02f, hs * 1.02f, WHITE, 0, false); k.pair(hs * 0.55f, hy + hs * 0.05f, hz + hs * 0.2f, hs * 0.22f, hs * 1.03f, hs * 0.9f, BLACK, 0, false); }
    if (q.mark & M_TEAR) k.pair(hs * 0.7f, hy - hs * 0.3f, hz + hs * 0.9f, 0.012f, hs * 0.5f, hs * 0.08f, BLACK, 0, false);
    if (q.mark & M_BLAZE) k.box(0, hy + hs * 0.1f, hz + hs * 0.9f, hs * 0.25f, hs * 0.6f, hs * 0.12f, WHITE, 0, false);
    if (q.mark & M_THROAT) k.box(0, hy - hs * 0.75f, hz + hs * 0.1f, hs * 0.55f, hs * 0.3f, hs * 0.8f, mixc(c2, WHITE, 0.5f), 0, false);
    if (q.extra & X_BEARD) k.box(0, hy - hs * 1.2f, hz + hs * 0.5f, hs * 0.3f, hs * 0.5f, hs * 0.3f, mixc(c1, BLACK, 0.4f));
    if (q.extra & X_BUCKTEETH) k.box(0, tipY - hs * 0.55f, tipZ - 0.02f, sw2 * 0.4f, hs * 0.25f, 0.02f, v3{0.9f, 0.55f, 0.2f}, 0, false);
    if (q.extra & X_FANGS) k.pair(sw2 * 0.5f, sy - hs * (hasw(n, "muntjac") ? 0.6f : 0.9f), sz + sl * 0.2f, hasw(n, "muntjac") ? 0.012f : 0.025f, hs * (hasw(n, "muntjac") ? 0.3f : 0.6f), hasw(n, "muntjac") ? 0.012f : 0.025f, IVORY, 0, false);
    if (q.extra & X_LIONMANE) { v3 mc = mixc(c1, v3{0.35f, 0.18f, 0.06f}, 0.6f); k.box(0, hy - hs * 0.1f, hz - hs * 0.55f, hs * 1.55f, hs * 1.6f, hs * 0.6f, mc); k.box(0, hy - hs * 0.9f, hz - hs * 1.3f, hs * 1.2f, hs * 1.5f, hs * 0.9f, mc); }
    // ears
    float ex = hs * 0.6f, eyy = hy + hs, ez2 = hz - hs * 0.35f;
    v3 earC = (q.mark & M_PANDA) ? BLACK : c1 * 0.85f;
    switch (q.ears) {
    case E_POINT: k.pair(ex, eyy + hs * 0.3f * q.earS, ez2, hs * 0.22f, hs * 0.3f * q.earS, hs * 0.08f, earC); break;
    case E_TALL: k.segPair(ex, eyy - hs * 0.1f, ez2, eyy + hs * 0.9f * q.earS, ez2 - hs * 0.2f, hs * 0.2f, hs * 0.07f, earC); break;
    case E_ROUND: k.pair(ex, eyy + hs * 0.1f, ez2, hs * 0.3f * q.earS, hs * 0.28f * q.earS, hs * 0.1f, earC); break;
    case E_TUFT: k.pair(ex, eyy + hs * 0.3f, ez2, hs * 0.22f, hs * 0.35f, hs * 0.08f, earC); k.pair(ex, eyy + hs * 0.85f, ez2, 0.02f, hs * 0.25f, 0.02f, BLACK, 0, false); break;
    case E_SIDE: k.pair(hs * 1.0f, hy + hs * 0.3f, ez2, hs * 0.35f, hs * 0.14f, hs * 0.1f, earC); break;
    case E_LONG: k.segPair(ex * 0.9f, eyy - hs * 0.1f, ez2, eyy + hs * 1.0f * q.earS, ez2 - hs * 0.45f, hs * 0.26f, hs * 0.08f, earC); k.segPair(ex * 0.9f, eyy + hs * 0.8f * q.earS, ez2 - hs * 0.35f, eyy + hs * 1.02f * q.earS, ez2 - hs * 0.46f, hs * 0.27f, hs * 0.09f, BLACK); break;  // long upright ears, dark tips
    case E_FLAP: k.pair(hs * 1.2f, hy - hs * 0.2f, hz - hs * 0.5f, hs * 0.1f, hs * 1.3f, hs * 1.1f, c1 * 1.1f); break;
    default: break;
    }
    // horns and antlers
    v3 ant{0.78f, 0.7f, 0.56f};
    switch (q.horns) {
    case H_ANTLER: case H_CARIBOU: {
        float ah = hs * (q.horns == H_CARIBOU ? 3.0f : 2.6f);
        for (int s = -1; s <= 1; s += 2) {
            float x0 = s * hs * 0.4f;
            k.seg(x0, eyy, hz - hs * 0.2f, eyy + ah, hz - hs * 1.0f, 0.03f, 0.03f, ant, false);                                  // beam, up and back
            k.box(x0 + s * hs * 0.5f, eyy + ah * 0.75f, hz - hs * 0.8f, hs * 0.5f, 0.025f, 0.025f, ant, 0, false);                // spread
            k.seg(x0 + s * hs * 0.9f, eyy + ah * 0.75f, hz - hs * 0.8f, eyy + ah * 1.15f, hz - hs * 0.6f, 0.025f, 0.025f, ant, false);
            k.seg(x0, eyy + ah * 0.35f, hz - hs * 0.45f, eyy + ah * 0.6f, hz + hs * 0.3f, 0.025f, 0.025f, ant, false);             // brow tine
            k.seg(x0, eyy + ah * 0.7f, hz - hs * 0.8f, eyy + ah * 0.95f, hz - hs * 0.2f, 0.025f, 0.025f, ant, false);
            if (q.horns == H_CARIBOU) k.box(x0 * 0.3f, eyy + hs * 0.6f, hz + hs * 0.9f, 0.02f, hs * 0.4f, hs * 0.3f, ant, 0, false);  // shovel
        }
        break;
    }
    case H_PALM:
        for (int s = -1; s <= 1; s += 2) {
            k.box(s * hs * 0.9f, eyy + hs * 0.2f, hz - hs * 0.4f, hs * 0.5f, 0.04f, 0.04f, ant, 0, false);
            k.box(s * hs * 2.0f, eyy + hs * 0.7f, hz - hs * 0.5f, hs * 0.8f, hs * 0.55f, 0.03f, ant, 0, false);          // the broad palm
            for (int t = 0; t < 4; t++) k.box(s * hs * (1.4f + t * 0.4f), eyy + hs * 1.35f, hz - hs * 0.5f, 0.03f, hs * 0.2f, 0.03f, ant, 0, false);
        }
        break;
    case H_SPIKE: k.segPair(hs * 0.35f, eyy, hz - hs * 0.2f, eyy + hs * 0.9f, hz - hs * 0.6f, 0.025f, 0.025f, ant, false); break;
    case H_COW: for (int s = -1; s <= 1; s += 2) { k.box(s * hs * 1.15f, eyy - hs * 0.1f, hz - hs * 0.2f, hs * 0.45f, 0.05f, 0.05f, IVORY, 0, false); k.box(s * hs * 1.55f, eyy + hs * 0.25f, hz - hs * 0.2f, 0.05f, hs * 0.35f, 0.05f, IVORY, 0, false); } break;
    case H_BISON: for (int s = -1; s <= 1; s += 2) { k.box(s * hs * 1.0f, eyy - hs * 0.1f, hz - hs * 0.1f, hs * 0.3f, 0.05f, 0.05f, HORN, 0, false); k.box(s * hs * 1.25f, eyy + hs * 0.15f, hz - hs * 0.1f, 0.05f, hs * 0.2f, 0.05f, HORN, 0, false); } break;
    case H_BOSS: k.box(0, eyy + hs * 0.05f, hz - hs * 0.1f, hs * 0.9f, hs * 0.15f, hs * 0.4f, IVORY, 0, false); k.pair(hs * 0.95f, hy - hs * 0.3f, hz - hs * 0.1f, hs * 0.12f, hs * 0.6f, hs * 0.2f, IVORY, 0, false); k.pair(hs * 1.0f, hy - hs * 0.8f, hz + hs * 0.25f, hs * 0.1f, 0.04f, hs * 0.25f, IVORY, 0, false); break;
    case H_CURL: for (int s = -1; s <= 1; s += 2) { k.box(s * hs * 0.9f, hy + hs * 0.5f, hz - hs * 0.5f, hs * 0.3f, hs * 0.5f, hs * 0.55f, mixc(IVORY, HORN, 0.4f)); k.box(s * hs * 0.95f, hy - hs * 0.25f, hz - hs * 0.1f, hs * 0.25f, hs * 0.35f, hs * 0.35f, mixc(IVORY, HORN, 0.4f)); } break;
    case H_GOAT: k.segPair(hs * 0.35f, eyy, hz - hs * 0.2f, eyy + hs * 1.4f, hz - hs * 1.2f, std::max(0.035f, hs * 0.14f), std::max(0.035f, hs * 0.14f), BLACK, false); break;
    case H_BACK: k.segPair(hs * 0.35f, eyy, hz - hs * 0.1f, eyy + hs * 1.6f, hz - hs * 0.6f, 0.03f, 0.03f, v3{0.85f, 0.78f, 0.55f}, false); break;
    case H_LONG: k.segPair(hs * 0.35f, eyy, hz - hs * 0.1f, eyy + hs * 2.5f, hz - hs * 2.0f, 0.03f, 0.03f, BLACK, false); break;
    case H_PRONG: k.segPair(hs * 0.4f, eyy, hz - hs * 0.1f, eyy + hs * 1.3f, hz - hs * 0.3f, 0.035f, 0.035f, BLACK, false); k.segPair(hs * 0.4f, eyy + hs * 0.6f, hz - hs * 0.2f, eyy + hs * 0.8f, hz + hs * 0.2f, 0.03f, 0.03f, BLACK, false); break;
    case H_OSSICONE: k.pair(hs * 0.4f, eyy + hs * 0.6f, hz - hs * 0.4f, 0.04f, hs * 0.6f, 0.04f, c1, 0, false); k.pair(hs * 0.4f, eyy + hs * 1.2f, hz - hs * 0.4f, 0.06f, 0.05f, 0.06f, BLACK, 0, false); break;
    case H_WILDEBEEST: for (int s = -1; s <= 1; s += 2) { k.box(s * hs * 1.2f, eyy - hs * 0.1f, hz - hs * 0.2f, hs * 0.6f, 0.05f, 0.05f, HORN, 0, false); k.box(s * hs * 1.75f, eyy + hs * 0.35f, hz - hs * 0.2f, 0.05f, hs * 0.5f, 0.05f, HORN, 0, false); k.box(s * hs * 1.6f, eyy + hs * 0.85f, hz - hs * 0.2f, hs * 0.18f, 0.045f, 0.045f, HORN, 0, false); } k.box(0, sy - hs * 0.8f, sz - sl * 0.2f, sw2 * 0.6f, hs * 0.6f, sl * 0.25f, BLACK); break;  // wide cow horns hooking up and in; the hanging black beard
    case H_SWEEP: {  // water buffalo: huge flat ridged horns sweeping out sideways and back in a wide crescent
        v3 hc = mixc(HORN, WHITE, 0.3f);
        float t0 = std::max(0.05f, hs * 0.28f);
        for (int s = -1; s <= 1; s += 2) {
            v3 p0{s * hs * 0.5f, eyy + hs * 0.1f, hz - hs * 0.2f}, p1{s * hs * 1.9f, eyy + hs * 0.25f, hz - hs * 0.35f}, p2{s * hs * 3.0f, eyy + hs * 0.55f, hz - hs * 1.2f}, p3{s * hs * 2.9f, eyy + hs * 0.9f, hz - hs * 2.3f}, p4{s * hs * 2.2f, eyy + hs * 1.1f, hz - hs * 2.9f};
            k.bar3(p0, p1, t0, t0 * 0.8f, hc); k.bar3(p1, p2, t0 * 0.9f, t0 * 0.7f, hc); k.bar3(p2, p3, t0 * 0.75f, t0 * 0.6f, hc); k.bar3(p3, p4, t0 * 0.5f, t0 * 0.45f, hc);
        }
        break;
    }
    case H_RHINO: k.seg(0, tipY + hs * 0.4f, tipZ - hs * 0.3f, tipY + hs * 3.0f, tipZ + hs * 0.5f, hs * 0.28f, hs * 0.28f, IVORY, false); k.seg(0, tipY + hs * 0.6f, tipZ - hs * 1.1f, tipY + hs * 1.4f, tipZ - hs * 1.0f, hs * 0.14f, hs * 0.14f, IVORY, false); break;
    default: break;
    }
    // trunk and tusks
    if (q.extra & X_TRUNK) {
        float tr = hs * 0.28f;
        k.chain(0, {{hy - hs * 0.2f, hz + hs * 0.9f}, {hy - hs * 1.3f, hz + hs * 1.3f}, {std::max(0.15f, hy - hs * 2.6f), hz + hs * 1.25f}, {std::max(0.1f, hy - hs * 3.2f), hz + hs * 1.5f}}, tr, tr * 0.7f, c1 * 0.92f);
        const bool mam = hasw(n, "mammoth");
        if (mam) for (int s = -1; s <= 1; s += 2) k.chain(s * hs * 0.45f, {{hy - hs * 0.6f, hz + hs * 0.9f}, {hy - hs * 1.6f, hz + hs * 2.0f}, {hy - hs * 1.2f, hz + hs * 3.0f}, {hy - hs * 0.2f, hz + hs * 3.3f}}, 0.07f, 0.045f, IVORY);
        else k.segPair(hs * 0.45f, hy - hs * 0.6f, hz + hs * 0.9f, hy - hs * 1.5f, hz + hs * 2.0f, 0.06f, 0.06f, IVORY, false);
    }
    if (q.extra & X_BOARTUSK) k.segPair(sw2 * 0.9f, tipY - hs * 0.2f, tipZ - hs * 0.3f, tipY + hs * 0.5f, tipZ - hs * 0.1f, 0.025f, 0.025f, IVORY, false);
    // legs, with knees or paws; claws or digging paws on some
    v3 legC = (q.mark & (M_DARKLEGS | M_PANDA)) ? ((q.mark & M_PANDA) ? BLACK : mixc(c1, BLACK, 0.7f)) : c1 * 0.85f;
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? 1.f : -1.f, front = (i & 2) ? 1.f : -1.f, swing = ((i == 0 || i == 3) ? sw : -sw) * 0.45f;
        float x = sx * (Wd * 0.5f - lw * 0.9f), z = front * bl * 0.75f, top = legH + bodyH * 0.35f + (front > 0 ? sh : 0);
        float fz = z + std::sin(swing) * legH * 0.6f;
        if (q.extra & X_DIGPAWS && front > 0) {  // a mole's spade hands, turned out
            k.box(sx * (Wd * 0.62f), legH * 0.8f, z + bl * 0.2f, Wd * 0.22f, Wd * 0.08f, Wd * 0.22f, PINK);
            continue;
        }
        k.seg(x, top, z, 0.04f, fz, lw, lw, legC);
        if (q.leg > 0.4f && b.hgt > 0.8f) k.seg(x, legH * 0.55f, z, top, z, lw * 1.35f, lw * 1.35f, (q.mark & M_ZEBRA) ? c1 : legC);  // thigh
        if (q.mark & M_ZEBRA) for (int t = 1; t < 4; t++) k.box(x, top * t / 4.0f, z, lw * 1.05f, 0.025f, lw * 1.05f, BLACK, 0, false);
        v3 footC = q.legW > 1.2f ? (hasw(n, "elephant") || hasw(n, "mammoth") || hasw(n, "rhino") ? mixc(c1, IVORY, 0.3f) : legC * 0.7f) : (q.leg > 0.45f && b.hgt > 0.8f && !hasw(n, "wolf") && !hasw(n, "fox") && !hasw(n, "cheetah") && !hasw(n, "hyena") && !hasw(n, "stalker")) ? mixc(c1, BLACK, 0.75f) : legC * 0.8f;
        k.box(x, 0.04f, fz + lw * 0.3f, lw * 1.15f, 0.04f, lw * 1.4f, footC);
        if (q.extra & X_CLAWS && front > 0) for (int c = -1; c <= 1; c++) k.seg(x + c * lw * 0.6f, 0.06f, fz + lw * 1.2f, 0.01f, fz + lw * 2.6f, 0.012f, 0.012f, IVORY, false);
    }
    // tails
    float tl = L * q.tailL, ty = midY + bodyH * 0.25f, tz = -bl * 1.0f;
    v3 tc = c1 * 0.9f;
    switch (q.tail) {
    case T_THIN: if (hasw(n, "weasel")) { k.chain(0, {{ty, tz}, {ty - bodyH * 0.1f, tz - tl * 0.6f}}, std::min(0.025f, Wd * 0.2f), std::min(0.02f, Wd * 0.18f), tc); k.box(0, ty - bodyH * 0.12f, tz - tl * 0.7f, Wd * 0.2f, Wd * 0.2f, tl * 0.12f, BLACK, 0, false); break; }  // the stoat's black-tipped tail
        k.chain(0, {{ty, tz}, {ty - tl * 0.5f, tz - tl * 0.3f}, {ty - tl * 0.8f, tz - tl * 0.45f}}, 0.025f, 0.015f, tc); break;
    case T_BUSHY: k.chain(0, {{ty, tz}, {ty - tl * 0.35f, tz - tl * 0.55f}, {ty - tl * 0.55f, tz - tl * 0.95f}}, Wd * 0.14f, Wd * 0.2f, tc);
        if (hasw(n, "fox")) k.box(0, ty - tl * 0.55f, tz - tl * 0.95f, Wd * 0.17f, Wd * 0.17f, tl * 0.08f, WHITE, 0, false);
        break;
    case T_TUFT: { float d = std::min(tl * 0.9f, ty - 0.12f); k.chain(0, {{ty, tz}, {ty - d * 0.6f, tz - tl * 0.15f}, {ty - d, tz - tl * 0.2f}}, std::max(0.025f, Wd * 0.05f), 0.02f, tc); k.box(0, ty - d - tl * 0.05f, tz - tl * 0.2f, std::max(0.04f, Wd * 0.08f), tl * 0.1f, std::max(0.04f, Wd * 0.08f), mixc(c1, BLACK, 0.6f)); break; }
    case T_HORSE: k.chain(0, {{ty + bodyH * 0.1f, tz + 0.02f}, {ty - tl * 0.25f, tz - tl * 0.25f}, {ty - tl * 0.85f, tz - tl * 0.3f}}, Wd * 0.12f, Wd * 0.08f, (q.mark & M_ZEBRA) ? BLACK : mixc(c1, BLACK, 0.45f)); break;
    case T_STUB: k.box(0, ty + bodyH * 0.05f, tz - 0.03f, Wd * 0.1f, bodyH * 0.12f, 0.05f, (q.mark & M_RUMP) ? WHITE : tc); break;
    case T_PADDLE: k.box(0, legH + 0.03f, tz - tl * 0.5f, Wd * 0.3f, 0.03f, tl * 0.5f, mixc(c1, BLACK, 0.6f), 0, false); break;
    case T_FLATV: k.chain(0, {{ty - bodyH * 0.2f, tz}, {std::max(0.05f, Wd * 0.25f), tz - tl * 0.5f}, {0.04f, tz - tl}}, std::max(0.012f, Wd * 0.06f), std::max(0.03f, Wd * 0.2f), mixc(c1, BLACK, 0.65f)); break;  // (flattened side to side, scaly black)
    case T_RING: if (hasw(n, "lemur")) {  // held up high in a question mark, black and white rings
            v3 pts[9]; for (int i = 0; i < 9; i++) { float t = i / 8.0f, a = t * 3.4f; pts[i] = v3{0, ty + tl * (0.55f * std::sin(std::min(a, 1.57f)) + (a > 1.57f ? 0.25f * std::sin(a - 1.57f) : 0)), tz - tl * (a < 1.57f ? 0.45f * (1 - std::cos(a)) : 0.45f + 0.25f * (1 - std::cos(a - 1.57f)) * -1.0f + 0.25f * std::sin(a - 1.57f) * 0)}; }
            for (int i = 0; i < 8; i++) k.bar3(pts[i], pts[i + 1], Wd * 0.17f, Wd * 0.17f, (i & 1) ? BLACK : WHITE, true);
            break;
        }
        { int nr = 6; for (int i = 0; i < nr; i++) { float t0 = i / (float)nr, t1 = (i + 1) / (float)nr; k.seg(0, ty - tl * 0.3f * t0, tz - tl * t0, ty - tl * 0.3f * t1, tz - tl * t1, Wd * 0.17f, Wd * 0.17f, (i & 1) ? mixc(c1, BLACK, 0.7f) : mixc(c1, WHITE, 0.3f)); } break; }
    case T_CURLUP: k.chain(0, {{ty, tz}, {ty + tl * 0.45f, tz - tl * 0.3f}, {ty + tl * 0.8f, tz - tl * 0.1f}}, Wd * 0.3f, Wd * 0.28f, (q.mark & M_SKUNK) ? WHITE : tc); break;
    case T_HEAVY: k.chain(0, {{ty, tz + 0.03f}, {legH * 0.5f, tz - tl * 0.5f}, {0.05f, tz - tl}}, Wd * 0.25f, Wd * 0.08f, tc); break;
    case T_LONGCAT: { float d = std::min(tl * 0.55f, ty - 0.12f); k.chain(0, {{ty, tz}, {ty - d * 0.7f, tz - tl * 0.3f}, {ty - d, tz - tl * 0.65f}, {ty - d * 0.75f, tz - tl * 0.95f}}, std::max(0.035f, Wd * 0.12f), std::max(0.03f, Wd * 0.1f), (q.mark & M_STRIPES) ? mixc(c1, BLACK, 0.3f) : tc); break; }
    default: break;
    }
    // species details the generic parts leave out
    if (hasw(n, "white-tailed")) { k.box(0, ty + tl * 0.25f, tz - 0.02f, Wd * 0.17f, std::max(0.06f, bodyH * 0.35f), 0.04f, WHITE, 0.3f); k.box(0, ty + tl * 0.25f, tz - 0.065f, Wd * 0.12f, std::max(0.05f, bodyH * 0.3f), 0.01f, c1 * 0.8f, 0.3f, false); }  // the raised white flag
    if (hasw(n, "mule")) { k.chain(0, {{ty, tz}, {ty - bodyH * 0.4f, tz - 0.04f}}, 0.03f, 0.03f, WHITE); k.box(0, ty - bodyH * 0.45f, tz - 0.04f, 0.035f, bodyH * 0.1f, 0.035f, BLACK, 0, false); }  // the black-tipped rope tail
    if (hasw(n, "roe")) { k.box(0, tipY - hs * 0.35f, tipZ - hs * 0.2f, sw2 * 0.9f, hs * 0.12f, hs * 0.3f, WHITE, 0, false); k.box(0, tipY + hs * 0.05f, tipZ + 0.008f, sw2 * 0.9f, hs * 0.3f, 0.012f, BLACK, 0, false); }  // white chin, big black nose
    if (hasw(n, "deer") && !hasw(n, "roe") && !hasw(n, "white") && !hasw(n, "mule") && !hasw(n, "red")) for (int i = 0; i < 16; i++) {  // the dappled (fallow, chital) deer: white spots in rows
        float z = bl * (0.8f - (i / 2) * 0.22f), y = topF - bodyH * (0.25f + 0.2f * (i & 1)) - sh * 0.3f;
        k.pair(Wd * 0.505f, y, z, 0.01f, bodyH * 0.07f, bodyH * 0.07f, WHITE, 0, false);
    }
    if (hasw(n, "donkey")) {  // a dark stripe down the back and across the shoulders, a pale muzzle and eye rings, a short upright mane
        v3 dk = mixc(c1, BLACK, 0.55f);
        k.box(0, topF + 0.006f, 0, Wd * 0.08f, 0.012f, bl * 1.0f, dk, 0, false);
        k.box(0, topF - bodyH * 0.25f, bl * 0.75f, Wd * 0.52f, bodyH * 0.25f, Wd * 0.06f, dk, 0, false);
        k.box(0, sy, sz + 0.004f, sw2 * 1.02f, hs * 0.52f, sl * 0.3f, WHITE, 0, false);
        k.pair(hs * 0.87f, ey, ez, 0.01f, hs * 0.25f, hs * 0.25f, WHITE, 0, false);
        k.pair(hs * 0.88f, ey, ez, 0.01f, hs * 0.13f, hs * 0.13f, BLACK, 0, false);
        k.box(0, ty - bodyH * 0.55f, tz - L * 0.07f, Wd * 0.07f, bodyH * 0.2f, Wd * 0.07f, dk, 0, false);
    }
    if (hasw(n, "muntjac")) { k.pair(hs * 0.3f, hy + hs * 0.4f, hz + hs * 0.95f, hs * 0.1f, hs * 0.55f, 0.01f, mixc(c1, BLACK, 0.6f), 0.5f, false); k.box(0, ty + bodyH * 0.1f, tz - 0.03f, Wd * 0.12f, bodyH * 0.25f, 0.03f, WHITE, 0.4f, false); }  // the dark V lines down the face, the white flag tail
    if (hasw(n, "hippo")) {  // a vast square muzzle, nostrils, eyes and ears raised on top of the head, a pink-flushed face
        float mw = hs * 1.45f, mh = hs * 0.95f, ml = hs * 1.1f, mz = hz + hs * 0.9f + ml, my = hy - hs * 0.25f;
        k.box(0, my, mz, mw, mh, ml, mixc(c1, c2, 0.35f));
        k.box(0, my - mh * 0.55f, mz + ml * 0.1f, mw * 0.95f, mh * 0.08f, ml * 0.95f, mixc(c2, BLACK, 0.4f), 0, false);   // the mouth line
        k.pair(mw * 0.45f, my + mh + 0.01f, mz + ml * 0.7f, mw * 0.16f, 0.03f, ml * 0.12f, mixc(c1, BLACK, 0.5f), 0, false);  // nostrils on top
        k.pair(hs * 0.65f, hy + hs * 1.05f, hz + hs * 0.25f, hs * 0.25f, hs * 0.18f, hs * 0.25f, c1);                        // the eye bumps
        k.pair(hs * 0.72f, hy + hs * 1.12f, hz + hs * 0.52f, hs * 0.12f, hs * 0.08f, 0.012f, BLACK, 0, false);
        k.pair(hs * 0.6f, hy + hs * 1.25f, hz - hs * 0.5f, hs * 0.15f, hs * 0.18f, hs * 0.08f, c1 * 0.9f);
        k.pair(mw * 0.6f, my - mh * 0.9f, mz + ml * 0.6f, 0.03f, mh * 0.3f, 0.03f, IVORY, 0, false);                         // the lower tusks
    }
    if (hasw(n, "wild dog")) {  // a ragged coat of tan, black and white patches, a white-tipped tail
        for (int i = 0; i < 14; i++) {
            float u = ((i * 37) % 17) / 17.0f, v = ((i * 53) % 13) / 13.0f, sd = (i & 1) ? 1.f : -1.f;
            v3 pc = i % 3 == 0 ? BLACK : i % 3 == 1 ? mixc(c2, WHITE, 0.4f) : v3{0.75f, 0.55f, 0.25f};
            k.box(sd * Wd * 0.505f, legH + bodyH * (0.2f + 0.65f * v) + sh * 0.5f, bl * (0.9f - 1.8f * u), 0.01f, bodyH * 0.24f, bl * 0.22f, pc, 0, false);
        }
        k.box(0, ty - tl * 0.55f, tz - tl * 0.95f, Wd * 0.13f, Wd * 0.13f, tl * 0.12f, WHITE, 0, false);
        k.box(0, hy - hs * 0.2f, hz + hs * 0.5f, hs * 0.87f, hs * 0.6f, hs * 0.5f, BLACK, 0, false);  // the dark face
    }
    if (hasw(n, "muntjac")) for (int s2 = -1; s2 <= 1; s2 += 2) { k.seg(s2 * hs * 0.35f, eyy - hs * 0.1f, hz + hs * 0.3f, eyy + hs * 0.6f, hz - hs * 0.1f, 0.03f, 0.03f, c1 * 0.8f, false); k.seg(s2 * hs * 0.35f, eyy + hs * 0.6f, hz - hs * 0.1f, eyy + hs * 1.1f, hz - hs * 0.5f, 0.022f, 0.022f, ant, false); k.seg(s2 * hs * 0.35f, eyy + hs * 1.1f, hz - hs * 0.5f, eyy + hs * 1.2f, hz - hs * 0.2f, 0.018f, 0.018f, ant, false); }  // short hooked antlers on long furry pedicles
    if (hasw(n, "saiga")) { k.box(0, tipY + hs * 0.1f, tipZ - hs * 0.2f, sw2 * 1.25f, hs * 0.65f, hs * 0.55f, c1 * 0.92f); k.seg(0, tipY + hs * 0.2f, tipZ + hs * 0.1f, tipY - hs * 0.8f, tipZ + hs * 0.45f, sw2 * 1.0f, sw2 * 0.85f, c1 * 0.9f); for (int s2 = -1; s2 <= 1; s2 += 2) for (int r2 = 0; r2 < 5; r2++) k.box(s2 * hs * 0.35f, eyy + hs * (0.2f + r2 * 0.35f), hz - hs * (0.1f + r2 * 0.05f), 0.032f, hs * 0.16f, 0.032f, r2 & 1 ? v3{0.9f, 0.82f, 0.6f} : v3{0.8f, 0.7f, 0.5f}, 0, false); }  // the swollen trunk-nose, tall ringed amber horns
    if (hasw(n, "armadillo")) { k.box(0, midY + bodyH * 0.15f, 0, Wd * 0.62f, bodyH * 0.62f, bl * 1.05f, mixc(c1, WHITE, 0.15f)); for (int i = -4; i <= 4; i++) k.box(0, midY + bodyH * 0.2f, i * bl * 0.2f, Wd * 0.63f, bodyH * 0.63f, bl * 0.03f, mixc(c1, BLACK, 0.4f), 0, false); for (int i = 0; i < 5; i++) k.box(0, ty - tl * 0.12f * i, tz - tl * 0.18f * i, Wd * 0.1f * (1 - i * 0.15f), Wd * 0.1f * (1 - i * 0.15f), 0.01f, mixc(c1, BLACK, 0.4f), 0, false); }  // the armoured shell in bands, ringed tail
    if (hasw(n, "stalker")) {  // an eyeless hunter: a ridge of bone spikes down the back, glowing pits for eyes, a wide fanged jaw
        for (int i = 0; i < 7; i++) k.seg(0, topF - sh * 0.3f, bl * (0.8f - i * 0.28f), topF - sh * 0.3f + bodyH * (0.5f - i * 0.04f), bl * (0.65f - i * 0.28f), 0.02f, 0.02f, IVORY, false);
        k.pair(hs * 0.86f, hy + hs * 0.3f, hz + hs * 0.4f, 0.01f, hs * 0.15f, hs * 0.25f, v3{0.6f, 1.0f, 0.7f}, 0, false);
        k.box(0, sy - hs * 0.6f, sz, sw2 * 0.9f, hs * 0.18f, sl * 0.5f, c1 * 0.8f, 0.4f);
        for (int t = 0; t < 4; t++) k.pair(sw2 * 0.7f, sy - hs * 0.3f, sz + sl * (0.4f - t * 0.25f), 0.012f, hs * 0.25f, 0.012f, IVORY, 0, false);
    }
    if (hasw(n, "rat") && !hasw(n, "musk") && !hasw(n, "mole")) { k.chain(0, {{ty - bodyH * 0.2f, tz}, {0.03f, tz - tl * 0.4f}, {0.02f, tz - tl}}, 0.025f, 0.012f, PINK); }  // the bare pink tail
    if (hasw(n, "beaver")) { k.box(0, sy - hs * 0.45f, tipZ - 0.01f, sw2 * 0.45f, hs * 0.3f, 0.02f, v3{0.95f, 0.55f, 0.15f}, 0, false); k.box(0, legH + 0.04f, tz - L * q.tailL * 0.5f, Wd * 0.38f, 0.035f, L * q.tailL * 0.5f, mixc(c1, BLACK, 0.7f), 0.25f, false); }  // orange teeth, a big scaly paddle
    if (hasw(n, "aardvark")) { k.seg(0, sy, sz, tipY - hs * 0.4f, tipZ + hs * 0.2f, sw2 * 0.7f, sw2 * 0.6f, PINK * 0.85f); k.box(0, ty - bodyH * 0.2f, tz - 0.1f, Wd * 0.2f, bodyH * 0.3f, 0.12f, c1 * 0.9f); }  // the tube snout to the ground, a thick tail root
    if (hasw(n, "wolverine")) { k.box(0, hy + hs * 0.6f, hz - hs * 0.2f, hs * 0.86f, hs * 0.2f, hs * 0.5f, mixc(c1, WHITE, 0.55f), 0, false); k.pair(Wd * 0.51f, midY + bodyH * 0.15f, -bl * 0.1f, 0.01f, bodyH * 0.18f, bl * 0.85f, v3{0.75f, 0.6f, 0.4f}, 0, false); }  // pale brow, the broad tan side band
    if (hasw(n, "lynx")) { k.pair(hs * 0.7f, hy - hs * 0.6f, hz + hs * 0.2f, hs * 0.35f, hs * 0.6f, hs * 0.5f, mixc(c1, WHITE, 0.4f)); k.box(0, ty + bodyH * 0.05f, tz - 0.06f, Wd * 0.1f, bodyH * 0.1f, 0.03f, BLACK, 0, false); }  // the facial ruff, the black bob tip
    if (hasw(n, "saber")) { k.pair(sw2 * 0.45f, sy - hs * 1.3f, sz + sl * 0.2f, std::max(0.035f, hs * 0.14f), hs * 1.1f, std::max(0.035f, hs * 0.18f), IVORY, -0.15f); k.box(0, sy - hs * 0.7f, sz - sl * 0.2f, sw2 * 0.8f, hs * 0.2f, sl * 0.45f, c1 * 0.85f, 0.5f); }  // the long sabres, the jaw dropped wide
}
}  // namespace


// ---------------- birds ----------------
namespace {
// tall birds: ostrich (and emu), flamingo, heron, stork: long legs that bend back at the ankle, a long neck, a beak to match
void buildTallBird(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt, sw = std::sin(m.anim) * 0.5f;
    v3 c1 = b.c1, c2 = b.c2;
    const bool emu = has("emu"), cass = has("cassowar"), crane = has("crane"), pelican = has("pelican");
    const bool ostrich = has("ostrich") || emu || cass, flamingo = has("flamingo"), stork = has("stork"), heron = !ostrich && !flamingo && !stork;
    float legH = H * (ostrich ? 0.48f : flamingo ? 0.55f : 0.45f), bodyH = H * (ostrich ? 0.2f : 0.13f), bodyW = std::max(0.07f, H * (ostrich ? 0.16f : 0.09f)), bodyL = L * (ostrich ? 0.32f : 0.3f);
    if (pelican) { legH = H * 0.22f; bodyH = H * 0.3f; bodyW = std::max(0.09f, H * 0.17f); bodyL = L * 0.34f; }  // (squat and heavy on short legs)
    float by = legH + bodyH * 0.5f;
    v3 legC = ostrich ? v3{0.78f, 0.62f, 0.58f} : flamingo ? mixc(c1, WHITE, 0.1f) : stork ? v3{0.85f, 0.2f, 0.15f} : v3{0.55f, 0.5f, 0.3f};
    v3 beakC = ostrich ? v3{0.8f, 0.65f, 0.55f} : flamingo ? mixc(c1, WHITE, 0.5f) : stork ? v3{0.85f, 0.2f, 0.15f} : v3{0.9f, 0.75f, 0.2f};
    // body, tipped tail-down a little
    k.box(0, by, 0, bodyW, bodyH * 0.5f, bodyL, c1, -0.15f);
    if (stork) k.pair(bodyW * 1.02f, by + bodyH * 0.05f, -bodyL * 0.35f, 0.02f, bodyH * 0.42f, bodyL * 0.6f, BLACK, -0.15f, false);  // black flight feathers
    else if (heron) k.pair(bodyW * 1.02f, by + bodyH * 0.05f, -bodyL * 0.1f, 0.02f, bodyH * 0.42f, bodyL * 0.8f, mixc(c1, BLACK, 0.35f), -0.15f, false);
    else if (flamingo) k.pair(bodyW * 1.02f, by + bodyH * 0.1f, -bodyL * 0.4f, 0.02f, bodyH * 0.3f, bodyL * 0.45f, BLACK, -0.15f, false);
    if (emu || cass) {  // shaggy hair-like plumage hanging off the back, no white plumes
        k.box(0, by + bodyH * 0.1f, -bodyL * 0.1f, bodyW * 1.08f, bodyH * 0.55f, bodyL * 0.95f, c1 * 0.85f, -0.25f);
        k.box(0, by - bodyH * 0.25f, -bodyL * 0.7f, bodyW * 0.9f, bodyH * 0.45f, bodyL * 0.3f, c1 * 0.75f, -0.6f);
    } else if (ostrich) {  // white wing plumes and a white tail bustle
        k.pair(bodyW * 1.02f, by, -bodyL * 0.25f, 0.03f, bodyH * 0.35f, bodyL * 0.5f, WHITE, -0.2f, false);
        k.box(0, by + bodyH * 0.35f, -bodyL * 1.05f, bodyW * 0.6f, bodyH * 0.35f, bodyL * 0.2f, WHITE, 0.5f);
    } else k.box(0, by - bodyH * 0.05f, -bodyL * 1.1f, bodyW * 0.5f, 0.02f, bodyL * 0.2f, stork || flamingo ? BLACK : c1 * 0.8f, -0.2f, false);
    // legs: the thigh hidden in the body, the shank down to the backward ankle, the tarsus to the foot
    float lw = std::max(0.02f, H * (ostrich ? 0.03f : 0.014f));
    for (int s = -1; s <= 1; s += 2) {
        float x = s * bodyW * 0.45f, swing = s * sw * 0.25f;
        if (flamingo && s > 0) {  // standing on one leg: the other folded up under the body
            k.seg(x, by - bodyH * 0.3f, 0, legH * 0.75f, -bodyL * 0.5f, lw, lw, legC, false);
            k.seg(x, legH * 0.75f, -bodyL * 0.5f, legH * 0.95f, bodyL * 0.3f, lw, lw, legC, false);
            continue;
        }
        float az = -bodyL * 0.15f + swing * legH * 0.3f, ay = legH * 0.5f;
        if (ostrich) k.seg(x, by - bodyH * 0.2f, bodyL * 0.05f, ay + legH * 0.1f, az, lw * 2.2f, lw * 2.2f, mixc(legC, c1, 0.3f));  // the bare thick thigh
        else k.seg(x, by - bodyH * 0.3f, 0, ay, az, lw, lw, legC, false);
        k.seg(x, ay, az, 0.02f, az + legH * 0.12f + swing * legH * 0.3f, lw, lw, legC, false);
        k.box(x, 0.015f, az + legH * 0.12f + swing * legH * 0.3f + lw * 2, lw * 1.6f, 0.015f, std::max(0.04f, L * 0.07f), legC, 0, false);
    }
    // neck and head
    float nz = bodyL * 0.85f, ny = by + bodyH * 0.2f, hs = std::max(0.04f, H * (ostrich ? 0.05f : pelican ? 0.075f : 0.04f)), hy, hz;
    float nw = std::max(0.025f, H * (ostrich ? 0.035f : 0.028f));
    v3 neckC = cass ? c2 : emu ? mixc(c1, v3{0.3f, 0.35f, 0.5f}, 0.4f) : ostrich ? v3{0.8f, 0.68f, 0.62f} : crane ? BLACK : heron && !pelican ? mixc(c1, WHITE, 0.6f) : c1;
    if (ostrich) { hy = H * 0.95f; hz = nz + L * 0.12f; k.chain(0, {{ny, nz}, {hy - hs, hz - hs * 0.5f}}, nw * 1.3f, nw, neckC); }
    else if (stork) { hy = H * 0.9f; hz = nz + L * 0.15f; k.chain(0, {{ny, nz}, {(ny + hy) * 0.5f, nz + L * 0.1f}, {hy - hs * 0.5f, hz - hs * 0.3f}}, nw * 1.3f, nw, neckC); }
    else if (flamingo) { hy = H * 0.92f; hz = nz + L * 0.2f; k.chain(0, {{ny, nz}, {ny + (hy - ny) * 0.4f, nz + L * 0.3f}, {ny + (hy - ny) * 0.75f, nz - L * 0.02f}, {hy - hs * 0.5f, hz - hs}}, nw, nw * 0.9f, neckC); }
    else { hy = by + bodyH * 0.6f + H * 0.2f; hz = nz + L * 0.2f; k.chain(0, {{ny, nz}, {ny + H * 0.12f, nz - L * 0.02f}, {hy - hs * 0.3f, hz - hs * 0.8f}}, nw * 1.2f, nw, neckC); }  // a heron's tucked S
    k.box(0, hy, hz, hs * 0.85f, hs, hs * 1.15f, ostrich ? neckC : c1);
    k.pair(hs * 0.86f, hy + hs * 0.25f, hz + hs * 0.4f, 0.01f, hs * 0.22f, hs * 0.22f, BLACK, 0, false);
    if (ostrich) k.box(0, hy - hs * 0.2f, hz + hs * 1.6f, hs * 0.55f, hs * 0.2f, hs * 0.6f, beakC, 0, false);
    else if (flamingo) { k.box(0, hy - hs * 0.1f, hz + hs * 1.6f, hs * 0.35f, hs * 0.35f, hs * 0.6f, beakC, 0, false); k.seg(0, hy - hs * 0.1f, hz + hs * 2.1f, hy - hs * 1.3f, hz + hs * 2.4f, hs * 0.3f, hs * 0.25f, BLACK, false); }  // the bent, black-tipped bill
    else if (!pelican) { float bl = hs * (heron ? 2.6f : 2.8f); k.box(0, hy - hs * 0.2f, hz + hs + bl * 0.5f, hs * 0.22f, hs * 0.25f, bl * 0.5f, beakC, 0, false); }  // the dagger bill
    if (crane) {  // red crown, white cheek, a drooping bustle of tail plumes
        k.box(0, hy + hs * 0.7f, hz + hs * 0.1f, hs * 0.7f, hs * 0.2f, hs * 0.6f, c2, 0, false);
        k.pair(hs * 0.88f, hy - hs * 0.3f, hz - hs * 0.3f, 0.01f, hs * 0.4f, hs * 0.6f, WHITE, 0, false);
        k.box(0, by - bodyH * 0.2f, -bodyL * 0.95f, bodyW * 0.9f, bodyH * 0.55f, bodyL * 0.3f, mixc(c1, BLACK, 0.4f), -0.7f);
    } else if (pelican) {  // the long bill with its yellow pouch hanging under it
        float bl = hs * 7.0f;
        k.box(0, hy - hs * 0.1f, hz + hs + bl * 0.5f, hs * 0.5f, hs * 0.22f, bl * 0.5f, mixc(c2, WHITE, 0.3f), 0, false);
        k.box(0, hy - hs * 0.35f, hz + hs + bl, hs * 0.3f, hs * 0.3f, hs * 0.25f, v3{0.85f, 0.4f, 0.2f}, 0, false);  // the hooked tip
        k.box(0, hy - hs * 1.3f, hz + hs + bl * 0.42f, hs * 0.45f, hs * 1.1f, bl * 0.4f, v3{0.95f, 0.68f, 0.3f}, 0, false);  // the deep throat pouch
        k.box(0, by + bodyH * 0.2f, -bodyL * 0.2f, bodyW * 1.04f, bodyH * 0.3f, bodyL * 0.6f, mixc(c1, BLACK, 0.15f), -0.15f);
    } else if (heron) { k.box(0, hy + hs * 0.6f, hz - hs * 0.1f, hs * 0.87f, hs * 0.3f, hs * 1.0f, BLACK, 0, false); k.seg(0, hy + hs * 0.5f, hz - hs * 0.9f, hy - hs * 0.2f, hz - hs * 2.8f, hs * 0.12f, hs * 0.1f, BLACK, false); }  // black crown and trailing plume
    if (cass) {  // the horn casque, red wattles hanging from the blue neck
        k.box(0, hy + hs * 1.1f, hz + hs * 0.2f, hs * 0.3f, hs * 0.7f, hs * 0.8f, v3{0.55f, 0.45f, 0.3f}, -0.3f, false);
        k.pair(hs * 0.25f, hy - hs * 2.0f, hz - hs * 0.4f, hs * 0.18f, hs * 0.7f, hs * 0.2f, v3{0.85f, 0.12f, 0.1f}, 0, false);
    }
}

void buildBird(Kit& k, const MobLook& b, const MobPose& m, bool flying) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    v3 beakC = has("toucan") ? v3{0.95f, 0.6f, 0.1f} : has("puffin") ? v3{0.95f, 0.45f, 0.15f} : has("flamingo") ? v3{0.9f, 0.85f, 0.8f} : has("duck") || has("goose") || has("swan") ? v3{0.95f, 0.6f, 0.15f} : v3{0.35f, 0.3f, 0.25f};
    if (has("swan")) beakC = v3{0.95f, 0.45f, 0.1f};
    if (has("crow") || has("raven")) beakC = BLACK;
    if (has("falcon")) beakC = v3{0.25f, 0.27f, 0.32f};
    if (has("albatross")) beakC = v3{0.95f, 0.75f, 0.55f};
    v3 legC = has("penguin") || has("crow") || has("raven") ? BLACK : has("falcon") ? v3{0.95f, 0.8f, 0.2f} : has("ptarmigan") ? WHITE : has("duck") || has("goose") || has("swan") || has("puffin") ? v3{0.95f, 0.55f, 0.15f} : v3{0.55f, 0.45f, 0.3f};
    if (has("penguin")) {  // upright, plump, a white front, flippers, a short beak
        float bh = H * 0.33f, bw = std::max(0.06f, H * 0.19f);
        k.box(0, H * 0.4f, 0, bw, bh, bw * 0.95f, c1);
        k.box(0, H * 0.37f, bw * 0.35f, bw * 0.82f, bh * 0.9f, bw * 0.65f, WHITE);
        float hs = bw * 0.62f;
        k.box(0, H * 0.8f, bw * 0.15f, hs, hs, hs, c1);
        k.box(0, H * 0.68f, bw * 0.1f, bw * 0.7f, H * 0.06f, bw * 0.7f, c1);  // the neck
        k.box(0, H * 0.77f, bw * 0.15f + hs * 1.6f, hs * 0.22f, hs * 0.2f, hs * 0.6f, has("emperor") ? v3{0.95f, 0.55f, 0.2f} : BLACK, 0, false);
        k.pair(hs * 1.01f, H * 0.84f, bw * 0.15f + hs * 0.4f, 0.01f, hs * 0.15f, hs * 0.15f, WHITE, 0, false);
        if (has("emperor")) k.pair(hs * 1.01f, H * 0.74f, bw * 0.15f - hs * 0.1f, 0.01f, hs * 0.45f, hs * 0.5f, v3{0.98f, 0.75f, 0.2f}, 0, false);  // golden ear patches
        k.pair(bw * 1.08f, H * 0.42f, 0, bw * 0.1f, bh * 0.7f, bw * 0.3f, c1, 0.2f * sw);  // flippers
        k.pair(bw * 0.4f, 0.03f, bw * 0.4f, bw * 0.25f, 0.03f, bw * 0.4f, legC);
        k.box(0, H * 0.06f, -bw * 0.9f, bw * 0.3f, 0.04f, bw * 0.3f, c1);
        return;
    }
    // proportions: the long-necked swimmers, the round ground birds, the perching birds
    const bool water = has("duck") || has("goose") || has("swan");
    float legH = H * (water ? 0.18f : has("owl") ? 0.12f : has("roadrunner") ? 0.42f : has("bustard") ? 0.3f : has("grouse") || has("ptarmigan") ? 0.12f : 0.25f), bodyH = flying ? std::max(H * 0.38f, L * 0.28f) : H * 0.38f, bodyHL = std::max(0.08f, L * 0.32f), bodyW = std::max(0.06f, L * 0.2f);
    if (flying) { legH = 0; }
    float by = flying ? 0 : legH + bodyH * 0.55f;
    float bp = has("owl") || has("parrot") || has("hawk") || has("eagle") || has("vulture") || has("raven") || has("crow") || has("woodpecker") ? -0.7f : has("songbird") ? -0.5f : has("roadrunner") ? 0.1f : has("penguin") ? -1.3f : -0.15f;  // (upright perchers lean back)
    if (flying) bp = 0;
    k.box(0, by, 0, bodyW, bodyH * 0.5f, bodyHL, c1, bp);
    k.box(0, by - bodyH * 0.12f, bodyHL * 0.15f, bodyW * 0.85f, bodyH * 0.4f, bodyHL * 0.75f, c2, bp);  // breast
    float fwd = std::cos(-bp), up = std::sin(-bp);
    float neckY = by + up * bodyHL * 0.8f + bodyH * 0.25f, neckZ = fwd * bodyHL * 0.8f;
    float hs = std::max(0.05f, has("owl") ? L * 0.2f : L * 0.12f);
    float hy, hz;
    if (has("swan")) {  // the S neck
        hs *= 0.7f;
        k.chain(0, {{neckY, neckZ}, {neckY + H * 0.35f, neckZ + L * 0.18f}, {neckY + H * 0.65f, neckZ + L * 0.05f}, {neckY + H * 0.85f, neckZ + L * 0.12f}}, hs * 0.5f, hs * 0.45f, c1);
        hy = neckY + H * 0.88f; hz = neckZ + L * 0.2f;
    } else if (has("goose")) {
        k.chain(0, {{neckY, neckZ}, {neckY + H * 0.35f, neckZ + L * 0.12f}}, hs * 0.45f, hs * 0.4f, BLACK);
        hy = neckY + H * 0.4f; hz = neckZ + L * 0.16f;
    } else if (has("bustard")) {  // a long upright grey neck
        k.seg(0, neckY - hs * 0.4f, neckZ - hs * 0.4f, neckY + hs * 3.0f, neckZ + hs * 0.6f, hs * 0.7f, hs * 0.75f, mixc(c1, v3{0.6f, 0.62f, 0.65f}, 0.75f));
        for (int i = 0; i < 6; i++) k.pair(bodyW * 0.5f, by + bodyH * 0.5f, bodyHL * (0.6f - i * 0.25f), bodyW * 0.45f, 0.01f, bodyHL * 0.04f, BLACK, 0, false);  // the barred back
        k.box(0, by + bodyH * 0.505f, -bodyHL * 0.1f, bodyW * 0.95f, 0.006f, bodyHL * 0.85f, mixc(c1, v3{0.75f, 0.5f, 0.25f}, 0.4f), 0, false);
        hy = neckY + hs * 3.3f; hz = neckZ + hs * 0.9f;
    } else if (has("turkey") || has("peacock") || has("pheasant") || has("chicken") || has("grouse") || has("ptarmigan") || has("roadrunner") || has("lyrebird") || has("hoatzin")) {
        k.seg(0, neckY - hs * 0.4f, neckZ - hs * 0.4f, neckY + hs * 1.4f, neckZ + hs * 0.6f, hs * 0.5f, hs * 0.5f, c1);
        hy = neckY + hs * 1.7f; hz = neckZ + hs * 0.9f;
    } else { hy = neckY + hs * 0.5f; hz = neckZ + hs * 0.2f; }
    v3 headC = has("bald") ? WHITE : (has("emperor") ? c1 : c1);
    if (has("goose")) headC = BLACK;
    if (has("bustard")) headC = mixc(c1, v3{0.6f, 0.62f, 0.65f}, 0.75f);
    k.box(0, hy, hz, hs * 0.85f, hs, hs, headC);
    if (has("goose")) k.pair(hs * 0.86f, hy - hs * 0.2f, hz, 0.01f, hs * 0.35f, hs * 0.5f, WHITE, 0, false);  // chinstrap
    // beaks
    float bl = has("songbird") ? hs * 0.45f : has("roadrunner") ? hs * 1.8f : has("raven") || has("crow") ? hs * 1.2f : has("toucan") ? hs * 3.0f : has("hummingbird") ? hs * 2.6f : has("kingfisher") ? hs * 2.0f : has("woodpecker") ? hs * 1.6f : water ? hs * 1.3f : has("hawk") || has("eagle") || has("vulture") || has("owl") || has("parrot") ? hs * 0.6f : hs * 0.9f;
    float bw = has("raven") || has("crow") ? hs * 0.4f : has("songbird") ? hs * 0.35f : water ? hs * 0.5f : has("toucan") || has("puffin") ? hs * 0.5f : hs * 0.25f, bh = has("toucan") || has("puffin") ? hs * 0.65f : water ? hs * 0.15f : hs * 0.25f;
    k.box(0, hy - hs * 0.15f, hz + hs + bl * 0.5f, bw, bh, bl * 0.5f, beakC, 0, false);
    if (has("hawk") || has("eagle") || has("vulture") || has("owl") || has("parrot")) k.box(0, hy - hs * 0.45f, hz + hs + bl * 0.9f, bw, hs * 0.25f, bl * 0.15f, beakC, 0, false);  // the hook
    if (has("puffin") || has("toucan")) k.box(0, hy - hs * 0.15f, hz + hs + bl * 0.5f, bw * 1.02f, bh * 0.3f, bl * 0.2f, has("puffin") ? v3{0.9f, 0.8f, 0.2f} : BLACK, 0, false);
    // eyes, faces, crests
    if (has("owl")) { k.box(0, hy, hz + hs * 0.95f, hs * 0.8f, hs * 0.8f, 0.02f, mixc(c1, WHITE, 0.6f), 0, false); k.pair(hs * 0.38f, hy + hs * 0.1f, hz + hs + 0.01f, hs * 0.22f, hs * 0.22f, 0.01f, v3{0.95f, 0.75f, 0.1f}, 0, false); k.pair(hs * 0.38f, hy + hs * 0.1f, hz + hs + 0.02f, hs * 0.1f, hs * 0.1f, 0.01f, BLACK, 0, false); k.pair(hs * 0.6f, hy + hs * 1.15f, hz - hs * 0.2f, hs * 0.15f, hs * 0.3f, hs * 0.1f, c1); }
    else k.pair(hs * 0.86f, hy + hs * 0.25f, hz + hs * 0.4f, 0.01f, hs * 0.18f, hs * 0.18f, BLACK, 0, false);
    if (has("puffin")) k.pair(hs * 0.86f, hy, hz + hs * 0.2f, 0.01f, hs * 0.6f, hs * 0.6f, WHITE, 0, false);
    if (has("chicken") || has("turkey")) { k.box(0, hy + hs * 1.15f, hz + hs * 0.1f, hs * 0.15f, hs * 0.3f, hs * 0.55f, v3{0.85f, 0.1f, 0.1f}, 0, false); k.box(0, hy - hs * 0.9f, hz + hs * 0.9f, hs * 0.12f, hs * 0.4f, hs * 0.15f, v3{0.85f, 0.1f, 0.1f}, 0, false); }
    if (has("peacock") || has("hoatzin") || has("woodpecker") || has("pheasant")) k.seg(0, hy + hs * 0.8f, hz - hs * 0.2f, hy + hs * 1.8f, hz - hs * 0.8f, hs * 0.25f, hs * 0.12f, has("woodpecker") ? v3{0.85f, 0.1f, 0.1f} : has("pheasant") ? v3{0.95f, 0.75f, 0.15f} : c2, false);
    if (has("bald") || (has("eagle") && c2.x > 0.7f)) k.box(0, hy, hz, hs * 0.87f, hs * 1.02f, hs * 1.02f, WHITE);
    if (has("vulture")) { k.box(0, hy, hz, hs * 0.87f, hs * 1.02f, hs * 1.02f, v3{0.85f, 0.45f, 0.4f}); k.box(0, hy - hs * 1.1f, hz - hs * 0.4f, hs * 1.1f, hs * 0.45f, hs * 0.9f, WHITE); }  // bare red head, white ruff
    if (has("eagle") && !has("bald") && c2.x <= 0.7f) k.box(0, hy + hs * 0.3f, hz - hs * 0.4f, hs * 0.87f, hs * 0.72f, hs * 0.62f, v3{0.85f, 0.65f, 0.3f}, 0, false);  // golden nape
    if (has("grouse") || has("ptarmigan")) k.pair(hs * 0.87f, hy + hs * 0.55f, hz + hs * 0.3f, 0.01f, hs * 0.18f, hs * 0.4f, v3{0.9f, 0.15f, 0.1f}, 0, false);  // red eyebrow combs
    if (has("golden pheasant")) { k.box(0, hy - hs * 0.9f, hz - hs * 0.6f, hs * 1.0f, hs * 0.6f, hs * 0.9f, v3{0.95f, 0.6f, 0.15f}); for (int i = 0; i < 3; i++) k.box(0, hy - hs * (0.5f + i * 0.35f), hz - hs * 1.3f, hs * 1.02f, 0.012f, hs * 0.5f, BLACK, 0, false); k.box(0, by + bodyH * 0.45f, -bodyHL * 0.1f, bodyW * 0.9f, 0.02f, bodyHL * 0.35f, v3{0.15f, 0.5f, 0.3f}, bp, false); }  // orange barred cape, green mantle
    if (has("bustard")) k.pair(hs * 0.6f, hy - hs * 0.7f, hz + hs * 0.5f, 0.01f, hs * 0.6f, hs * 0.1f, WHITE, 0.6f, false);  // whisker plumes
    if (has("roadrunner")) k.seg(0, hy + hs * 0.8f, hz - hs * 0.1f, hy + hs * 1.8f, hz - hs * 0.9f, hs * 0.35f, hs * 0.15f, mixc(c1, BLACK, 0.4f), false);  // shaggy crest
    if (has("hoatzin")) { k.pair(hs * 0.87f, hy + hs * 0.2f, hz + hs * 0.4f, 0.01f, hs * 0.45f, hs * 0.45f, v3{0.3f, 0.5f, 0.95f}, 0, false); k.pair(hs * 0.88f, hy + hs * 0.25f, hz + hs * 0.4f, 0.01f, hs * 0.16f, hs * 0.16f, v3{0.85f, 0.1f, 0.1f}, 0, false); for (int i = 0; i < 4; i++) k.seg(0, hy + hs * 0.8f, hz - hs * 0.2f * i, hy + hs * 2.0f, hz - hs * (0.4f + 0.4f * i), 0.012f, 0.012f, mixc(c2, WHITE, 0.2f), false); }  // blue face, red eye, spiky crest
    if (has("woodpecker")) {  // clinging upright to a tree trunk, stiff tail braced against it; red crown, white face stripe
        k.box(0, H * 0.6f, -bodyHL * 1.1f, L * 0.3f, H * 1.0f, L * 0.18f, v3{0.42f, 0.32f, 0.22f});
        k.box(0, hy + hs * 0.75f, hz - hs * 0.1f, hs * 0.87f, hs * 0.35f, hs * 0.9f, v3{0.85f, 0.1f, 0.1f});
        k.pair(hs * 0.87f, hy - hs * 0.2f, hz + hs * 0.1f, 0.01f, hs * 0.15f, hs * 0.8f, WHITE, 0, false);
    }
    if (has("turkey")) {  // the bare blue-and-red head, a red snood over the bill, a dangling wattle, a breast beard
        k.box(0, hy, hz, hs * 0.87f, hs * 1.02f, hs * 1.02f, v3{0.55f, 0.65f, 0.85f});
        k.box(0, hy - hs * 0.5f, hz + hs * 1.25f, hs * 0.15f, hs * 0.6f, hs * 0.12f, v3{0.85f, 0.15f, 0.15f}, 0, false);
        k.box(0, hy - hs * 1.3f, hz + hs * 0.5f, hs * 0.35f, hs * 0.6f, hs * 0.3f, v3{0.85f, 0.15f, 0.15f});
        k.box(0, by - bodyH * 0.1f, bodyHL * 0.9f, 0.02f, bodyH * 0.35f, 0.02f, BLACK, 0.2f, false);
    }
    if (has("chicken")) k.box(0, hy + hs * 1.3f, hz, hs * 0.18f, hs * 0.45f, hs * 0.85f, v3{0.85f, 0.1f, 0.1f}, 0, false);  // the tall serrated comb
    if (has("songbird")) k.box(0, by - bodyH * 0.05f, bodyHL * 0.45f, bodyW * 0.88f, bodyH * 0.32f, bodyHL * 0.45f, v3{0.9f, 0.45f, 0.15f}, bp, false);  // a robin's red breast
    if (has("swan")) { k.box(0, hy - hs * 0.1f, hz + hs * 1.1f, hs * 0.3f, hs * 0.3f, hs * 0.2f, BLACK, 0, false); k.pair(hs * 0.86f, hy, hz + hs * 0.6f, 0.01f, hs * 0.3f, hs * 0.4f, BLACK, 0, false); }  // the black knob and face
    if (has("snowy owl")) for (int i = 0; i < 10; i++) k.pair(bodyW * (0.4f + (i % 3) * 0.3f), by + bodyH * 0.51f, bodyHL * (0.7f - i * 0.15f), bodyW * 0.08f, 0.01f, bodyW * 0.08f, BLACK, 0, false);
    // wings: folded on the side, or spread in flight
    float flap = std::sin(m.t * (L < 0.4f ? 14.f : 5.f));
    if (flying) {
        const bool soar = b.mp == MP_SOAR, broad = has("vulture") || has("eagle"), alb = has("albatross"), falc = has("falcon");
        float span = std::max(L * (alb ? 2.2f : soar ? 1.4f : 1.1f), b.wid * 0.5f), ww = L * (broad ? 0.5f : alb ? 0.17f : falc ? 0.3f : soar ? 0.4f : 0.3f), dih = soar && !alb ? span * 0.18f : 0;
        v3 tipC = has("seabird") || alb ? BLACK : mixc(c1, BLACK, 0.4f), innerC = has("seabird") ? v3{0.65f, 0.68f, 0.72f} : alb ? c2 : c1;
        if (falc || alb) {  // long pointed wings, no splayed fingers: the albatross's narrow and dark above, the falcon's swept back
            for (int s = -1; s <= 1; s += 2) {
                float sweep = falc ? 0.35f : 0.05f;
                for (int i = 0; i < 4; i++) {
                    float u = (i + 0.5f) / 4.0f, x = s * (bodyW + span * u), z = -span * u * sweep, w = ww * (1.0f - 0.6f * u * u);
                    k.box(x, flap * span * 0.08f * u, z - (1 - u) * ww * 0.1f, span * 0.13f, 0.02f, w, i == 3 ? tipC : innerC, 0, i < 2);
                }
            }
            if (falc) { k.pair(hs * 0.87f, hy - hs * 0.2f, hz + hs * 0.5f, 0.01f, hs * 0.55f, hs * 0.2f, BLACK, 0, false); k.box(0, hy - hs * 0.4f, hz + hs * 0.2f, hs * 0.8f, hs * 0.4f, hs * 0.75f, WHITE, 0, false); for (int i = 0; i < 4; i++) k.box(0, -bodyH * 0.5f, bodyHL * (0.5f - i * 0.3f), bodyW * 0.8f, 0.008f, bodyHL * 0.05f, mixc(c1, BLACK, 0.4f), 0, false); }  // the dark moustache on a white cheek; barred underside
            if (alb) k.box(0, 0, -bodyHL - L * 0.06f, bodyW * 0.5f, 0.02f, L * 0.08f, BLACK, 0, false);
        } else {
        for (int s = -1; s <= 1; s += 2) {
            k.box(s * (bodyW + span * 0.25f), flap * span * 0.04f + dih * 0.25f, 0, span * 0.26f, 0.03f, ww, innerC);
            k.box(s * (bodyW + span * 0.75f), flap * span * 0.1f + dih * 0.75f, -ww * 0.15f, span * 0.26f, 0.025f, ww * 0.8f, has("seabird") ? innerC : mixc(c1, BLACK, 0.25f));
            if (has("vulture")) k.box(s * (bodyW + span * 0.5f), dih * 0.5f - 0.01f, -ww * 0.6f, span * 0.48f, 0.01f, ww * 0.25f, mixc(c1, WHITE, 0.6f), 0, false);  // pale trailing feathers
            for (int f = 0; f < (soar ? 5 : 3); f++) k.box(s * (bodyW + span * 1.04f), flap * span * 0.12f + dih * 1.02f, ww * 0.4f - ww * (0.3f + f * 0.28f), span * 0.06f, 0.015f, ww * 0.1f, tipC, 0, false);  // splayed fingers
        }
        if (has("bald")) k.box(0, 0, -bodyHL - L * 0.12f, bodyW * 0.8f, 0.02f, L * 0.14f, WHITE, 0, false);
        }
    } else {
        k.pair(bodyW * 1.02f, by + bodyH * 0.05f, -bodyHL * 0.15f, 0.02f, bodyH * 0.38f, bodyHL * 0.8f, mixc(c1, BLACK, 0.2f), bp);
    }
    // tails
    float tz = -bodyHL * std::cos(-bp) - 0.02f, ty = by - std::sin(-bp) * bodyHL;
    if (has("peacock")) for (int i = -2; i <= 2; i++) { k.seg(i * L * 0.14f, ty, tz, ty + H * 0.9f - std::abs(i) * H * 0.15f, tz - L * 0.35f, L * 0.08f, 0.02f, mixc(c1, v3{0.1f, 0.5f, 0.3f}, 0.4f), false); k.box(i * L * 0.14f, ty + H * 0.9f - std::abs(i) * H * 0.15f, tz - L * 0.35f, L * 0.07f, L * 0.07f, 0.025f, v3{0.15f, 0.25f, 0.7f}, 0, false); }
    else if (has("turkey")) {  // the great upright fan, banded and tipped pale
        for (int i = -4; i <= 4; i++) { float a = i * 0.32f, rr = H * 0.75f; k.box(std::sin(a) * rr * 0.6f, ty + std::cos(a) * rr * 0.6f, tz - L * 0.05f, L * 0.06f, rr * 0.45f, 0.02f, c1 * 0.9f, 0, true); k.box(std::sin(a) * rr * 1.02f, ty + std::cos(a) * rr * 1.02f, tz - L * 0.05f, L * 0.06f, rr * 0.06f, 0.025f, mixc(c1, WHITE, 0.6f), 0, false); k.box(std::sin(a) * rr * 0.85f, ty + std::cos(a) * rr * 0.85f, tz - L * 0.05f, L * 0.061f, rr * 0.04f, 0.026f, BLACK, 0, false); }
    }
    else if (has("chicken")) for (int i = 0; i < 4; i++) k.chain(((i & 1) ? 1.f : -1.f) * L * 0.03f, {{ty, tz}, {ty + H * (0.35f + 0.05f * i), tz - L * 0.12f}, {ty + H * 0.15f, tz - L * (0.3f + 0.04f * i)}}, L * 0.05f, L * 0.03f, i < 2 ? v3{0.15f, 0.25f, 0.2f} : c1 * 0.8f);  // arched sickle feathers
    else if (has("lyrebird")) {  // the lyre: two broad banded outer feathers curving out and up, fine filaments between
        for (int s = -1; s <= 1; s += 2) for (int t = 0; t <= 12; t++) {  // each outer feather curves out, up and back in at the top, banded
            float u = t / 12.0f, x = s * L * (0.04f + 0.22f * std::sin(u * 2.6f)), y = ty + H * 1.4f * u, z = tz - L * 0.1f - L * 0.1f * u;
            k.box(x, y, z, L * 0.035f, H * 0.065f, 0.015f, (t & 1) ? c2 : mixc(c2, WHITE, 0.5f), 0, false);
        }
        for (int i = -2; i <= 2; i++) k.seg(i * L * 0.03f, ty, tz, ty + H * 1.1f, tz - L * 0.25f, 0.008f, 0.008f, mixc(c1, WHITE, 0.5f), false);
    }
    else if (has("bird of paradise")) {  // golden flank plumes and two long tail wires
        for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 4; f++) k.seg(s * (bodyW * 0.7f + f * L * 0.07f), by + bodyH * 0.2f, -bodyHL * 0.1f, by - H * 0.1f + f * H * 0.1f, tz - L * (0.9f + 0.1f * f), L * 0.05f, L * 0.02f, mixc(v3{0.98f, 0.82f, 0.2f}, WHITE, 0.15f * f), false);
        k.box(0, by - bodyH * 0.1f, bodyHL * 0.6f, bodyW * 0.9f, bodyH * 0.35f, bodyHL * 0.3f, v3{0.15f, 0.55f, 0.45f}, bp, false);  // iridescent green throat
        k.segPair(L * 0.03f, ty, tz, ty - H * 0.6f, tz - L * 1.2f, 0.006f, 0.006f, BLACK, false);
    }
    else if (has("grouse") || has("ptarmigan") || has("hawk")) {  // a fanned tail (a grouse's dark-banded, a hawk's red)
        v3 fc = has("hawk") ? v3{0.75f, 0.32f, 0.15f} : has("ptarmigan") ? WHITE : mixc(c1, BLACK, 0.3f);
        if (has("ptarmigan")) { k.box(0, ty + H * 0.04f, tz - L * 0.06f, bodyW * 0.8f, 0.02f, L * 0.08f, fc, -0.5f, false); k.box(0, ty + H * 0.03f, tz - L * 0.13f, bodyW * 0.8f, 0.015f, L * 0.02f, BLACK, -0.5f, false); }  // a short white tail, a thin black edge
        else k.box(0, ty + (flying ? 0 : H * 0.1f), tz - L * 0.12f, bodyW * 1.3f, 0.02f, L * 0.14f, fc, flying ? 0 : -0.8f, false);
    }
    else if (has("raven")) { k.box(0, ty, tz - L * 0.15f, bodyW * 0.55f, 0.02f, L * 0.17f, c1 * 0.85f, 0, false); k.box(0, ty, tz - L * 0.3f, bodyW * 0.25f, 0.02f, L * 0.05f, c1 * 0.85f, 0, false); }  // the wedge
    else if (has("hoatzin")) { v3 t0{0, ty, tz}, t1{0, ty - H * 0.2f, tz - L * 0.5f}, t2{0, ty - H * 0.25f, tz - L * 0.6f}; k.bar3(t0, t1, bodyW * 0.85f, 0.025f, mixc(c1, BLACK, 0.3f), true); k.bar3(t1, t2, bodyW * 0.87f, 0.027f, v3{0.92f, 0.85f, 0.6f}); }  // a long dark tail, tipped buff
    else if (has("songbird")) k.box(0, ty + H * 0.15f, tz - L * 0.1f, bodyW * 0.5f, 0.02f, L * 0.18f, c1 * 0.85f, -0.9f, false);  // cocked up
    else if (has("pheasant") || has("roadrunner") || has("hummingbird")) { float tl2 = L * (has("pheasant") ? 1.3f : has("roadrunner") ? 0.8f : 0.45f); k.seg(0, ty, tz, ty + (has("roadrunner") ? H * 0.5f : -H * 0.15f), tz - tl2, L * 0.06f, 0.02f, has("golden") ? v3{0.6f, 0.45f, 0.25f} : c2, false); if (has("pheasant")) for (int i = 1; i < 6; i++) { float t = i / 6.0f; k.box(0, ty - H * 0.15f * t, tz - tl2 * t, L * 0.065f, 0.025f, 0.01f, BLACK, 0, false); } }
    else if (has("woodpecker")) k.seg(0, ty, tz, 0.02f, tz - L * 0.25f, L * 0.08f, 0.02f, c1, false);
    else if (!water) k.box(0, ty, tz - L * 0.12f, bodyW * 0.7f, 0.025f, L * 0.14f, c1 * 0.85f, bp * 0.3f, false);
    else k.box(0, ty + bodyH * 0.15f, tz, bodyW * 0.6f, bodyH * 0.12f, L * 0.06f, c1);
    // legs
    if (!flying) for (int s = -1; s <= 1; s += 2) {
        float sx = s * bodyW * 0.45f, swing = s * sw * 0.3f;
        k.seg(sx, by - bodyH * 0.3f, 0, 0.02f, std::sin(swing) * legH, 0.02f + L * 0.02f, 0.02f + L * 0.02f, legC, false);
        k.box(sx, 0.015f, std::sin(swing) * legH + L * 0.04f, water ? L * 0.08f : 0.025f, 0.015f, L * 0.08f, legC, 0, false);
    }
}
}  // namespace

// ---------------- reptiles, frogs, fish, sea creatures, invertebrates ----------------
namespace {
// lizards and salamanders: a slim body held up on sprawled elbows, a distinct wedge head on a neck, a long tapering tail
void buildLizard(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    const bool sala = has("salamander") || has("olm") || has("newt") || has("axolotl"), olm = has("olm");
    const bool gila = has("gila"), cham = has("chameleon"), komodo = has("komodo"), mon = has("monitor") || komodo, igu = has("iguana");
    float W = std::max(0.025f, L * (gila ? 0.17f : komodo ? 0.15f : olm ? 0.07f : sala ? 0.1f : cham ? 0.09f : 0.12f));
    float bl = L * (olm ? 0.24f : sala ? 0.2f : gila ? 0.21f : cham ? 0.16f : 0.17f);
    float bh = std::max(0.02f, W * (cham ? 1.9f : sala ? 0.7f : 0.85f));
    float lift = cham ? 0 : sala ? bh * 0.35f : gila ? bh * 0.25f : bh * 0.4f;       // (belly clearance)
    float base = 0;
    if (cham) {  // perched on a branch, gripping it
        float br = std::max(0.012f, W * 0.22f);
        base = br * 2 + W * 0.9f;
        k.box(0, br, 0, br, br, L * 0.55f, v3{0.45f, 0.33f, 0.22f});
    }
    float by = base + lift + bh * 0.5f;
    v3 belly = mixc(c1, c2, 0.5f);
    // trunk: chest and hips, a rounded back
    k.box(0, by, bl * 0.35f, W * 0.5f, bh * 0.5f, bl * 0.6f, c1);
    k.box(0, by - bh * 0.03f, -bl * 0.5f, W * 0.45f, bh * 0.45f, bl * 0.5f, c1);
    k.box(0, by + bh * 0.5f, 0, W * 0.32f, bh * 0.1f, bl * 0.85f, c1 * 0.92f);
    k.box(0, by - bh * 0.42f, 0, W * 0.4f, bh * 0.12f, bl * 0.9f, belly);
    // neck and head: the head a wedge, wider than the neck, the snout tapering
    float hw = W * (komodo || gila ? 0.48f : sala ? 0.5f : 0.42f), hh = bh * (cham ? 0.32f : 0.42f), hl = W * (mon ? 0.75f : sala ? 0.45f : cham ? 0.9f : 0.6f);
    float nl = mon ? W * 1.1f : sala || gila ? W * 0.2f : W * 0.5f;
    float hy = by + bh * (sala ? 0.05f : cham ? 0.1f : 0.3f), hz = bl * 0.95f + nl + hl;
    if (nl > 0.01f) k.seg(0, by + bh * 0.1f, bl * 0.85f, hy, hz - hl * 0.8f, W * 0.3f, bh * 0.32f, c1);
    k.box(0, hy, hz, hw, hh, hl, c1);
    float sl = hl * (mon ? 1.0f : sala ? 0.45f : 0.7f);
    k.box(0, hy - hh * 0.2f, hz + hl + sl * 0.5f, hw * (sala ? 0.85f : 0.6f), hh * 0.7f, sl * 0.5f, c1 * 0.95f);
    k.box(0, hy - hh * 0.55f, hz + hl * 0.4f, hw * 0.95f, 0.006f, hl * 0.75f + sl * 0.4f, mixc(c1, BLACK, 0.6f), 0, false);  // the mouth line
    float tipZ = hz + hl + sl;
    if (!olm) {
        v3 eyeC = cham ? c1 * 1.1f : sala ? BLACK : v3{0.75f, 0.55f, 0.15f};
        float er = hh * (sala ? 0.3f : 0.32f);
        k.pair(hw + 0.004f, hy + hh * 0.4f, hz + hl * 0.35f, 0.006f, er, er, eyeC, 0, false);
        k.pair(hw + 0.008f, hy + hh * 0.4f, hz + hl * 0.4f, 0.004f, er * 0.5f, er * 0.5f, BLACK, 0, false);
    }
    // the tail: long and tapering, swinging side to side as it walks
    float tl = L * (cham ? 0.35f : olm ? 0.3f : mon || igu ? 0.6f : gila ? 0.28f : 0.5f);
    int ts = 6;
    float tw0 = W * (gila ? 0.38f : komodo ? 0.38f : 0.32f), tz = -bl * 0.95f, ty = by - bh * 0.05f;
    for (int i = 0; i < ts && !cham; i++) {
        float t0 = i / (float)ts, t1 = (i + 1) / (float)ts;
        float x = std::sin(m.anim * 0.8f + t0 * 2.5f) * W * 0.6f * t0;
        float y0 = ty + (std::max(0.01f + tw0 * (1 - t0), lift * 0.3f) - ty) * std::min(1.0f, t0 * 2.5f), y1 = ty + (std::max(0.01f + tw0 * (1 - t1), lift * 0.3f) - ty) * std::min(1.0f, t1 * 2.5f);
        float w = std::max(0.006f, tw0 * (1 - t0 * 0.85f));
        v3 col = c1;
        if ((igu || mon) && (i & 1)) col = mixc(c1, BLACK, 0.45f);  // banded tail
        if (gila) col = (i & 1) ? c1 : c2;
        k.seg(x, y0, tz - tl * t0, y1, tz - tl * t1, w, w * (sala ? 1.6f : 1.0f), col);
        if (sala && !olm) k.seg(x, y0 + w * 1.5f, tz - tl * t0, y1 + w * 1.2f, tz - tl * t1, 0.004f, w * 0.6f, c2, false);  // the tail fin
    }
    if (cham) {  // the tail hanging below the branch and curled into a tight spiral
        float r0 = W * 0.6f;
        k.seg(0, by - bh * 0.2f, -bl * 0.95f, base * 0.4f, -bl * 1.3f, W * 0.2f, W * 0.2f, c1);
        for (int i = 0; i < 8; i++) {
            float a0 = i * 0.8f, a1 = (i + 1) * 0.8f, r = r0 * (1 - i * 0.08f);
            float cy = base * 0.4f - r0, cz = -bl * 1.3f - r0 * 0.2f;
            k.seg(0, cy + std::cos(a0) * r, cz - std::sin(a0) * r, cy + std::cos(a1) * r, cz - std::sin(a1) * r, W * 0.16f, W * 0.16f, c1);
        }
    }
    // legs: the upper leg out sideways and up to the elbow, the lower leg down to a splayed foot
    float legT = std::max(0.008f, W * (olm ? 0.09f : sala ? 0.14f : komodo ? 0.2f : 0.15f));
    float ex = W * (olm ? 0.35f : sala ? 0.55f : 0.7f), ey = by + bh * (sala ? 0.0f : 0.15f);
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? 1.f : -1.f, sz = (i & 2) ? 1.f : -1.f, swing = ((i == 0 || i == 3) ? sw : -sw) * bl * 0.25f;
        float z = sz * bl * 0.72f + swing, x0 = W * 0.4f, x1 = W * 0.45f + ex;
        if (cham) {  // gripping the branch from both sides
            k.barX(z, sx * x0, by - bh * 0.2f, sx * W * 0.8f, base * 0.75f, legT, legT, c1);
            k.box(sx * W * 0.55f, base * 0.55f, z, W * 0.25f, legT, legT * 1.2f, c1 * 0.85f, 0, false);
            continue;
        }
        k.barX(z, sx * x0, by - bh * 0.1f, sx * x1, ey, legT, legT, c1);
        k.barX(z + sz * legT, sx * x1, ey, sx * (x1 + W * 0.1f), legT * 0.5f, legT * 0.9f, legT * 0.9f, c1 * 0.9f);
        for (int t = -1; t <= 1; t++) k.box(sx * (x1 + W * 0.1f) + t * legT * 1.4f, 0.006f, z + sz * legT + legT * 1.8f * (sz > 0 ? 1 : 0.4f), legT * 0.35f, 0.006f, legT * 1.5f, c1 * 0.8f, 0, false);  // splayed toes
    }
    // the kinds
    if (igu) {
        for (int i = 0; i < 11; i++) {  // the spiny crest, tallest over the neck
            float z = hz - hl - i * (bl * 2.2f / 10), y = (z > bl * 0.85f ? hy + hh : by + bh * 0.55f);
            float sp = bh * (i < 4 ? 0.7f : 0.45f) * (1 - i * 0.04f);
            k.box(0, y + sp * 0.5f, z, 0.006f, sp * 0.5f, W * 0.08f, mixc(c1, c2, 0.6f), -0.3f, false);
        }
        k.box(0, hy - hh * 1.2f, hz - hl * 0.2f, 0.008f, hh * 0.9f, hl * 0.75f, mixc(c1, c2, 0.4f), 0, false);   // the dewlap
        k.pair(hw + 0.006f, hy - hh * 0.35f, hz - hl * 0.5f, 0.006f, hh * 0.35f, hh * 0.35f, mixc(c2, WHITE, 0.5f), 0, false);  // the pale cheek scale
    }
    if (mon) {
        k.segPair(hw * 0.12f, hy - hh * 0.35f, tipZ, hy - hh * 0.45f, tipZ + hl * 0.7f, 0.004f, 0.004f, komodo ? v3{0.95f, 0.8f, 0.3f} : v3{0.65f, 0.25f, 0.4f}, false);  // forked tongue
        if (!komodo) for (int i = 0; i < 12; i++) k.pair(W * 0.505f, by + bh * (0.25f - (i & 1) * 0.3f), bl * (0.9f - i * 0.16f), 0.004f, bh * 0.1f, bl * 0.05f, mixc(c2, v3{0.95f, 0.85f, 0.4f}, 0.6f), 0, false);  // yellow speckle rows
    }
    if (komodo) {
        k.box(0, hy - hh * 0.9f, hz - hl * 0.3f, hw * 0.7f, hh * 0.3f, hl * 0.7f, c1 * 0.85f);  // the heavy jowls
        for (int i = 0; i < 14; i++) { float u = ((i * 37) % 13) / 13.0f; k.pair(W * 0.505f, by + bh * (0.3f - 0.5f * ((i * 7 % 5) / 5.0f)), bl * (0.95f - 1.9f * u), 0.004f, bh * 0.12f, bh * 0.12f, mixc(c1, BLACK, 0.35f), 0, false); }  // dark pebbled blotches
    }
    if (gila) {  // black with bands of beaded pink-orange
        for (int i = 0; i < 5; i++) { float z = bl * (0.9f - i * 0.45f); k.box(0, by + bh * 0.04f, z, W * 0.51f, bh * 0.56f, bl * 0.12f, c2, 0, false); }
        k.box(0, hy, hz, hw * 1.01f, hh * 1.01f, hl * 0.4f, c2, 0, false);
    }
    if (cham) {
        k.box(0, hy + hh * 1.0f, hz - hl * 0.6f, hw * 0.4f, hh * 0.9f, hl * 0.55f, c1, -0.6f);  // the helmet casque
        for (int s = -1; s <= 1; s += 2) {  // turret eyes
            k.box(s * hw * 1.05f, hy + hh * 0.3f, hz + hl * 0.25f, hw * 0.4f, hh * 0.5f, hh * 0.5f, c1 * 1.1f);
            k.box(s * hw * 1.47f, hy + hh * 0.3f, hz + hl * 0.25f, 0.004f, hh * 0.18f, hh * 0.18f, BLACK, 0, false);
        }
        for (int i = -4; i <= 4; i++) k.box(0, by + bh * 0.62f, i * bl * 0.22f, 0.006f, bh * 0.1f, bl * 0.05f, c1 * 0.85f, 0, false);  // the back crest
        k.pair(W * 0.505f, by - bh * 0.1f, 0, 0.004f, bh * 0.1f, bl * 0.85f, c2, 0, false);  // the pale side stripe
    }
    if (sala && !olm && has("cave")) for (int i = 0; i < 6; i++) k.pair(W * 0.505f, by, bl * (0.8f - i * 0.32f), 0.004f, bh * 0.35f, 0.004f, mixc(c1, BLACK, 0.2f), 0, false);  // the rib grooves
    if (olm || has("axolotl")) for (int s2 = -1; s2 <= 1; s2 += 2) for (int g = 0; g < 3; g++)  // the red feathery gills
        k.seg(s2 * hw * 0.9f, hy, hz - hl * 0.7f, hy + hh * (1.6f - g * 1.0f), hz - hl * (1.4f + g * 0.15f), 0.006f, std::max(0.006f, hh * 0.25f), has("axolotl") ? v3{0.95f, 0.4f, 0.55f} : v3{0.9f, 0.3f, 0.3f}, false);
    if (has("gecko")) { k.pair(hw * 0.95f, hy + hh * 0.4f, hz + hl * 0.35f, hw * 0.25f, hh * 0.45f, hh * 0.45f, v3{0.85f, 0.75f, 0.3f}, 0, false); for (int i = 0; i < 5; i++) k.box(0, by + bh * 0.61f, bl * (0.8f - i * 0.4f), W * 0.33f, 0.005f, bl * 0.08f, c2, 0, false); }
    if (sala && has("giant")) k.pair(W * 0.5f, by - bh * 0.2f, 0, 0.006f, bh * 0.15f, bl * 0.9f, c1 * 0.8f, 0, false);  // skin folds
}
// lizards, crocodiles, salamanders, turtles: a low body on sprawled legs, a long tail, a raised head
void buildLow(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    const bool turtle = has("turtle") || has("tortoise"), croc = has("croc") || has("alligator") || has("caiman"), sala = has("salamander") || has("olm") || has("newt") || has("axolotl");
    const bool sea = has("sea turtle");
    float Wd = std::max(0.06f, b.wid);
    if (turtle) {
        float sh = std::max(0.06f, H * 0.55f), sl = L * 0.36f, swd = Wd * (sea ? 0.75f : 0.6f);
        float base = sea ? 0.0f : H * 0.25f;
        k.box(0, base + sh * 0.45f, 0, swd, sh * 0.45f, sl, c1);                                    // the dome
        k.box(0, base + sh * 0.95f, 0, swd * 0.72f, sh * 0.2f, sl * 0.72f, c1 * 1.1f);
        k.box(0, base + sh * 0.02f, 0, swd * 0.95f, sh * 0.06f, sl * 0.95f, c2);                    // the plastron
        for (int i = -1; i <= 1; i++) k.box(0, base + sh * 1.0f, i * sl * 0.45f, swd * 0.5f, sh * 0.16f, 0.015f, mixc(c1, BLACK, 0.4f), 0, false);
        float hs = std::max(0.04f, swd * 0.35f);
        k.seg(0, base + sh * 0.3f, sl * 0.9f, base + sh * 0.5f, sl + hs * 1.2f, hs * 0.55f, hs * 0.55f, c2);
        k.box(0, base + sh * 0.55f, sl + hs * 1.8f, hs * 0.8f, hs * 0.7f, hs * 0.9f, c2);
        k.pair(hs * 0.82f, base + sh * 0.65f, sl + hs * 2.1f, 0.008f, hs * 0.15f, hs * 0.15f, BLACK, 0, false);
        for (int i = 0; i < 4; i++) {
            float sx = (i & 1) ? 1.f : -1.f, sz = (i & 2) ? 1.f : -1.f;
            if (sea) k.box(sx * (swd + (sz > 0 ? sl * 0.4f : sl * 0.15f)), sh * 0.2f, sz * sl * 0.5f, sz > 0 ? sl * 0.45f : sl * 0.2f, 0.02f, sz > 0 ? sl * 0.22f : sl * 0.15f, c2, 0, false);  // flippers
            else k.seg(sx * swd * 0.9f, base + sh * 0.2f, sz * sl * 0.6f, 0.02f, sz * sl * 0.65f + sw * sz * 0.03f, swd * 0.22f, swd * 0.22f, c2);
        }
        k.box(0, base + sh * 0.2f, -sl - hs * 0.4f, hs * 0.3f, hs * 0.2f, hs * 0.5f, c2);
        return;
    }
    if (!croc) { buildLizard(k, b, m); return; }
    // body, low on the ground; the head raised; legs out to the sides with elbows up
    float bh = std::max(0.04f, H * (croc ? 0.45f : 0.38f)), by = H * (croc ? 0.45f : 0.6f), bl = L * (croc ? 0.22f : 0.18f);  // (lizards stand clear of the ground on their legs)
    float wig = std::sin(m.anim * 1.5f) * Wd * 0.3f;
    k.box(0, by, 0, Wd * 0.5f, bh * 0.5f, bl, c1);
    k.box(0, by - bh * 0.35f, 0, Wd * 0.42f, bh * 0.18f, bl * 0.95f, c2);
    if (croc) for (int i = -4; i <= 4; i++) k.pair(Wd * 0.25f, by + bh * 0.55f, i * bl * 0.22f, Wd * 0.08f, bh * 0.12f, bl * 0.06f, c1 * 0.75f);  // back scutes
    if (has("iguana")) for (int i = -3; i <= 4; i++) k.seg(0, by + bh * 0.45f, i * bl * 0.25f, by + bh * (1.1f - std::abs(i) * 0.08f), i * bl * 0.25f - bl * 0.1f, 0.01f, Wd * 0.05f, c2, false);  // the crest
    if (has("gila")) for (int i = 0; i < 14; i++) { float u = ((i * 37) % 13) / 13.0f, v = ((i * 17) % 7) / 7.0f; k.box(((i & 1) ? 1.f : -1.f) * Wd * (0.1f + 0.35f * v), by + bh * 0.51f, bl * (0.9f - 1.8f * u), Wd * 0.12f, 0.01f, bl * 0.12f, BLACK, 0, false); }  // beaded black blotches
    // neck and head
    float hs = std::max(0.035f, Wd * (croc ? 0.35f : 0.42f));
    float hz = bl + hs * (croc ? 0.8f : 1.4f), hy = by + (croc ? 0 : bh * 0.35f);
    if (!croc) k.seg(0, by, bl * 0.8f, hy, hz - hs * 0.6f, hs * 0.6f, hs * 0.55f, c1);
    float snl = croc ? L * 0.13f : hs * (sala ? 0.5f : 1.0f);
    k.box(0, hy, hz, hs * 0.9f, hs * 0.7f, hs, c1);
    k.box(0, hy - hs * 0.15f, hz + hs + snl * 0.5f, hs * (croc ? 0.6f : 0.65f), hs * (croc ? 0.35f : 0.45f), snl * 0.5f, c1 * 0.95f);
    k.pair(hs * 0.92f, hy + hs * 0.35f, hz + hs * 0.2f, 0.01f, hs * 0.2f, hs * 0.2f, croc ? v3{0.8f, 0.7f, 0.2f} : BLACK, 0, false);
    if (croc) for (int i = 0; i < 5; i++) k.pair(hs * 0.6f, hy - hs * 0.42f, hz + hs + snl * (0.15f + 0.18f * i), 0.01f, 0.02f, 0.012f, IVORY, 0, false);  // teeth
    if (has("axolotl")) for (int s2 = -1; s2 <= 1; s2 += 2) for (int g = 0; g < 3; g++) k.seg(s2 * hs * 0.8f, hy + hs * 0.2f, hz - hs * 0.3f, hy + hs * (0.9f - g * 0.5f), hz - hs * (1.0f + g * 0.15f), 0.008f, hs * 0.18f, v3{0.95f, 0.4f, 0.55f}, false);  // feathery gills
    if (has("gecko")) { k.pair(hs * 0.85f, hy + hs * 0.4f, hz + hs * 0.25f, hs * 0.2f, hs * 0.32f, hs * 0.32f, v3{0.85f, 0.75f, 0.3f}, 0, false); for (int i = 0; i < 5; i++) k.box(0, by + bh * 0.51f, bl * (0.8f - i * 0.4f), Wd * 0.45f, 0.01f, bl * 0.08f, c2, 0, false); }  // big eyes, banded back
    if (has("chameleon")) {  // a helmet casque, turret eyes, a crest down the back, a tail curled into a spiral
        k.box(0, hy + hs * 0.75f, hz - hs * 0.4f, hs * 0.3f, hs * 0.6f, hs * 0.7f, c1, -0.5f);
        k.pair(hs * 0.95f, hy + hs * 0.3f, hz + hs * 0.2f, hs * 0.25f, hs * 0.3f, hs * 0.3f, c1 * 1.1f, 0, false);
        k.pair(hs * 1.2f, hy + hs * 0.3f, hz + hs * 0.25f, 0.008f, hs * 0.12f, hs * 0.12f, BLACK, 0, false);
        for (int i = -3; i <= 3; i++) k.box(0, by + bh * 0.62f, i * bl * 0.25f, 0.01f, bh * 0.12f, bl * 0.06f, c2, 0, false);
        k.pair(Wd * 0.51f, by, 0, 0.008f, bh * 0.12f, bl * 0.8f, c2, 0, false);
    }
    if (has("komodo")) for (int i = 0; i < 10; i++) k.pair(Wd * 0.505f, by + bh * (0.3f - (i % 2) * 0.3f), bl * (0.8f - i * 0.17f), 0.008f, bh * 0.1f, bl * 0.06f, c1 * 0.7f, 0, false);  // pebbled hide
    if (has("monitor") || has("snake") || has("komodo")) k.seg(0, hy - hs * 0.2f, hz + hs + snl, hy - hs * 0.25f, hz + hs + snl + hs * 0.6f, 0.012f, 0.005f, v3{0.8f, 0.3f, 0.4f}, false);  // forked tongue
    if (sala && has("giant")) k.pair(Wd * 0.5f, by - bh * 0.2f, 0, 0.01f, bh * 0.15f, bl * 0.9f, c1 * 0.8f, 0, false);  // skin folds
    // tail: long, tapering, swaying
    float tl = L * (croc ? 0.45f : has("monitor") || has("iguana") ? 0.55f : 0.45f);
    k.chain(0, {{by, -bl * 0.9f}, {by * 0.6f, -bl - tl * 0.35f}, {by * 0.35f, -bl - tl * 0.7f}, {0.02f + by * 0.15f, -bl - tl}}, Wd * 0.38f, Wd * 0.12f, c1);
    (void)wig;
    // legs sprawled: upper leg out sideways, lower leg down, a splayed foot
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? 1.f : -1.f, sz = (i & 2) ? 1.f : -1.f, swing = ((i == 0 || i == 3) ? sw : -sw) * 0.15f;
        float z = sz * bl * 0.75f + swing, lw2 = std::max(0.02f, Wd * (croc ? 0.14f : 0.2f)), ex = Wd * (croc ? 0.45f : 0.8f), ey = by + bh * (croc ? 0.1f : 0.45f);
        k.box(sx * (Wd * 0.5f + ex * 0.5f), (by + ey) * 0.5f, z, ex * 0.5f, std::fabs(ey - by) * 0.5f + lw2, lw2, c1);   // upper leg, out and up to the elbow
        k.box(sx * (Wd * 0.5f + ex), ey * 0.5f, z + sz * lw2, lw2, ey * 0.5f, lw2, croc ? c1 : c1 * 0.8f);                              // lower leg, down to the ground
        for (int t = -1; t <= 1; t++) k.box(sx * (Wd * 0.5f + ex + t * lw2 * 0.9f * sx), 0.01f, z + sz * lw2 + lw2 * (1.2f + 0.6f * (1 - std::abs(t))), lw2 * 0.3f, 0.01f, lw2 * 1.1f, c1 * 0.8f, 0, false);  // splayed toes
    }
}
void buildFrog(Kit& k, const MobLook& b, const MobPose& m) {
    const float L = b.len, H = b.hgt;
    v3 c1 = b.c1, c2 = b.c2;
    float hop = std::max(0.0f, std::sin(m.anim)) * H * 0.4f, Wd = std::max(0.08f, L * 0.55f);
    k.box(0, H * 0.45f + hop, -L * 0.05f, Wd * 0.5f, H * 0.32f, L * 0.3f, c1, -0.35f);         // squat body, nose up
    k.box(0, H * 0.32f + hop, L * 0.05f, Wd * 0.42f, H * 0.2f, L * 0.25f, c2, -0.35f);
    k.box(0, H * 0.62f + hop, L * 0.28f, Wd * 0.48f, H * 0.2f, L * 0.16f, c1);                  // wide flat head
    k.box(0, H * 0.5f + hop, L * 0.34f, Wd * 0.44f, H * 0.08f, L * 0.12f, c2, 0, false);        // throat
    k.pair(Wd * 0.32f, H * 0.85f + hop, L * 0.3f, Wd * 0.13f, Wd * 0.13f, Wd * 0.13f, mixc(c1, v3{0.9f, 0.8f, 0.2f}, 0.4f));  // bulging eyes
    k.pair(Wd * 0.36f, H * 0.88f + hop, L * 0.35f, Wd * 0.06f, Wd * 0.06f, 0.01f, BLACK, 0, false);
    // folded hind legs: thigh, shin, long foot; little forelegs
    k.pair(Wd * 0.58f, H * 0.28f + hop * 0.5f, -L * 0.2f, Wd * 0.16f, H * 0.18f, L * 0.22f, c1);
    k.pair(Wd * 0.68f, H * 0.1f, -L * 0.05f, Wd * 0.12f, H * 0.1f, L * 0.2f, c1);
    k.pair(Wd * 0.72f, 0.01f, L * 0.12f, Wd * 0.18f, 0.01f, L * 0.13f, c2, 0, false);
    k.segPair(Wd * 0.4f, H * 0.35f + hop, L * 0.25f, 0.01f, L * 0.38f, Wd * 0.08f, Wd * 0.08f, c1);
    if (hasw(b.name, "dart")) for (int i = 0; i < 5; i++) k.pair(Wd * 0.505f, H * 0.5f + hop, -L * 0.25f + i * L * 0.12f, 0.005f, H * 0.12f, L * 0.035f, BLACK, 0, false);
}
// fish, sharks, rays, eels, seahorses, anglerfish; dolphins, whales, manatees and seals (centred on the body)
void buildSwimmer(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt;
    v3 c1 = b.c1, c2 = b.c2;
    float wig = std::sin(m.t * 6) * 0.25f;
    if (b.mp == MP_RAY) {  // a flat diamond that ripples: the head and eyes raised at the front, wings tapering to points, a pale
        // underside showing at the edges, a whip tail with a sting
        float span = L * 0.9f, th = std::max(0.025f, H * 0.35f), chord = L * 0.42f;
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 5; i++) {
            float u = (i + 0.5f) / 5.0f, x = s * span * u * 0.95f, flap = std::sin(m.t * 3 - u * 2.0f) * span * 0.12f * u;
            float c = chord * (1.0f - u * 0.85f), zc = chord * 0.15f * (1 - u) - chord * 0.1f * u;
            k.box(x, flap, zc, span * 0.1f, th * (1 - u * 0.6f), c, c1);
            k.box(x, flap - th * (1 - u * 0.6f) - 0.004f, zc, span * 0.1f, 0.004f, c * 0.95f, c2, 0, false);
        }
        k.box(0, th * 0.4f, 0, span * 0.12f, th * 1.3f, chord * 0.95f, c1);                     // the raised body
        k.box(0, th * 0.6f, chord * 0.9f, span * 0.09f, th * 0.9f, chord * 0.2f, c1 * 0.95f);    // the head
        k.pair(span * 0.07f, th * 1.55f, chord * 0.75f, span * 0.035f, th * 0.3f, span * 0.035f, v3{0.85f, 0.75f, 0.35f}, 0, false);  // eyes on top
        k.pair(span * 0.07f, th * 1.85f, chord * 0.75f, span * 0.02f, 0.006f, span * 0.02f, BLACK, 0, false);
        k.pair(span * 0.07f, th * 1.5f, chord * 0.5f, span * 0.025f, 0.006f, span * 0.03f, BLACK, 0, false);  // spiracles
        k.seg(0, th * 0.3f, -chord * 0.9f, th * 0.2f, -L * 0.95f, 0.012f, 0.012f, c1 * 0.8f, false);
        k.seg(0, th * 0.5f, -L * 0.55f, th * 0.9f, -L * 0.62f, 0.006f, 0.006f, IVORY, false);   // the sting
        return;
    }
    if (has("seahorse")) {  // upright: a curled tail, a horse-like head bent forward, a snout tube
        float s = std::max(0.08f, L);
        k.chain(0, {{s * 0.25f, 0}, {-s * 0.1f, 0.0f}, {-s * 0.35f, -s * 0.05f}, {-s * 0.45f, s * 0.05f}, {-s * 0.38f, s * 0.12f}}, s * 0.09f, s * 0.04f, c1);
        k.seg(0, s * 0.05f, 0, s * 0.3f, s * 0.04f, s * 0.12f, s * 0.12f, c1);
        k.box(0, s * 0.4f, s * 0.08f, s * 0.08f, s * 0.09f, s * 0.1f, c1);
        k.seg(0, s * 0.38f, s * 0.15f, s * 0.33f, s * 0.35f, s * 0.035f, s * 0.035f, c1);
        k.box(0, s * 0.5f, s * 0.02f, s * 0.04f, s * 0.05f, s * 0.04f, c2);
        k.box(0, s * 0.1f, -s * 0.12f, 0.01f, s * 0.1f, s * 0.05f, c2, 0, false);  // dorsal fin
        k.pair(s * 0.08f, s * 0.42f, s * 0.12f, 0.005f, 0.015f, 0.015f, BLACK, 0, false);
        return;
    }
    if (b.mp == MP_EEL) {
        int nseg = 8;
        for (int i = 0; i < nseg; i++) { float z = L * (0.45f - i / (float)nseg * 0.9f), x = std::sin(m.t * 4 + i * 0.8f) * H * 0.6f; k.box(x, 0, z, H * 0.4f, H * (0.5f - i * 0.03f), L / nseg * 0.6f, i == 0 ? c2 : c1); }
        k.box(0, H * 0.25f, L * 0.48f, H * 0.42f, H * 0.3f, L * 0.06f, c1);
        k.pair(H * 0.42f, H * 0.2f, L * 0.47f, 0.005f, 0.02f, 0.02f, has("magma") ? v3{1, 0.6f, 0.1f} : BLACK, 0, false);
        k.box(0, H * 0.55f, 0, 0.01f, H * 0.15f, L * 0.4f, c1 * 0.8f, 0, false);
        if (has("magma")) { k.box(0, -H * 0.15f, L * 0.5f, H * 0.35f, H * 0.1f, L * 0.06f, c1 * 0.8f, 0.3f); for (int t = 0; t < 4; t++) k.pair(H * 0.3f, H * 0.05f, L * (0.49f + t * 0.015f), 0.006f, H * 0.12f, 0.006f, IVORY, 0, false); for (int i = 0; i < nseg; i++) { float z = L * (0.45f - i / (float)nseg * 0.9f), x = std::sin(m.t * 4 + i * 0.8f) * H * 0.6f; k.seg(x, H * 0.6f, z, H * 1.1f, z - L * 0.04f, 0.01f, L / nseg * 0.25f, v3{1.0f, 0.55f, 0.1f}, false); } }  // open fanged jaw, a fin of flame
        if (has("magma")) for (int i = 1; i < nseg; i++) { float z = L * (0.45f - i / (float)nseg * 0.9f), x = std::sin(m.t * 4 + i * 0.8f) * H * 0.6f; k.box(x, H * 0.1f, z, H * 0.42f, H * 0.08f, L / nseg * 0.5f, v3{1.0f, 0.5f, 0.05f}, 0, false); k.box(x, H * 0.5f, z, H * 0.15f, H * 0.12f, L / nseg * 0.3f, v3{1.0f, 0.7f, 0.2f}, 0, false); }  // the glowing seams
        return;
    }
    if (b.mp == MP_SEAL) {  // a fat tapered body, flippers, a round head; tusks on walruses
        float r = H * 0.5f;
        k.box(0, 0, 0, r * 1.0f, r, L * 0.28f, c1);
        k.box(0, -r * 0.1f, -L * 0.3f, r * 0.7f, r * 0.7f, L * 0.12f, c1);
        k.box(0, -r * 0.3f, -L * 0.45f, r * 0.9f, r * 0.12f, L * 0.08f, c1 * 0.8f);  // hind flippers
        k.pair(r * 1.05f, -r * 0.6f, L * 0.12f, r * 0.35f, r * 0.08f, L * 0.08f, c1 * 0.85f);
        float hs = r * 0.75f;
        k.box(0, r * 0.4f, L * 0.3f + hs * 0.5f, hs, hs, hs, c1);
        k.box(0, r * 0.25f, L * 0.3f + hs * 1.6f, hs * 0.7f, hs * 0.55f, hs * 0.45f, c2);
        k.pair(hs * 0.5f, r * 0.65f, L * 0.3f + hs * 1.45f, 0.02f, hs * 0.18f, 0.02f, BLACK, 0, false);
        if (has("walrus")) { k.segPair(hs * 0.35f, r * 0.0f, L * 0.3f + hs * 1.8f, -r * 1.4f, L * 0.3f + hs * 2.0f, 0.035f, 0.035f, IVORY, false); k.box(0, r * 0.15f, L * 0.3f + hs * 2.0f, hs * 0.7f, hs * 0.3f, 0.02f, mixc(c2, WHITE, 0.3f), 0, false); }
        return;
    }
    if (has("manatee")) {  // a fat grey sausage tapering to a big round paddle; a small head with a heavy drooping bristly muzzle; two flippers
        float r = std::max(0.1f, H * 0.5f), w = std::max(r, b.wid * 0.5f);
        k.box(0, 0, L * 0.05f, w, r, L * 0.2f, c1);
        k.box(0, -r * 0.05f, -L * 0.15f, w * 0.85f, r * 0.85f, L * 0.1f, c1);
        k.box(0, -r * 0.1f, -L * 0.28f, w * 0.6f, r * 0.6f, L * 0.06f, c1);
        k.box(0, -r * 0.1f, -L * 0.42f, w * 1.1f, r * 0.12f, L * 0.1f, c1 * 0.95f);                          // the round paddle tail
        k.box(0, -r * 0.1f, -L * 0.42f, w * 0.8f, r * 0.12f, L * 0.13f, c1 * 0.95f);
        for (int i = 0; i < 5; i++) k.box(0, r * 0.2f, L * (0.2f - i * 0.08f), w * 1.01f, r * 0.02f, 0.008f, c1 * 0.75f, 0, false);  // skin wrinkles
        k.box(0, -r * 0.15f, L * 0.3f, w * 0.6f, r * 0.6f, L * 0.06f, c1);                                   // the head
        k.box(0, -r * 0.4f, L * 0.39f, w * 0.5f, r * 0.45f, L * 0.05f, mixc(c1, c2, 0.4f), 0.3f);            // the drooping muzzle
        for (int i = 0; i < 6; i++) k.box(((i % 3) - 1) * w * 0.2f, -r * (0.3f + 0.15f * (i / 3)), L * 0.44f, 0.006f, 0.006f, 0.02f, IVORY, 0, false);  // bristles
        k.pair(w * 0.45f, -r * 0.05f, L * 0.33f, 0.01f, r * 0.08f, r * 0.08f, BLACK, 0, false);
        k.pair(w * 1.1f, -r * 0.5f, L * 0.18f, w * 0.35f, r * 0.08f, L * 0.06f, c1 * 0.9f, 0.4f);           // flippers
        return;
    }
    if (b.mp == MP_WHALE || b.mp == MP_DOLPHIN) {
        const bool manatee = has("manatee");
        float r = std::max(0.1f, H * 0.5f), bl = L * 0.42f;
        k.box(0, 0, 0, b.wid * (manatee ? 0.55f : 0.45f), r, bl * 0.7f, c1);
        k.box(0, -r * 0.05f, bl * 0.75f, b.wid * 0.4f, r * 0.85f, bl * 0.25f, c1);                        // the head
        k.box(0, -r * 0.55f, bl * 0.2f, b.wid * 0.38f, r * 0.45f, bl * 0.75f, c2);                        // pale underside
        k.seg(0, -r * 0.05f, -bl * 0.6f, r * 0.1f, -bl * 1.15f, b.wid * 0.22f, r * 0.45f, c1);            // the tail stock
        if (manatee) k.box(0, r * 0.1f, -bl * 1.25f, b.wid * 0.55f, r * 0.1f, bl * 0.2f, c1);           // a round paddle
        else k.box(0, r * 0.1f + wig * r, -bl * 1.2f, b.wid * 0.8f, r * 0.08f, bl * 0.12f, c1);          // flukes
        if (has("dolphin") || has("orca")) { k.box(0, r * 1.1f, -bl * 0.05f, 0.03f, r * (has("orca") ? 0.9f : 0.45f), bl * 0.12f, c1, 0.3f); k.box(0, -r * 0.1f, bl * 1.1f, b.wid * 0.15f, r * 0.15f, bl * 0.15f, c1); }  // dorsal fin, beak
        if (has("orca")) { k.pair(b.wid * 0.46f, r * 0.3f, bl * 0.75f, 0.01f, r * 0.2f, bl * 0.1f, WHITE, 0, false); k.box(0, -r * 0.5f, bl * 0.4f, b.wid * 0.46f, r * 0.5f, bl * 0.6f, WHITE, 0, false); }
        if (has("narwhal")) k.seg(0, r * 0.1f, bl * 1.0f, r * 0.2f, bl * 1.0f + L * 0.35f, 0.04f, 0.04f, IVORY, false);
        if (manatee) { k.box(0, -r * 0.1f, bl * 1.05f, b.wid * 0.3f, r * 0.55f, bl * 0.1f, c1 * 0.9f); k.pair(b.wid * 0.25f, r * 0.15f, bl * 1.0f, 0.01f, 0.02f, 0.02f, BLACK, 0, false); }
        else k.pair(b.wid * 0.41f, r * 0.05f, bl * 0.85f, 0.01f, r * 0.08f, r * 0.08f, BLACK, 0, false);
        k.pair(b.wid * 0.55f, -r * 0.5f, bl * 0.5f, b.wid * 0.25f, r * 0.06f, bl * 0.12f, c1);           // pectoral fins
        return;
    }
    // fish and sharks: a deep or slim body, a tail fin, a dorsal fin, fins at the sides
    const bool shark = b.mp == MP_SHARK, angler = has("angler"), deep = has("reef") || has("clownfish") || has("piranha");
    float bh = std::max(0.04f, H * 0.5f), bw = std::max(0.03f, b.wid * (deep ? 0.25f : 0.35f)), bl = L * 0.4f;
    // a body that tapers to a narrow tail stock behind the deepest point
    k.box(0, 0, bl * 0.2f, bw, bh, bl * 0.65f, c1);
    k.box(0, -bh * 0.05f, -bl * 0.55f, bw * 0.78f, bh * 0.72f, bl * 0.3f, c1);
    k.box(0, -bh * 0.05f, -bl * 0.92f, bw * 0.5f, bh * 0.4f, bl * 0.14f, c1 * 0.95f);
    k.box(0, -bh * 0.5f, bl * 0.2f, bw * 0.92f, bh * 0.45f, bl * 0.6f, c2);
    k.box(0, bh * 0.0f, bl * 0.95f, bw * 0.8f, bh * 0.72f, bl * 0.18f, c1);  // the head
    k.box(0, -bh * 0.1f, bl * 1.15f, bw * 0.55f, bh * 0.45f, bl * 0.06f, c1 * 0.92f);  // the snout
    k.pair(bw * 0.82f, bh * 0.3f, bl * 1.0f, 0.008f, bh * 0.15f, bh * 0.15f, angler ? v3{0.9f, 0.9f, 0.7f} : BLACK, 0, false);
    float tf = shark ? bh * 1.4f : bh * 1.1f;
    k.box(wig * bw, shark ? bh * 0.4f : 0, -bl * 1.15f, 0.015f, tf * 0.5f, bl * 0.12f, c1 * 0.9f, shark ? -0.4f : 0, false);  // tail stock
    if (shark) k.box(wig * bw * 1.5f, bh * 0.6f, -bl * 1.3f, 0.015f, tf, bl * 0.08f, c1 * 0.85f, -0.5f, false);  // tail fin
    else { k.box(wig * bw * 1.5f, tf * 0.45f, -bl * 1.2f, 0.012f, tf * 0.55f, bl * 0.07f, c1 * 0.85f, -0.75f, false); k.box(wig * bw * 1.5f, -tf * 0.45f, -bl * 1.2f, 0.012f, tf * 0.55f, bl * 0.07f, c1 * 0.85f, 0.75f, false); }  // the forked tail fin
    k.box(0, bh * (shark ? 1.4f : 1.15f), shark ? 0 : -bl * 0.1f, 0.015f, bh * (shark ? 0.5f : 0.3f), bl * (shark ? 0.2f : 0.45f), c1 * 0.85f, shark ? 0.3f : 0, false);  // dorsal fin
    k.pair(bw * 1.2f, -bh * 0.4f, bl * 0.5f, bw * 0.4f, 0.01f, bl * 0.15f, c1 * 0.85f, 0, false);  // pectoral fins
    if (deep) k.box(0, -bh * 1.15f, -bl * 0.2f, 0.015f, bh * 0.25f, bl * 0.35f, c1 * 0.85f, 0, false);
    if (has("clownfish")) for (int i = -1; i <= 1; i++) k.box(0, 0, i * bl * 0.55f + bl * 0.2f, bw * 1.02f, bh * 1.01f, bl * 0.08f, WHITE, 0, false);
    if (has("piranha")) {  // red belly, a jutting lower jaw full of triangle teeth
        k.box(0, -bh * 0.55f, bl * 0.2f, bw * 1.02f, bh * 0.45f, bl * 0.75f, v3{0.85f, 0.2f, 0.12f});
        k.box(0, -bh * 0.45f, bl * 1.22f, bw * 0.7f, bh * 0.25f, bl * 0.12f, c1 * 0.9f);
        for (int i = 0; i < 4; i++) k.box(((i & 1) ? 1.f : -1.f) * bw * 0.25f * (1 + i / 2), -bh * 0.18f, bl * 1.3f, bw * 0.08f, bh * 0.12f, 0.008f, WHITE, 0, false);
    }
    if (shark) { k.box(0, -bh * 0.1f, bl * 1.3f, bw * 0.6f, bh * 0.55f, bl * 0.2f, c1); for (int i = 0; i < 4; i++) k.pair(bw * 1.01f, 0, bl * (0.65f + i * 0.08f), 0.005f, bh * 0.4f, 0.01f, c1 * 0.6f, 0, false); }
    if (angler) { k.chain(0, {{bh * 1.0f, bl * 0.9f}, {bh * 2.0f, bl * 1.2f}, {bh * 1.8f, bl * 1.6f}}, 0.012f, 0.01f, c1, 0.012f); k.box(0, bh * 1.6f, bl * 1.65f, 0.04f, 0.04f, 0.04f, v3{0.6f, 1.0f, 0.9f}, 0, false); for (int i = 0; i < 6; i++) k.pair(bw * 0.4f + (i % 3) * 0.02f, -bh * 0.25f + (i / 3) * bh * 0.5f, bl * 1.22f, 0.006f, 0.025f, 0.006f, WHITE, 0, false); k.box(0, -bh * 0.05f, bl * 1.15f, bw * 0.9f, bh * 0.85f, bl * 0.12f, c1 * 0.8f); }
    if (has("hammerhead")) { float hw = std::max(bw * 2.6f, bl * 0.35f); k.box(0, bh * 0.05f, bl * 1.32f, hw, bh * 0.22f, bl * 0.1f, c1); k.pair(hw * 0.98f, bh * 0.1f, bl * 1.32f, 0.01f, bh * 0.15f, bh * 0.12f, BLACK, 0, false); }
    if (has("tiger shark")) for (int i = 0; i < 6; i++) k.box(0, bh * 0.55f, bl * (0.8f - i * 0.3f), bw * 1.01f, bh * 0.45f, bl * 0.04f, c1 * 0.6f, 0, false);
    if (has("whale shark")) { for (int i = 0; i < 16; i++) k.pair(bw * 1.005f, bh * (0.6f - (i % 4) * 0.35f), bl * (0.9f - (i / 4) * 0.45f) + (i % 2) * bl * 0.12f, 0.01f, bh * 0.07f, bh * 0.07f, WHITE, 0, false); for (int i = 0; i < 18; i++) k.box(((i % 3) - 1) * bw * 0.6f, bh * 1.005f, bl * (0.9f - (i / 3) * 0.33f) + (i % 2) * bl * 0.1f, bw * 0.08f, 0.01f, bw * 0.08f, WHITE, 0, false); k.box(0, -bh * 0.05f, bl * 1.3f, bw * 0.95f, bh * 0.45f, bl * 0.12f, c1); k.box(0, -bh * 0.2f, bl * 1.42f, bw * 0.7f, bh * 0.08f, 0.01f, BLACK, 0, false); }
    if (has("swordfish")) { k.box(0, bh * 0.1f, bl * 1.2f + L * 0.17f, std::max(0.012f, bw * 0.12f), std::max(0.012f, bh * 0.08f), L * 0.17f, c1 * 0.8f, 0, false); k.box(0, bh * 1.5f, bl * 0.55f, 0.015f, bh * 0.55f, bl * 0.18f, c1 * 0.85f, 0.2f, false); }
    if (has("gar")) { k.box(0, bh * 0.0f, bl * 1.2f + L * 0.1f, bw * 0.3f, bh * 0.2f, L * 0.1f, c1, 0, false); for (int i = 0; i < 4; i++) k.pair(bw * 0.31f, -bh * 0.1f, bl * 1.25f + i * L * 0.05f, 0.004f, 0.01f, 0.005f, WHITE, 0, false); }
    if (has("barracuda")) { k.box(0, -bh * 0.15f, bl * 1.22f, bw * 0.5f, bh * 0.25f, bl * 0.12f, c1); k.pair(bw * 0.51f, -bh * 0.1f, bl * 1.25f, 0.004f, 0.01f, 0.006f, WHITE, 0, false); for (int i = 0; i < 6; i++) k.box(0, bh * 0.4f, bl * (0.7f - i * 0.3f), bw * 1.01f, bh * 0.3f, bl * 0.04f, c1 * 0.65f, 0, false); }
    if (has("lionfish")) { for (int i = 0; i < 4; i++) k.box(0, 0, bl * (0.8f - i * 0.5f), bw * 1.02f, bh * 1.01f, bl * 0.06f, WHITE, 0, false); for (int i = 0; i < 7; i++) k.box(0, bh * 1.6f, bl * (0.7f - i * 0.25f), 0.01f, bh * 0.7f, 0.01f, c1 * 0.9f, -0.3f, false); for (int i = 0; i < 4; i++) k.pair(bw * 1.4f + i * bw * 0.25f, -bh * 0.3f - i * bh * 0.2f, bl * 0.4f, bw * 0.25f, 0.01f, bl * 0.25f, mixc(c1, WHITE, 0.4f), 0, false); }
    if (has("arapaima")) {  // red-edged scales toward the tail, a red tail, a flat bony head
        for (int i = 0; i < 12; i++) k.pair(bw * 1.01f, bh * (0.5f - (i % 3) * 0.45f), -bl * (0.1f + (i / 3) * 0.22f), 0.008f, bh * 0.12f, bl * 0.06f, v3{0.8f, 0.2f, 0.15f}, 0, false);
        k.box(wig * bw * 1.5f, 0, -bl * 1.3f, 0.017f, bh * 1.15f, bl * 0.09f, v3{0.75f, 0.2f, 0.12f}, 0, false);
        k.box(0, bh * 0.35f, bl * 1.1f, bw * 0.85f, bh * 0.35f, bl * 0.25f, mixc(c1, BLACK, 0.2f));
    }
    if (has("blind")) k.pair(bw * 0.83f, bh * 0.3f, bl * 1.0f, 0.008f, bh * 0.15f, bh * 0.15f, mixc(c1, WHITE, 0.4f), 0, false);  // skin grown over the eyes
    // v70 fish
    if (has("salmon")) {  // a red spawning flush along the side, a hooked jaw (kype), black spots on the back
        k.pair(bw * 1.01f, -bh * 0.1f, 0, 0.008f, bh * 0.45f, bl * 0.85f, v3{0.85f, 0.3f, 0.25f}, 0, false);
        k.box(0, -bh * 0.35f, bl * 1.24f, bw * 0.5f, bh * 0.2f, bl * 0.08f, c1 * 0.8f, 0.5f);
        for (int i = 0; i < 6; i++) k.box(((i & 1) ? 0.5f : -0.5f) * bw, bh * 1.005f, bl * (0.7f - i * 0.28f), bw * 0.12f, 0.01f, bw * 0.12f, BLACK, 0, false);
    }
    if (has("trout")) {  // a pink stripe along the side and dark and red spots
        k.pair(bw * 1.01f, 0, 0, 0.008f, bh * 0.18f, bl * 0.9f, v3{0.9f, 0.5f, 0.55f}, 0, false);
        for (int i = 0; i < 12; i++) k.pair(bw * 1.015f, bh * (0.55f - (i % 3) * 0.5f), bl * (0.8f - (i / 3) * 0.45f) + (i % 2) * bl * 0.1f, 0.008f, bh * 0.08f, bh * 0.08f, (i % 4) ? BLACK : v3{0.85f, 0.2f, 0.15f}, 0, false);
    }
    if (has("carp")) {  // big golden scales, mouth barbels
        for (int i = 0; i < 12; i++) k.pair(bw * 1.01f, bh * (0.5f - (i % 3) * 0.45f), bl * (0.8f - (i / 3) * 0.5f), 0.008f, bh * 0.18f, bl * 0.1f, mixc(c1, c2, 0.5f), 0, false);
        k.segPair(bw * 0.3f, -bh * 0.3f, bl * 1.2f, -bh * 0.7f, bl * 1.35f, 0.008f, 0.008f, c2, false);
    }
    if (has("catfish")) {  // a broad flat head with long whiskers
        k.box(0, -bh * 0.1f, bl * 1.05f, bw * 1.3f, bh * 0.55f, bl * 0.25f, c1);
        k.segPair(bw * 0.9f, -bh * 0.1f, bl * 1.25f, -bh * 0.4f, bl * 1.25f + L * 0.25f, 0.008f, 0.006f, c1 * 0.7f, false);
        k.segPair(bw * 0.5f, -bh * 0.5f, bl * 1.25f, -bh * 1.2f, bl * 1.3f + L * 0.1f, 0.006f, 0.005f, c1 * 0.7f, false);
    }
    if (has("pike")) {  // a duck-bill snout, pale bars, the dorsal fin set far back
        k.box(0, 0, bl * 1.2f + L * 0.07f, bw * 0.45f, bh * 0.3f, L * 0.08f, c1);
        for (int i = 0; i < 10; i++) k.pair(bw * 1.01f, bh * (0.4f - (i % 2) * 0.5f), bl * (0.8f - (i / 2) * 0.38f), 0.008f, bh * 0.12f, bl * 0.06f, c2, 0, false);
        k.box(0, bh * 1.2f, -bl * 0.85f, 0.015f, bh * 0.35f, bl * 0.15f, c1 * 0.85f, 0, false);
    }
    if (has("perch")) {  // dark vertical bars, a spiny dorsal fin, orange-red lower fins
        for (int i = 0; i < 6; i++) k.box(0, bh * 0.3f, bl * (0.7f - i * 0.3f), bw * 1.01f, bh * 0.7f, bl * 0.05f, c1 * 0.5f, 0, false);
        for (int i = 0; i < 5; i++) k.box(0, bh * 1.45f, bl * (0.4f - i * 0.12f), 0.008f, bh * 0.4f, 0.008f, c1 * 0.6f, 0, false);
        k.pair(bw * 0.5f, -bh * 1.1f, bl * 0.4f, 0.01f, bh * 0.3f, bl * 0.12f, v3{0.95f, 0.35f, 0.1f}, 0, false);
    }
    if (has("cod")) {  // speckles, a pale lateral line, a chin barbel, three dorsal fins
        for (int i = 0; i < 14; i++) k.pair(bw * 1.01f, bh * (0.6f - (i % 3) * 0.3f), bl * (0.9f - (i / 3) * 0.4f) + (i % 2) * bl * 0.08f, 0.008f, bh * 0.07f, bh * 0.07f, c1 * 0.6f, 0, false);
        k.pair(bw * 1.012f, -bh * 0.05f, 0, 0.006f, 0.01f, bl * 0.95f, WHITE, 0, false);
        k.seg(0, -bh * 0.6f, bl * 1.15f, -bh * 1.0f, bl * 1.15f, 0.008f, 0.008f, c2, false);
        for (int i = 0; i < 3; i++) k.box(0, bh * 1.15f, bl * (0.4f - i * 0.5f), 0.012f, bh * 0.25f, bl * 0.15f, c1 * 0.85f, 0, false);
    }
    if (has("herring")) {  // bright silver sides, a blue-green back
        k.pair(bw * 1.01f, -bh * 0.2f, 0, 0.008f, bh * 0.55f, bl * 0.9f, v3{0.88f, 0.9f, 0.94f}, 0, false);
        k.box(0, bh * 0.75f, 0, bw * 1.01f, bh * 0.25f, bl * 0.95f, v3{0.25f, 0.45f, 0.5f}, 0, false);
    }
    if (has("sturgeon")) {  // rows of bony scutes, a long pointed snout with barbels, a shark-like tail
        k.box(0, -bh * 0.1f, bl * 1.2f + L * 0.06f, bw * 0.4f, bh * 0.25f, L * 0.08f, c1, 0.15f);
        for (int i = 0; i < 8; i++) { k.box(0, bh * 1.1f, bl * (0.8f - i * 0.25f), bw * 0.2f, bh * 0.15f, bl * 0.05f, c2, 0, false); k.pair(bw * 1.05f, 0, bl * (0.8f - i * 0.25f), bw * 0.15f, bh * 0.12f, bl * 0.05f, c2, 0, false); }
        k.segPair(bw * 0.2f, -bh * 0.4f, bl * 1.25f, -bh * 0.9f, bl * 1.25f, 0.006f, 0.006f, c2, false);
        k.box(wig * bw * 1.5f, bh * 0.6f, -bl * 1.3f, 0.015f, bh * 0.8f, bl * 0.08f, c1 * 0.85f, -0.5f, false);
    }
}
// octopuses and squid: a mantle and eight arms; jellyfish: a bell and trailing tentacles (resting on the bed)
void buildCephalopod(Kit& k, const MobLook& b, const MobPose& m) {
    const float L = b.len, H = b.hgt;
    v3 c1 = b.c1, c2 = b.c2;
    if (b.mp == MP_JELLY) {
        float r = std::max(0.08f, L * 0.4f), pulse = 1 + std::sin(m.t * 2.5f) * 0.1f;
        if (hasw(b.name, "box")) {  // a clear cube with a long tentacle bundle at each corner
            k.box(0, H * 0.8f, 0, r * 0.8f * pulse, r * 0.75f, r * 0.8f * pulse, c1);
            for (int i = 0; i < 4; i++) { float x = ((i & 1) ? 1.f : -1.f) * r * 0.75f, z = ((i & 2) ? 1.f : -1.f) * r * 0.75f; for (int j = 0; j < 3; j++) k.seg(x + j * 0.01f, H * 0.8f - r * 0.7f, z, -H * 0.9f, z + std::sin(m.t + i + j) * 0.05f, 0.006f, 0.006f, c2, false); }
            return;
        }
        if (hasw(b.name, "man o' war")) {  // a blue gas float with a crest, long blue tentacles trailing far below
            k.box(0, H * 1.1f, 0, r * 0.45f, r * 0.4f, r * 1.0f, mixc(c1, WHITE, 0.2f), 0.2f);
            k.box(0, H * 1.1f + r * 0.45f, 0, 0.01f, r * 0.2f, r * 0.8f, mixc(c2, v3{0.9f, 0.4f, 0.7f}, 0.4f), 0.2f, false);
            for (int i = 0; i < 6; i++) k.seg((i - 2.5f) * r * 0.12f, H * 0.9f, (i % 3 - 1) * r * 0.3f, -H * 1.6f, (i % 3 - 1) * r * 0.3f + std::sin(m.t + i) * 0.05f, 0.007f, 0.007f, c1 * 0.8f, false);
            return;
        }
        k.box(0, H * 0.75f, 0, r * pulse, r * 0.5f, r * pulse, c1);
        k.box(0, H * 0.75f + r * 0.45f, 0, r * 0.7f * pulse, r * 0.2f, r * 0.7f * pulse, mixc(c1, WHITE, 0.3f));
        for (int i = 0; i < 8; i++) { float a = i * 0.785f, x = std::cos(a) * r * 0.75f, z = std::sin(a) * r * 0.75f; k.seg(x, H * 0.7f, z, H * 0.05f + 0.02f * (i & 1), z + std::sin(m.t + i) * 0.04f, 0.008f, 0.008f, c2, false); }
        k.box(0, H * 0.45f, 0, r * 0.25f, H * 0.2f, r * 0.25f, c2);  // the oral arms
        return;
    }
    const bool squid = hasw(b.name, "squid");
    float r = std::max(std::max(0.06f, H * 0.5f), L * (squid ? 0.09f : 0.06f));
    if (squid) {  // a long mantle with side fins pointing back; arms and two long tentacles ahead
        float ml = L * 0.32f;
        k.box(0, r, -ml * 0.3f, r * 0.75f, r * 0.75f, ml, c1);
        k.box(0, r, -ml * 1.15f, r * 1.9f, r * 0.1f, ml * 0.3f, c1 * 0.9f); k.box(0, r, -ml * 1.4f, r * 1.0f, r * 0.1f, ml * 0.15f, c1 * 0.9f);  // the arrow fins
        k.box(0, r, ml * 0.8f, r * 0.6f, r * 0.6f, ml * 0.15f, c2);
        k.pair(r * 0.62f, r * 1.1f, ml * 0.8f, 0.01f, r * 0.25f, r * 0.25f, BLACK, 0, false);
        for (int i = 0; i < 8; i++) { float a = i * 0.785f; k.seg(std::cos(a) * r * 0.35f, r + std::sin(a) * r * 0.35f, ml, r + std::sin(a) * r * 0.5f, ml + L * 0.3f, r * 0.12f, r * 0.12f, c1 * 0.95f); }
        k.segPair(r * 0.2f, r, ml, r * 0.8f, ml + L * 0.55f, r * 0.08f, r * 0.08f, c1 * 0.9f);
        return;
    }
    // octopus: a bulbous head-mantle raised behind, eyes, eight curling arms spread on the bed
    k.box(0, r * 1.3f, -r * 0.3f, r * 0.85f, r * 1.0f, r * 0.95f, c1, 0.4f);
    k.box(0, r * 0.55f, r * 0.2f, r * 0.7f, r * 0.45f, r * 0.6f, c1);
    k.pair(r * 0.62f, r * 0.85f, r * 0.55f, r * 0.15f, r * 0.18f, r * 0.15f, mixc(c2, WHITE, 0.5f));
    k.pair(r * 0.7f, r * 0.85f, r * 0.62f, 0.01f, r * 0.08f, r * 0.12f, BLACK, 0, false);
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785f + 0.39f, ca = std::cos(a), sa = std::sin(a), w = std::sin(m.t * 2 + i) * 0.15f;
        float l1 = L * 0.3f, l2 = L * 0.55f;
        // out along the bed (in 3 steps), curling at the tip
        k.box(ca * l1 * 0.5f, r * 0.2f, r * 0.2f + sa * l1 * 0.5f, std::fabs(ca) * l1 * 0.5f + r * 0.18f, r * 0.15f, std::fabs(sa) * l1 * 0.5f + r * 0.18f, c1);
        k.box(ca * (l1 + (l2 - l1) * 0.5f), r * 0.1f, r * 0.2f + sa * (l1 + (l2 - l1) * 0.5f), std::fabs(ca) * (l2 - l1) * 0.5f + r * 0.1f, r * 0.1f, std::fabs(sa) * (l2 - l1) * 0.5f + r * 0.1f, c1 * 0.95f);
        k.box(ca * l2 + w * sa, r * 0.25f, r * 0.2f + sa * l2 - w * ca, r * 0.1f, r * 0.18f, r * 0.1f, c2);
    }
}
// crabs, lobsters, shrimp
void buildCrab(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    const float L = b.len, H = b.hgt, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    const bool lob = hasw(n, "lobster"), shrimp = hasw(n, "shrimp");
    float Wd = std::max(0.06f, b.wid);
    if (shrimp) {  // a slim arched body of overlapping segments, a fan tail, a saw rostrum, whip antennae, a fringe of legs
        float R = L * 0.42f, cy = H * 0.15f, r0 = std::max(0.015f, L * 0.085f);
        const int N = 7;
        v3 pts[N + 1];
        for (int i = 0; i <= N; i++) { float a = 0.35f + 2.55f * i / N; pts[i] = v3{0, cy + R * std::sin(a) * 0.55f, R * std::cos(a) * 0.9f}; }  // (head at the front end, the tail curving down behind)
        v3 tint = mixc(c1, WHITE, 0.15f);
        for (int i = 0; i < N; i++) { float w = r0 * (i < 2 ? 1.1f : 1.0f - (i - 2) * 0.1f); k.bar3(pts[i], pts[i + 1], w * 0.85f, w, (i & 1) ? c1 : tint, true); }
        v3 head = pts[0], tail = pts[N];
        k.bar3(tail, tail + v3{0, -L * 0.02f, L * 0.04f}, r0 * 1.4f, 0.006f, c1 * 0.9f);  // the tail fan
        k.box(tail.x, tail.y, tail.z, r0 * 1.5f, 0.006f, r0 * 0.6f, c2, 0, false);
        k.bar3(head + v3{0, r0 * 0.5f, 0}, head + v3{0, r0 * 0.9f, L * 0.18f}, 0.006f, 0.006f, c1);           // the rostrum
        k.pair(r0 * 0.7f, head.y + r0 * 0.6f, head.z + r0 * 0.2f, r0 * 0.3f, r0 * 0.3f, r0 * 0.3f, BLACK, 0, false);  // eyes
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            k.bar3(head + v3{s2 * r0 * 0.3f, 0, r0 * 0.3f}, head + v3{s2 * L * 0.1f, L * 0.12f, L * 0.55f}, 0.0025f, 0.0025f, c2);  // long antennae
            k.bar3(head + v3{s2 * r0 * 0.4f, 0, 0}, head + v3{s2 * L * 0.25f, -L * 0.05f, L * 0.45f}, 0.0025f, 0.0025f, c2);
            for (int i = 0; i < 5; i++) { v3 p0 = pts[i] + v3{s2 * r0 * 0.4f, -r0 * 0.7f, 0}; k.bar3(p0, p0 + v3{s2 * r0 * 0.6f, -L * 0.1f, L * 0.03f}, 0.0025f, 0.0025f, c2); }  // walking legs and swimmerets
        }
        return;
    }
    if (lob) {  // a long jointed tail, a carapace, long antennae; big claws on lobsters
        float bl = L * 0.45f, r = std::max(0.02f, H * 0.45f);
        k.box(0, r * 1.1f, bl * 0.35f, Wd * 0.35f, r, bl * 0.35f, c1);
        for (int i = 0; i < 5; i++) { float z = -bl * (0.1f + i * (shrimp ? 0.13f : 0.16f)), y = r * (1.05f - (shrimp ? i * i * 0.07f : 0)); k.box(0, y, z, Wd * (0.33f - i * 0.03f), r * (0.85f - i * 0.08f), bl * 0.08f, i & 1 ? c1 * 0.9f : c1); }
        if (shrimp) { k.box(0, -r * 0.6f, -bl * 0.62f, Wd * 0.4f, r * 0.45f, bl * 0.04f, c2); k.box(0, r * 1.5f, bl * 0.8f, 0.008f, 0.008f, bl * 0.2f, c1, -0.3f, false); for (int i = 0; i < 5; i++) k.pair(Wd * 0.15f, r * 0.1f, bl * (0.1f - i * 0.12f), 0.006f, r * 0.35f, 0.006f, c2, 0, false); }  // the tail fan curled under, the rostrum, swimmerets
        else k.box(0, r * 0.9f, -bl * 0.95f, Wd * 0.4f, r * 0.15f, bl * 0.1f, c2);  // the tail fan
        k.segPair(Wd * 0.12f, r * 1.4f, bl * 0.7f, r * 2.6f, bl * 0.7f + L * 0.6f, 0.008f, 0.008f, c2, false);  // antennae
        k.pair(Wd * 0.2f, r * 1.7f, bl * 0.7f, 0.012f, 0.012f, 0.012f, BLACK, 0, false);
        if (lob) for (int s = -1; s <= 1; s += 2) { k.seg(s * Wd * 0.45f, r, bl * 0.6f, r * 1.2f, bl * 0.6f + L * 0.2f, Wd * 0.06f, Wd * 0.06f, c1); k.box(s * Wd * 0.5f, r * 1.25f, bl * 0.6f + L * 0.32f, Wd * 0.14f, r * 0.45f, L * 0.1f, c2); }
        for (int i = 0; i < 4; i++) k.pair(Wd * 0.35f, r * 0.4f, bl * (0.5f - i * 0.15f), Wd * 0.12f, 0.01f, 0.01f, c2, 0, false);
        return;
    }
    // crab: wide flat shell, eyes on stalks, two claws held up front, eight walking legs out to the sides
    float sh = std::max(0.03f, H * 0.35f), by = H * 0.55f;
    k.box(0, by, 0, Wd * 0.75f, sh, L * 0.38f, c1);
    k.box(0, by + sh * 0.9f, 0, Wd * 0.6f, sh * 0.2f, L * 0.3f, c1 * 1.1f);
    k.pair(Wd * 0.25f, by + sh * 1.6f, L * 0.35f, 0.012f, sh * 0.6f, 0.012f, c1, 0, false);
    k.pair(Wd * 0.25f, by + sh * 2.2f, L * 0.35f, 0.022f, 0.022f, 0.022f, BLACK, 0, false);
    for (int s = -1; s <= 1; s += 2) {
        k.seg(s * Wd * 0.55f, by, L * 0.3f, by + sh * 0.6f, L * 0.55f, Wd * 0.08f, Wd * 0.08f, c1);
        k.box(s * Wd * 0.6f, by + sh * 1.0f, L * 0.7f, Wd * 0.2f, sh * 1.0f, L * 0.16f, hasw(n, "coconut") ? c1 : c2);  // claws
        for (int i = 0; i < 4; i++) {
            float z = L * (0.2f - i * 0.15f) + ((i & 1) ? sw : -sw) * 0.02f;
            k.box(s * (Wd * 0.75f + Wd * 0.25f), by + sh * 0.2f, z, Wd * 0.25f, 0.015f, 0.015f, c1, 0, false);
            k.box(s * (Wd * 1.0f + Wd * 0.2f), by * 0.5f, z, 0.015f, by * 0.5f, 0.015f, c1, 0, false);
        }
    }
}
// slugs, snails, leeches, sea cucumbers, glow-worms
void buildBug(Kit& k, const MobLook& b, const MobPose& m);
void buildSlug(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt;
    v3 c1 = b.c1, c2 = b.c2;
    float Wd = std::max(0.05f, b.wid * 0.8f), sq = 1 + std::sin(m.t * 3) * 0.06f;
    if (has("glow")) { buildBug(k, b, m); return; }  // (the cave glow-worm's hanging threads)
    if (has("snail")) {
        float r = std::max(0.05f, H * 0.4f);
        k.box(0, r * 0.25f, 0, Wd * 0.4f, r * 0.25f, L * 0.45f * sq, c2);                       // the foot
        k.box(0, r * 1.2f, -L * 0.1f, Wd * 0.45f, r * 0.95f, r * 0.95f, c1);                     // the shell
        k.box(0, r * 1.2f, -L * 0.1f, Wd * 0.47f, r * 0.55f, r * 0.55f, mixc(c1, BLACK, 0.3f), 0, false);
        k.box(0, r * 1.2f, -L * 0.1f, Wd * 0.49f, r * 0.22f, r * 0.22f, c1 * 1.15f, 0, false);
        k.box(0, r * 0.5f, L * 0.42f, Wd * 0.3f, r * 0.4f, r * 0.3f, c2);
        k.segPair(Wd * 0.15f, r * 0.8f, L * 0.45f, r * 1.6f, L * 0.55f, 0.012f, 0.012f, c2, false);  // eye stalks
        k.pair(Wd * 0.15f, r * 1.65f, L * 0.56f, 0.02f, 0.02f, 0.02f, BLACK, 0, false);
        return;
    }
    if (has("cucumber")) {
        float r = std::max(0.04f, H * 0.5f);
        k.box(0, 0.005f, 0, L * 0.4f, 0.005f, L * 0.6f, v3{0.85f, 0.78f, 0.6f}, 0, false);  // the sand it lies on
        k.box(0, r * 0.9f, L * 0.4f * sq, Wd * 0.35f, r * 0.7f, L * 0.08f, c1);
        k.box(0, r * 0.9f, -L * 0.4f * sq, Wd * 0.35f, r * 0.7f, L * 0.08f, c1);
        for (int i = 0; i < 8; i++) k.pair(Wd * 0.5f, r * 0.15f, L * (0.32f - i * 0.09f), 0.01f, r * 0.15f, 0.01f, c2, 0, false);  // tube feet
        k.box(0, r, 0, Wd * 0.5f, r, L * 0.38f * sq, c1);
        for (int i = 0; i < 10; i++) k.box(((i & 1) ? 1 : -1) * Wd * 0.3f, r * 2.0f, L * (0.35f - i * 0.075f), 0.015f, r * 0.15f, 0.015f, c2, 0, false);  // warty papillae
        for (int i = 0; i < 6; i++) { float a = i * 1.05f; k.box(std::cos(a) * Wd * 0.4f, r + std::sin(a) * r * 0.8f, L * 0.48f, 0.012f, 0.012f, L * 0.06f, c2, 0, false); }  // feeding tentacles
        return;
    }
    if (has("leech")) {
        int nseg = 6;
        for (int i = 0; i < nseg; i++) { float z = L * (0.42f - i * 0.17f), arch = (std::sin(m.t * 2) * 0.5f + 0.5f) * 0.4f, y = H * 0.3f + std::sin(i / (nseg - 1.0f) * 3.14f) * arch * H * 0.4f; k.box(0, y, z * (1 - arch * 0.25f), std::min(Wd * (0.35f + 0.1f * (i > 2)), L * 0.09f), H * 0.3f, L * 0.1f, i & 1 ? c1 : c1 * 0.85f); }
        k.box(0, H * 0.3f, -L * 0.5f, std::min(Wd * 0.5f, L * 0.12f), H * 0.3f, L * 0.06f, c2); k.box(0, H * 0.25f, L * 0.52f, L * 0.06f, H * 0.25f, L * 0.03f, c2);  // the suckers at both ends
        return;
    }
    // slug: a soft body with a mantle, two pairs of feelers; glowing ones glow
    k.box(0, H * 0.3f, 0, Wd * 0.45f, H * 0.3f * sq, L * 0.45f / sq, c1);
    k.box(0, H * 0.65f, L * 0.08f, Wd * 0.4f, H * 0.2f, L * 0.22f, c2);
    k.box(0, H * 0.2f, -L * 0.48f, Wd * 0.25f, H * 0.2f, L * 0.08f, c1);
    k.segPair(Wd * 0.18f, H * 0.45f, L * 0.42f, H * 1.0f, L * 0.55f, 0.01f, 0.01f, c1, false);
    k.pair(Wd * 0.18f, H * 1.05f, L * 0.56f, 0.015f, 0.015f, 0.015f, BLACK, 0, false);
    if (has("glow") || has("magma")) k.box(0, H * 0.35f, -L * 0.3f, Wd * 0.47f, H * 0.2f, L * 0.12f, has("magma") ? v3{1, 0.55f, 0.1f} : v3{0.5f, 1, 0.8f}, 0, false);
    if (has("magma")) { for (int i = 0; i < 6; i++) k.box(((i & 1) ? 1.f : -1.f) * Wd * 0.12f, H * 0.62f + H * 0.04f * (i % 3), L * (0.3f - i * 0.12f), Wd * 0.25f, 0.01f, 0.012f, v3{1.0f, 0.6f, 0.1f}, 0.3f * (i - 3), false); for (int i = 0; i < 3; i++) k.box(0, H * (1.1f + i * 0.35f), -L * 0.2f - i * L * 0.05f, Wd * (0.12f + i * 0.05f), Wd * (0.12f + i * 0.05f), Wd * (0.12f + i * 0.05f), v3{0.4f, 0.38f, 0.36f}, 0, false); }  // glowing cracks, a curl of smoke
}
// snakes and worms: a continuous S-curve of overlapping boxes; a raised head on snakes
void buildSnake(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    const bool worm = hasw(n, "worm") || hasw(n, "wyrm");
    const float L = b.len, H = b.hgt;
    v3 c1 = b.c1, c2 = b.c2;
    float r = std::max(0.025f, worm ? (hasw(n, "earthworm") ? H * 0.45f : std::max(H, b.wid * 0.6f) * 0.5f) : H * 0.5f);
    int N = worm ? 10 : 14;
    float A = worm ? r * 0.6f : std::min(L * 0.12f, r * 4);
    float px = 0, pz = 0;
    for (int i = 0; i <= N; i++) {
        float t = i / (float)N, z = L * (0.45f - t * 0.95f), x = std::sin(m.anim * 2 + t * 9.0f) * A * (worm ? 1 : 0.4f + t);
        float taper = worm ? (i == 0 || i == N ? 0.75f : 1.0f) : (t < 0.8f ? 1.0f : 1.0f - (t - 0.8f) * 3.5f);
        float rr = r * std::max(0.25f, taper), y = rr + (worm ? 0 : 0);
        if (i > 0) {
            float cx = (px + x) * 0.5f, cz = (pz + z) * 0.5f;
            v3 col = worm ? ((i % 3 == 0) ? c1 * 0.8f : c1) : hasw(n, "sea snake") ? ((i & 1) ? c1 : c2) : hasw(n, "water snake") ? ((i & 1) ? c1 * 0.6f : c1) : ((i & 1) ? c1 : mixc(c1, c2, 0.35f));
            k.box(cx, y, cz, rr + std::fabs(x - px) * 0.5f, rr, std::fabs(z - pz) * 0.5f + rr * 0.3f, col);
            if (!worm) k.box(cx, rr * 0.15f, cz, rr * 0.9f + std::fabs(x - px) * 0.5f, rr * 0.16f, std::fabs(z - pz) * 0.5f, c2, 0, false);  // belly scales
        }
        px = x; pz = z;
    }
    float hx = std::sin(m.anim * 2) * A * (worm ? 1 : 0.4f);
    if (hasw(n, "sea snake")) k.box(px, r * 1.2f, pz - r, 0.01f, r * 1.6f, r * 1.8f, c1, 0, false);  // the flat paddle tail
    if (worm) {
        if (hasw(n, "wyrm")) {  // a dragon's head: glowing eyes, swept-back horns, jaws with fangs; a ridge of glowing spines down the back
            k.box(hx, r * 1.1f, L * 0.5f + r * 0.4f, r * 1.0f, r * 0.8f, r * 0.9f, mixc(c1, BLACK, 0.3f));
            k.box(hx, r * 0.6f, L * 0.5f + r * 1.4f, r * 0.7f, r * 0.3f, r * 0.6f, mixc(c1, BLACK, 0.3f));
            k.pair(r * 0.7f, r * 1.4f, L * 0.5f + r * 1.0f, r * 0.2f, r * 0.15f, r * 0.2f, v3{1.0f, 0.75f, 0.2f}, 0, false);
            k.segPair(r * 0.6f, r * 1.7f, L * 0.5f + r * 0.2f, r * 2.8f, L * 0.5f - r * 1.2f, r * 0.15f, r * 0.08f, IVORY, false);
            k.pair(r * 0.4f, r * 0.35f, L * 0.5f + r * 1.9f, 0.01f, r * 0.2f, 0.01f, WHITE, 0, false);
            for (int i = 1; i < 10; i++) { float t = i / 10.0f, z = L * (0.45f - t * 0.95f), x = std::sin(m.anim * 2 + t * 9.0f) * A; k.box(x, r * 2.1f, z, r * 0.12f, r * 0.45f, r * 0.3f, v3{1.0f, 0.5f, 0.1f}, 0, false); }
            for (int s2 = -1; s2 <= 1; s2 += 2) { k.seg(hx + s2 * r * 1.1f, r * 1.0f, L * 0.36f, r * 0.15f, L * 0.42f, r * 0.3f, r * 0.3f, c1); for (int c = -1; c <= 1; c++) k.box(hx + s2 * r * 1.1f + c * r * 0.2f, 0.02f, L * 0.42f + r * 0.4f, r * 0.06f, 0.02f, r * 0.25f, IVORY, 0, false); }  // clawed forelegs
            k.box(hx, r * 0.15f, L * 0.5f + r * 1.5f, r * 0.6f, r * 0.12f, r * 0.55f, mixc(c1, BLACK, 0.3f));  // the open lower jaw
            for (int t = 0; t < 4; t++) k.pair(r * 0.5f, r * 0.4f, L * 0.5f + r * (1.0f + t * 0.3f), 0.012f, r * 0.15f, 0.012f, IVORY, 0, false);
        }
        else if (hasw(n, "rock")) {  // a rock worm: stony plates, a round mouth ringed with teeth
            k.box(hx, r, L * 0.48f, r * 1.05f, r * 1.05f, r * 0.3f, mixc(c1, WHITE, 0.15f));
            k.box(hx, r, L * 0.48f + r * 0.31f, r * 0.6f, r * 0.6f, 0.01f, BLACK, 0, false);
            for (int t = 0; t < 8; t++) { float a = t * 0.785f; k.box(hx + std::cos(a) * r * 0.62f, r + std::sin(a) * r * 0.62f, L * 0.48f + r * 0.33f, r * 0.1f, r * 0.1f, r * 0.08f, IVORY, 0, false); }
            for (int i = 1; i < N; i++) { float t = i / (float)N, z = L * (0.45f - t * 0.95f), x = std::sin(m.anim * 2 + t * 9.0f) * A; k.box(x, r * 1.9f, z, r * 0.7f, r * 0.2f, L / N * 0.35f, mixc(c1, BLACK, 0.2f)); }
        }
        else k.box(hx, r, L * 0.47f, r * 0.85f, r * 0.85f, r * 0.4f, mixc(c1, PINK, 0.4f));
        if (hasw(n, "earthworm")) k.box(0, r, L * 0.2f, r * 1.1f, r * 1.1f, r * 0.8f, mixc(c1, PINK, 0.5f));  // the saddle
        return;
    }
    // the head: wider than the neck, raised a little, eyes and a flicking tongue
    float hs = r * (L > 3 ? 1.15f : 1.5f), hy = r * 1.6f, hz = L * 0.47f + hs * 0.6f;
    if (hasw(n, "anaconda")) for (int i = 1; i < N; i += 1) { float t = i / (float)N, z = L * (0.45f - t * 0.95f), x = std::sin(m.anim * 2 + t * 9.0f) * A * (0.4f + t); k.pair(r * 0.85f, r * 1.2f, z, 0.01f, r * 0.4f, r * 0.45f, BLACK, 0, false); k.box(x, r * 2.01f, z + L * 0.03f, r * 0.35f, 0.01f, r * 0.35f, BLACK, 0, false); }  // the dark oval spots
    k.seg(hx, r, L * 0.4f, hy, hz - hs * 0.6f, r, r, c1);
    k.box(hx, hy, hz, hs, hs * 0.6f, hs * 1.1f, c1);
    k.pair(hs * 0.9f, hy + hs * 0.25f, hz + hs * 0.4f, 0.006f, hs * 0.22f, hs * 0.22f, v3{0.85f, 0.75f, 0.2f}, 0, false);
    k.box(hx, hy - hs * 0.2f, hz + hs * 1.4f, 0.008f, 0.004f, hs * 0.35f, v3{0.85f, 0.2f, 0.3f}, 0, false);
    if (hasw(n, "anaconda")) for (int i = 0; i < 6; i++) k.pair(r * 1.0f, r * 1.2f, L * (0.3f - i * 0.15f), 0.006f, r * 0.4f, r * 0.5f, BLACK, 0, false);
    // v70 snakes: the rattle, the cobra's hood, the viper's arrow head and zigzag, the python's blotches
    auto along = [&](float t, float& x, float& z) { z = L * (0.45f - t * 0.95f); x = std::sin(m.anim * 2 + t * 9.0f) * A * (0.4f + t); };
    if (hasw(n, "rattlesnake")) {
        for (int i = 0; i < 4; i++) k.box(px, r * 0.9f + i * r * 0.15f, pz - r * (0.4f + i * 0.5f), r * 0.55f, r * 0.45f, r * 0.25f, v3{0.85f, 0.78f, 0.6f}, 0, false);
        for (int i = 1; i < N - 1; i++) { float x, z; along(i / (float)N, x, z); k.box(x, r * 2.01f, z, r * 0.55f, 0.01f, r * 0.55f, mixc(c1, BLACK, 0.5f), 0.785f, false); }  // diamonds
    }
    if (hasw(n, "cobra")) {  // reared up with the hood spread
        k.box(hx, hy + r * 1.2f, hz - hs * 1.2f, hs * 2.0f, hs * 1.6f, r * 0.4f, c1);
        k.box(hx, hy + r * 1.3f, hz - hs * 1.2f + r * 0.41f, hs * 1.2f, hs * 1.0f, 0.01f, c2, 0, false);
        k.box(hx, hy + r * 2.4f, hz - hs * 0.4f, hs, hs * 0.6f, hs * 1.1f, c1);
        k.pair(hs * 0.9f, hy + r * 2.4f + hs * 0.25f, hz - hs * 0.0f, 0.006f, hs * 0.22f, hs * 0.22f, BLACK, 0, false);
    }
    if (hasw(n, "viper")) {
        k.box(hx, hy, hz - hs * 0.2f, hs * 1.6f, hs * 0.55f, hs * 0.8f, c1);  // the arrow-shaped head
        for (int i = 1; i < N - 1; i++) { float x, z; along(i / (float)N, x, z); k.box(x + ((i & 1) ? r * 0.3f : -r * 0.3f), r * 2.01f, z, r * 0.4f, 0.01f, r * 0.7f, c2, (i & 1) ? 0.6f : -0.6f, false); }
    }
    if (hasw(n, "python")) for (int i = 1; i < N - 1; i++) { float x, z; along(i / (float)N, x, z); k.box(x, r * 2.01f, z, r * 0.7f, 0.01f, r * 0.6f, c2, 0, false); k.pair(r * 1.01f, r * 1.0f, z + r * 0.4f, 0.01f, r * 0.45f, r * 0.45f, mixc(c1, WHITE, 0.3f), 0, false); }
}
// flying insects: a narrow segmented body and clear, spread wings; and bats
void buildFlyer(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len;
    v3 c1 = b.c1, c2 = b.c2;
    if (b.mp == MP_BAT) {  // a furry body, big ears, wing membranes spread on finger bones
        float r = std::max(0.04f, L * 0.18f), span = std::max(L * 1.6f, 0.3f), flap = std::sin(m.t * 10) * 0.6f;
        k.box(0, 0, 0, r * 0.8f, r * 0.8f, r * 1.4f, c1);
        k.box(0, r * 0.3f, r * 1.5f, r * 0.7f, r * 0.65f, r * 0.6f, c1);
        k.pair(r * 0.45f, r * 1.2f, r * 1.4f, r * 0.2f, r * 0.55f, r * 0.08f, c1 * 0.8f);
        k.box(0, r * 0.15f, r * 2.15f, r * 0.3f, r * 0.25f, r * 0.12f, PINK, 0, false);
        k.pair(r * 0.4f, r * 0.45f, r * 2.05f, 0.008f, 0.012f, 0.008f, BLACK, 0, false);
        v3 mem = mixc(c1, v3{0.6f, 0.42f, 0.35f}, 0.6f);
        for (int s = -1; s <= 1; s += 2) {
            for (int i = 0; i < 6; i++) {  // the membrane: a wide sail tapering to the tip, trailing edge scalloped
                float x0 = s * (r * 0.8f + span * (0.08f + i * 0.085f)), y = flap * span * 0.05f * (i + 1);
                float ch = r * (3.0f - i * 0.4f);
                k.box(x0, y * 0.4f, r * 0.5f - ch * 0.5f, span * 0.06f, 0.01f, ch, mem, 0, false);
            }
            for (int f = 0; f < 3; f++) k.box(s * (r * 0.8f + span * 0.3f), flap * span * 0.15f + 0.012f, r * 0.3f - r * (0.2f + f * 0.9f), span * 0.28f, 0.006f, 0.006f, mixc(c1, BLACK, 0.5f), (s > 0 ? 1 : -1) * 0.0f, false);  // thin finger bones
            k.box(s * (r * 0.8f + span * 0.52f), flap * span * 0.3f, r * 0.4f, 0.01f, 0.01f, r * 0.3f, mixc(c1, BLACK, 0.5f), 0, false);  // the thumb claw
        }
        if (has("long-eared")) k.pair(r * 0.4f, r * 1.6f, r * 1.0f, r * 0.2f, r * 1.0f, r * 0.08f, mixc(c1, PINK, 0.4f), -0.4f);  // huge ears laid back
        if (has("horseshoe")) k.box(0, r * 0.4f, r * 2.3f, r * 0.35f, r * 0.35f, 0.01f, mixc(c1, PINK, 0.5f), 0, false);  // the horseshoe noseleaf
        return;
    }
    // insects
    if (has("swarm")) {  // a swarm: several small ones together
        MobLook one = b; one.name = has("locust") ? "locust" : "fly"; one.len = L * 0.5f; one.wid = b.wid * 0.5f;
        for (int i = 0; i < 5; i++) {
            size_t n0 = k.out.size();
            buildFlyer(k, one, m);
            k.shift(n0, std::sin(i * 2.4f) * L * 0.6f, std::cos(i * 1.7f) * L * 0.3f, (i - 2) * L * 0.35f);
        }
        return;
    }
    const bool butter = has("butterfly") || has("moth"), dragon = has("dragonfly"), bee = has("bee") || has("hornet") || has("wasp");
    const bool fly = has("mosquito"), locust = has("locust") || has("cicada"), fire = has("firefly");
    const bool cicada = has("cicada");
    float s = std::max(0.1f, L), r = s * (bee ? 0.13f : cicada ? 0.15f : butter ? 0.07f : dragon ? 0.05f : fly ? 0.05f : locust ? 0.075f : 0.09f);
    float flap = std::sin(m.t * (bee || fly || dragon ? 40.f : 9.f));
    float ab = s * (dragon ? 0.45f : bee ? 0.22f : butter ? 0.25f : cicada ? 0.16f : locust ? 0.36f : 0.25f);
    if (has("butterfly")) { c1 = v3{1.0f, 0.62f, 0.12f}; c2 = v3{0.1f, 0.08f, 0.07f}; }
    const v3 wingC = c1;
    if (has("butterfly")) c1 = c2;  // (a slim black body between orange wings)
    // head, thorax, abdomen
    k.box(0, 0, s * 0.18f, r * 1.1f, r * 1.1f, r * 1.1f, c1 * 0.8f);
    k.box(0, 0, s * 0.18f + r * 1.8f, r * 0.9f, r * 0.9f, r * 0.8f, c2);
    k.pair(r * 0.85f, r * 0.2f, s * 0.18f + r * 2.1f, r * 0.35f, r * 0.45f, r * 0.4f, dragon ? v3{0.3f, 0.5f, 0.7f} : BLACK, 0, false);  // compound eyes
    int segs = dragon ? 6 : 3;
    for (int i = 0; i < segs; i++) {
        float z = s * 0.1f - (i + 0.5f) * ab / segs * 2, w = r * (bee ? 1.25f - i * 0.15f : 0.9f - i * 0.05f);
        v3 c = bee ? ((i & 1) ? BLACK : v3{0.95f, 0.75f, 0.1f}) : fire && i == segs - 1 ? v3{0.85f, 1.0f, 0.3f} : (i & 1 ? c1 : c1 * 0.85f);
        k.box(0, -r * 0.1f * i, z, w, w, ab / segs, c, 0, false);
    }
    if (bee) k.box(0, -r * 0.4f, s * 0.1f - ab * 2.05f, 0.01f, 0.01f, s * 0.04f, BLACK, 0, false);   // the sting
    if (fly) k.box(0, -r * 0.3f, s * 0.18f + r * 2.5f, 0.008f, 0.008f, s * 0.12f, BLACK, 0, false);    // the proboscis
    if (!dragon) k.segPair(r * 0.4f, r * 0.6f, s * 0.18f + r * 2.3f, r * 2.5f, s * 0.18f + r * 2.3f + s * 0.18f, 0.006f, 0.006f, BLACK, false);  // antennae
    // wings: big painted pairs on butterflies; two clear pairs on dragonflies; clear on bees and flies; leathery on locusts
    v3 clear = v3{0.82f, 0.88f, 0.95f};
    for (int side = -1; side <= 1; side += 2) {
        float up = flap * 0.6f;
        if (has("butterfly")) {  // four broad wings raised in a V: orange cells, black veins, a black border with white dots
            float w = s * 0.7f, a = 0.45f + flap * 0.4f, ca = std::cos(a), sa = std::sin(a);
            struct Strip { float z, len, ch; } st[6] = {{0.26f, 1.0f, 0.06f}, {0.16f, 0.95f, 0.06f}, {0.06f, 0.75f, 0.06f}, {-0.05f, 0.8f, 0.065f}, {-0.16f, 0.64f, 0.065f}, {-0.26f, 0.42f, 0.05f}};
            v3 vein = v3{0.08f, 0.06f, 0.05f};
            for (auto& q : st) {
                float ln = w * q.len, zc = s * q.z, ch = s * q.ch;
                k.barX(zc, side * r, 0, side * (r + ln * 0.84f * ca), ln * 0.84f * sa, ch, 0.004f, wingC);
                k.barX(zc, side * (r + ln * 0.8f * ca), ln * 0.8f * sa, side * (r + ln * ca), ln * sa, ch * 1.02f, 0.006f, vein);  // the border
                k.barX(zc, side * (r + ln * 0.9f * ca), ln * 0.9f * sa, side * (r + ln * 0.93f * ca), ln * 0.93f * sa, ch * 0.35f, 0.008f, WHITE);  // a white dot in it
            }
        } else if (butter) {
            float w = s * 0.45f;
            k.box(side * (r + w * 0.5f), up * w * 0.5f, s * 0.12f, w * 0.5f, 0.008f, w * 0.42f, c1, 0, false);
            k.box(side * (r + w * 0.42f), up * w * 0.45f, -s * 0.18f, w * 0.42f, 0.008f, w * 0.3f, c2, 0, false);
            k.box(side * (r + w * 0.6f), up * w * 0.5f + 0.006f, s * 0.15f, w * 0.14f, 0.004f, w * 0.14f, mixc(c2, WHITE, 0.4f), 0, false);  // eye spots
        } else if (dragon) {
            float w = s * 0.5f;
            k.box(side * (r + w * 0.5f), up * w * 0.2f, s * 0.2f, w * 0.5f, 0.006f, s * 0.06f, clear, 0, false);
            k.box(side * (r + w * 0.5f), up * w * 0.2f, s * 0.05f, w * 0.5f, 0.006f, s * 0.06f, clear, 0, false);
        } else if (has("cicada")) {  // clear veined wings held like a tent over the back, reaching past the tail
            k.barX(-s * 0.12f, side * r * 0.1f, r * 1.25f, side * r * 1.35f, r * 0.45f, s * 0.3f, 0.005f, clear);
            k.barX(-s * 0.12f + s * 0.29f, side * r * 0.1f, r * 1.26f, side * r * 1.35f, r * 0.46f, 0.004f, 0.007f, mixc(c1, BLACK, 0.3f));  // the dark leading edge
            k.barX(-s * 0.12f, side * r * 0.75f, r * 0.86f, side * r * 0.8f, r * 0.83f, s * 0.28f, 0.007f, mixc(c1, BLACK, 0.3f));      // a vein along it
        } else {
            float w = s * (locust ? 0.4f : 0.32f);
            if (locust) {  // narrow spotted forewings and broad clear hindwings
                k.box(side * (r + w * 0.5f), r * 0.6f + up * w * 0.4f, s * 0.12f, w * 0.5f, 0.006f, s * 0.05f, mixc(c1, c2, 0.3f), 0, false);
                k.box(side * (r + w * 0.45f), r * 0.55f + up * w * 0.4f, s * 0.0f, w * 0.45f, 0.005f, s * 0.08f, mixc(clear, c1, 0.4f), 0, false);
                for (int d = 0; d < 3; d++) k.box(side * (r + w * (0.25f + d * 0.25f)), r * 0.6f + up * w * 0.4f + 0.004f, s * 0.12f, w * 0.05f, 0.004f, s * 0.03f, mixc(c2, BLACK, 0.4f), 0, false);
            } else
            k.box(side * (r + w * 0.5f), r * 0.6f + up * w * 0.4f, s * 0.05f, w * 0.5f, 0.006f, s * 0.12f, clear, 0, false);
        }
    }
    if (fly) { for (int i = 0; i < 6; i++) { float sx = ((i & 1) ? 1.f : -1.f), z = s * 0.18f + (i / 2 - 1) * r * 0.8f; k.seg(sx * r * 0.8f, -r * 0.5f, z, -s * 0.45f, z + (i / 2 - 1) * s * 0.25f, 0.004f, 0.004f, BLACK, false); } return; }  // the mosquito's long dangling legs
    if (locust && !cicada) for (int sd = -1; sd <= 1; sd += 2) {  // big jumping legs: the thick thigh up and back, the thin shin down, the knee black
        v3 hip{sd * r * 0.9f, 0, s * 0.08f}, knee{sd * r * 1.6f, r * 1.6f, -s * 0.22f}, foot{sd * r * 1.8f, -r * 0.6f, -s * 0.12f};
        k.bar3(hip, knee, r * 0.4f, r * 0.45f, c1); k.bar3(knee, foot, r * 0.15f, r * 0.15f, mixc(c2, v3{0.7f, 0.2f, 0.1f}, 0.3f));
        k.box(knee.x, knee.y, knee.z, r * 0.3f, r * 0.3f, r * 0.3f, BLACK, 0, false);
    }
    if (has("cicada")) k.pair(r * 1.0f, r * 0.3f, s * 0.18f + r * 2.0f, r * 0.35f, r * 0.35f, r * 0.35f, mixc(c2, v3{0.8f, 0.2f, 0.1f}, 0.4f), 0, false);  // wide-set eyes
    if (fire) { k.box(0, -r * 0.1f * 2, s * 0.1f - 2.5f * ab / 3 * 2, r * 1.0f, r * 1.0f, ab / 3 * 1.2f, v3{0.95f, 1.0f, 0.4f}, 0, false); k.box(0, r * 0.95f, s * 0.18f + r * 1.0f, r * 1.0f, r * 0.2f, r * 0.9f, v3{0.9f, 0.3f, 0.25f}, 0, false); }  // the glowing lantern, the red-spotted shield
    for (int i = 0; i < 6; i++) k.box(((i & 1) ? 1.f : -1.f) * r * 1.3f, -r * 1.1f, s * 0.18f + (i / 2 - 1) * r * 0.8f, r * 0.6f, 0.005f, 0.005f, BLACK, 0, false);  // legs tucked
}
// beetles, ants, spiders, scorpions, centipedes, mantises, stick insects (on the ground)
// beetles: a domed oval of wing cases split down the middle, a broad shield behind a small head, six legs splayed out
// flat to the sides (front ones forward, hind ones back), short clubbed antennae; horns, jaws or a dung ball by kind
void buildBeetle(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    const bool rhino = has("rhinoceros") || n == std::string("giant beetle"), stag = has("stag"), dung = has("dung") || has("scarab"), bomb = has("bombardier");
    const bool lady = has("ladybird");
    float ew = L * (lady ? 0.42f : bomb ? 0.25f : stag ? 0.24f : 0.29f), el = L * (lady ? 0.36f : 0.3f);  // half width and length of the wing cases
    float dome = ew * (lady ? 1.15f : dung ? 1.0f : 0.8f);                                                 // their height
    float lift = std::max(0.01f, L * 0.08f), lt = std::max(0.006f, L * 0.022f);
    float ez = -el * 0.55f, ey = lift + dome * 0.5f;
    v3 shell = c1, sh2 = mixc(c1, WHITE, 0.18f);
    if (bomb) shell = v3{0.12f, 0.2f, 0.35f};
    // the domed wing cases: stacked, each layer narrower and shorter, so the back reads round
    k.box(0, ey - dome * 0.15f, ez, ew, dome * 0.35f, el * 0.92f, shell);
    k.box(0, ey - dome * 0.1f, ez - el * 0.04f, ew * 0.88f, dome * 0.4f, el, shell);
    k.box(0, ey + dome * 0.2f, ez - el * 0.05f, ew * 0.75f, dome * 0.32f, el * 0.85f, shell);
    k.box(0, ey + dome * 0.45f, ez - el * 0.05f, ew * 0.5f, dome * 0.12f, el * 0.65f, sh2);                         // the shine along the top
    k.box(0, ey + dome * 0.575f, ez, 0.004f, 0.004f, el * 0.66f, mixc(shell, BLACK, 0.6f), 0, false);              // the seam between the wing cases
    k.box(0, ey + dome * 0.25f, ez - el * 0.05f, 0.004f, dome * 0.3f, el * 0.86f, mixc(shell, BLACK, 0.6f), 0, false);
    // the shield (pronotum) and the head
    float pw = ew * (stag ? 0.95f : 0.85f), pl = L * (rhino ? 0.13f : 0.1f), pz = el * 0.45f + pl, py = lift + dome * 0.42f;
    v3 pc = bomb ? v3{0.85f, 0.4f, 0.12f} : c1 * 0.9f;
    k.box(0, py, pz, pw, dome * 0.32f, pl, pc);
    k.box(0, py + dome * 0.22f, pz - pl * 0.1f, pw * 0.75f, dome * 0.15f, pl * 0.8f, mixc(pc, WHITE, 0.12f));
    float hw2 = ew * (stag ? 0.6f : 0.45f), hl = L * 0.06f, hz = pz + pl + hl, hy = lift + dome * 0.3f;
    k.box(0, hy, hz, hw2, dome * 0.2f, hl, bomb ? pc : c1 * 0.8f);
    k.pair(hw2 * 0.9f, hy + dome * 0.05f, hz + hl * 0.3f, 0.006f, dome * 0.07f, hl * 0.4f, BLACK, 0, false);
    // antennae: out and forward, a club at the tip
    for (int s = -1; s <= 1; s += 2) {
        v3 a0{s * hw2 * 0.6f, hy + dome * 0.05f, hz + hl}, a1{s * hw2 * 1.6f, hy + dome * 0.15f, hz + hl + L * 0.08f};
        k.bar3(a0, a1, 0.004f, 0.004f, mixc(c1, BLACK, 0.5f));
        k.box(a1.x, a1.y, a1.z, std::max(0.008f, lt * 0.9f), std::max(0.008f, lt * 0.9f), std::max(0.012f, lt * 1.4f), mixc(c1, BLACK, 0.5f), 0, false);
    }
    // legs from under the shield and the front of the wing cases
    for (int i = 0; i < 6; i++) {
        float s = (i & 1) ? 1.f : -1.f; int row = i / 2;
        float z0 = pz - pl * 0.6f - row * L * 0.09f + ((row & 1) ? sw : -sw) * L * 0.03f;
        float fwd = row == 0 ? 0.7f : row == 1 ? 0.0f : -0.75f;  // (front legs reach forward, hind legs back)
        float reach = L * (row == 2 ? 0.5f : 0.42f);
        v3 hip{s * pw * 0.6f, lift + dome * 0.15f, z0};
        v3 knee{s * (pw + reach * 0.4f), lift + dome * 0.75f, z0 + fwd * reach * 0.35f};
        v3 foot{s * (pw + reach * 0.8f), 0.008f, z0 + fwd * reach * 0.9f};
        v3 lc = mixc(c1, BLACK, 0.45f);
        k.bar3(hip, knee, lt, lt, lc);
        k.bar3(knee, foot, lt * (dung && row == 0 ? 1.6f : 0.8f), lt * 0.8f, lc);
    }
    // the kinds
    if (rhino) {  // a great horn curving up from the head, a shorter one forward from the shield
        float hr = std::max(0.014f, L * 0.05f);
        v3 h0{0, hy, hz + hl * 0.6f}, h1{0, hy + L * 0.14f, hz + hl + L * 0.16f}, h2{0, hy + L * 0.36f, hz + hl + L * 0.2f}, h3{0, hy + L * 0.48f, hz + hl + L * 0.1f};
        k.bar3(h0, h1, hr, hr, mixc(c1, BLACK, 0.3f)); k.bar3(h1, h2, hr * 0.85f, hr * 0.85f, mixc(c1, BLACK, 0.3f)); k.bar3(h2, h3, hr * 0.7f, hr * 0.7f, mixc(c1, BLACK, 0.3f));
        k.bar3(v3{0, py + dome * 0.3f, pz}, v3{0, py + dome * 0.55f, pz + pl + L * 0.1f}, hr * 0.8f, hr * 0.8f, mixc(c1, BLACK, 0.3f));
    }
    if (stag) {  // long antler jaws, toothed, curving in at the tips
        float jw = std::max(0.012f, L * 0.04f);
        v3 jc = mixc(c1, v3{0.6f, 0.3f, 0.15f}, 0.4f);
        for (int s = -1; s <= 1; s += 2) {
            v3 j0{s * hw2 * 0.6f, hy, hz + hl * 0.8f}, j1{s * hw2 * 1.5f, hy + dome * 0.35f, hz + hl + L * 0.2f}, j2{s * hw2 * 0.4f, hy + dome * 0.5f, hz + hl + L * 0.38f};
            k.bar3(j0, j1, jw, jw, jc); k.bar3(j1, j2, jw * 0.85f, jw * 0.85f, jc);
            k.box(s * hw2 * 1.3f, hy + dome * 0.35f, hz + hl + L * 0.24f, jw * 1.6f, jw * 0.5f, jw * 0.5f, jc, 0, false);
        }
    }
    if (dung) {  // the dung ball it rolls with its hind legs; a toothed shovel head
        float br = L * 0.28f;
        k.box(0, br, ez - el - br * 1.05f, br, br, br, v3{0.38f, 0.28f, 0.18f}, 0, false);
        k.box(0, br, ez - el - br * 1.05f, br * 0.8f, br * 1.08f, br * 0.8f, v3{0.42f, 0.31f, 0.2f}, 0, false);
        k.box(0, br, ez - el - br * 1.05f, br * 1.08f, br * 0.8f, br * 0.8f, v3{0.36f, 0.27f, 0.17f}, 0, false);
        k.box(0, br, ez - el - br * 1.05f, br * 0.9f, br * 0.9f, br * 0.9f, v3{0.4f, 0.3f, 0.19f}, 0, false);
        for (int s = -1; s <= 1; s += 2) k.bar3(v3{s * ew * 0.6f, lift + dome * 0.3f, ez - el * 0.7f}, v3{s * br * 0.7f, br * 1.6f, ez - el - br * 0.5f}, lt, lt, mixc(c1, BLACK, 0.45f));  // hind legs up on the ball
        for (int t = -2; t <= 2; t++) k.box(t * hw2 * 0.35f, hy - dome * 0.05f, hz + hl * 1.15f, hw2 * 0.12f, dome * 0.06f, hl * 0.25f, c1 * 0.7f, 0, false);
    }
    if (lady) for (int i = 0; i < 7; i++) {  // black spots on red; a black head with white cheeks
        float sx = i == 6 ? 0 : ((i & 1) ? 1.f : -1.f) * ew * (0.45f + 0.15f * ((i / 2) & 1)), sz = i == 6 ? el * 0.6f : el * (0.45f - (i / 2) * 0.55f);
        k.box(sx, ey + dome * 0.38f, ez + sz, ew * 0.2f, dome * 0.2f, el * 0.17f, BLACK, 0, false);
    }
    if (lady) k.pair(pw * 0.6f, py + dome * 0.1f, pz + pl * 0.3f, pw * 0.25f, dome * 0.15f, pl * 0.6f, WHITE, 0, false);
    if (bomb) for (int i = 0; i < 5; i++) {  // the boiling spray puffing from its rear
        float r = L * (0.04f + 0.015f * i);
        k.box(((i * 3) % 5 - 2) * ew * 0.12f, lift + dome * (0.3f + 0.12f * (i % 3)), ez - el - L * (0.08f + 0.11f * i), r, r, r, i < 2 ? v3{1.0f, 0.95f, 0.7f} : v3{0.92f, 0.92f, 0.9f}, 0, false);
    }
    if (has("crystal")) for (int i = 0; i < 7; i++) { float u = ((i * 3) % 7) / 7.0f; k.box(((i & 1) ? 1.f : -1.f) * ew * 0.45f * u, ey + dome * (0.6f + 0.3f * (i % 3)), ez + el * (0.6f - 1.2f * u), L * 0.025f, dome * (0.35f + 0.15f * (i % 3)), L * 0.025f, v3{0.75f, 0.9f, 1.0f}, 0.2f * ((i % 3) - 1), false); }
    if (has("lava")) for (int i = 0; i < 6; i++) k.box(((i & 1) ? 1.f : -1.f) * ew * 0.4f, ey + dome * 0.52f, ez + el * (0.6f - i * 0.25f), ew * 0.3f, 0.006f, 0.01f, v3{1.0f, 0.5f, 0.05f}, 0.4f * ((i & 1) ? 1 : -1), false);
    if (has("ice beetle")) for (int i = 0; i < 4; i++) k.box(((i & 1) ? 1.f : -1.f) * ew * 0.35f, ey + dome * 0.7f, ez + el * (0.5f - i * 0.3f), 0.01f, dome * 0.25f, 0.01f, v3{0.85f, 0.95f, 1.0f}, 0.3f, false);
    if (has("obsidian")) for (int i = 0; i < 5; i++) k.box(((i & 1) ? 1.f : -1.f) * ew * 0.5f, ey + dome * 0.2f, ez + el * (0.6f - i * 0.3f), ew * 0.08f, dome * 0.25f, el * 0.08f, mixc(c1, WHITE, 0.4f), 0, false);  // glassy facets
}
// spiders: a big round abdomen behind a smaller head-chest, eight jointed legs arching high and splayed all round,
// two short palps and a cluster of eyes in front
void buildSpider(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    const float L = b.len, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    const bool hairy = hasw(n, "tarantula") || hasw(n, "wolf");
    float aw = L * 0.22f, al = L * 0.24f, cw = L * 0.16f, cl = L * 0.16f, lift = L * 0.12f;
    float az = -al * 0.9f, cz = cl * 0.75f, ay = lift + aw * 0.85f, cy = lift + cw * 0.55f;
    // the abdomen, rounded by stacking
    k.box(0, ay, az, aw, aw * 0.75f, al * 0.9f, c1);
    k.box(0, ay, az, aw * 0.85f, aw * 0.9f, al, c1);
    k.box(0, ay + aw * 0.35f, az, aw * 0.6f, aw * 0.65f, al * 0.75f, c1);
    if (hairy) k.box(0, ay + aw * 0.95f, az, aw * 0.4f, 0.006f, al * 0.6f, mixc(c1, c2, 0.6f), 0, false);   // the pale hair patch on top
    if (hasw(n, "cave")) k.box(0, ay + aw * 0.95f, az - al * 0.1f, aw * 0.3f, 0.006f, al * 0.35f, c2, 0, false);  // the red mark
    k.box(0, lift + aw * 0.5f, (az + cz) * 0.5f, cw * 0.35f, cw * 0.3f, L * 0.03f, c1 * 0.8f);              // the waist
    // the head-chest
    k.box(0, cy, cz, cw, cw * 0.55f, cl, c1 * 0.9f);
    k.box(0, cy + cw * 0.4f, cz - cl * 0.1f, cw * 0.7f, cw * 0.3f, cl * 0.7f, c1 * 0.85f);
    for (int e = 0; e < 4; e++) k.pair(cw * (0.15f + 0.2f * (e & 1)), cy + cw * (0.5f + 0.12f * (e / 2)), cz + cl * (0.95f - 0.15f * (e / 2)), L * 0.012f, L * 0.012f, L * 0.008f, BLACK, 0, false);
    k.pair(cw * 0.3f, cy - cw * 0.3f, cz + cl * 1.05f, L * 0.02f, cw * 0.35f, L * 0.02f, c2 * 0.6f, 0, false);  // fangs
    for (int s = -1; s <= 1; s += 2) k.bar3(v3{s * cw * 0.45f, cy - cw * 0.1f, cz + cl * 0.9f}, v3{s * cw * 0.7f, lift * 0.6f, cz + cl * 1.6f}, L * 0.018f, L * 0.018f, c1 * 0.8f);  // palps
    // the legs: up from the chest to a high knee, then down and out to the foot, the four on each side fanned from front to back
    float lt = std::max(0.008f, L * (hairy ? 0.03f : 0.018f));
    for (int i = 0; i < 8; i++) {
        float s = (i & 1) ? 1.f : -1.f; int row = i / 2;
        float ang = 0.9f - row * 0.6f + (((row & 1) ? sw : -sw) * 0.15f);  // (radians from straight out; front ones forward)
        float reach = L * (row == 0 || row == 3 ? 0.55f : 0.48f);
        float dx = std::cos(ang), dz = std::sin(ang);
        v3 hip{s * cw * 0.8f, cy - cw * 0.1f, cz + (0.6f - row * 0.4f) * cl};
        v3 knee{hip.x + s * dx * reach * 0.45f, cy + L * 0.2f, hip.z + dz * reach * 0.45f};
        v3 foot{hip.x + s * dx * reach, 0.006f, hip.z + dz * reach};
        v3 lc = c1 * 0.85f;
        k.bar3(hip, knee, lt, lt, lc);
        k.bar3(knee, foot, lt * 0.85f, lt * 0.85f, lc);
        if (hairy) k.box(knee.x, knee.y, knee.z, lt * 1.3f, lt * 1.3f, lt * 1.3f, mixc(c1, c2, 0.7f), 0, false);  // banded knees
    }
}
void buildBug(Kit& k, const MobLook& b, const MobPose& m) {
    const char* n = b.name;
    auto has = [&](const char* w) { return hasw(n, w); };
    const float L = b.len, H = b.hgt, sw = std::sin(m.anim) * 0.6f;
    v3 c1 = b.c1, c2 = b.c2;
    float Wd = std::max(0.06f, b.wid);
    const bool spider = has("spider") || has("tarantula") || has("tick") || has("mite"), scorp = has("scorpion");
    const bool centi = has("centipede") || has("millipede") || has("crawler") || (has("worm") && !has("glow"));
    const bool mantis = has("mantis"), stick = has("stick insect"), hopper = has("grasshopper") || has("cricket");
    const bool ant = has("ant") && !has("mantis"), pill = has("pill bug") || has("woodlouse");
    if ((has("beetle") || has("ladybird")) && !has("termite")) { buildBeetle(k, b, m); return; }
    if (has("spider") || has("tarantula")) { buildSpider(k, b, m); return; }
    if (has("earwig")) {  // a long flat body: a small head, short square wing cases, a long ringed abdomen, big curved pincers at the tail
        float w = L * 0.09f, h = L * 0.05f, y = L * 0.07f, lt = std::max(0.005f, L * 0.012f);
        v3 dk = mixc(c1, BLACK, 0.35f);
        k.box(0, y, L * 0.36f, w * 0.75f, h * 0.9f, L * 0.05f, dk);                      // the head
        k.box(0, y, L * 0.27f, w * 0.85f, h * 0.8f, L * 0.045f, c1 * 0.9f);              // the shield
        k.box(0, y + h * 0.1f, L * 0.16f, w, h * 0.85f, L * 0.07f, c2);                  // short wing cases
        k.box(0, y + h * 0.96f, L * 0.16f, 0.003f, 0.003f, L * 0.07f, BLACK, 0, false);
        for (int i = 0; i < 6; i++) k.box(0, y, L * (0.05f - i * 0.065f), w * (1.0f - i * 0.03f), h * 0.75f, L * 0.03f, (i & 1) ? c1 : c1 * 0.8f);  // the ringed abdomen
        for (int e = -1; e <= 1; e += 2) {  // the forceps: out, back, curving in at the tips
            v3 f0{e * w * 0.5f, y, -L * 0.33f}, f1{e * w * 0.9f, y + h * 0.3f, -L * 0.45f}, f2{e * w * 0.2f, y + h * 0.4f, -L * 0.58f};
            k.bar3(f0, f1, w * 0.18f, w * 0.15f, dk); k.bar3(f1, f2, w * 0.14f, w * 0.12f, dk);
            k.bar3(v3{e * w * 0.3f, y + h * 0.3f, L * 0.41f}, v3{e * w * 1.6f, y + h * 1.5f, L * 0.62f}, lt * 0.5f, lt * 0.5f, c2);  // long beaded antennae
        }
        for (int i = 0; i < 6; i++) {
            float sd = (i & 1) ? 1.f : -1.f; int row = i / 2; float z0 = L * (0.28f - row * 0.07f), fwd = 0.7f - row * 0.7f;
            v3 hip{sd * w * 0.7f, y - h * 0.3f, z0}, knee{sd * w * 1.9f, y + h * 0.6f, z0 + fwd * L * 0.06f}, foot{sd * w * 2.6f, 0.005f, z0 + fwd * L * 0.12f};
            k.bar3(hip, knee, lt, lt, c2); k.bar3(knee, foot, lt * 0.8f, lt * 0.8f, c2);
        }
        return;
    }

    if (has("column")) {  // a marching line of small ants or termites
        MobLook one = b; one.name = has("termite") ? "termite worker" : "ant"; one.len = L * 0.22f; one.hgt = H * 0.4f; one.wid = Wd * 0.3f;
        if (has("termite")) { one.c1 = v3{0.92f, 0.86f, 0.72f}; one.c2 = v3{0.75f, 0.45f, 0.2f}; one.len = L * 0.5f; }
        for (int i = 0; i < 5; i++) {
            size_t n0 = k.out.size();
            buildBug(k, one, m);
            k.shift(n0, std::sin(i * 1.7f) * Wd * 0.35f, 0, L * (0.6f - i * 0.3f));
        }
        return;
    }
    if (has("glow")) {  // a glow-worm: a flat segmented larva with pale-edged plates, six short legs, its last segments glowing
        int segs = 9; float r = std::max(0.03f, H * 0.4f);
        for (int i = 0; i < segs; i++) {
            float z = L * (0.42f - i * 0.1f), w = Wd * (0.38f - std::abs(i - 3) * 0.02f);
            bool lit = i >= segs - 3;
            k.box(0, r * 0.7f, z, w, r * 0.6f, L * 0.045f, lit ? v3{0.75f, 1.0f, 0.45f} : (i & 1) ? c1 : c1 * 0.8f, 0, !lit);
            if (!lit) k.box(0, r * 1.31f, z, w * 1.02f, 0.006f, L * 0.012f, mixc(c1, WHITE, 0.6f), 0, false);
        }
        k.box(0, r * 0.6f, L * 0.5f, Wd * 0.15f, r * 0.4f, L * 0.04f, c2);
        for (int i = 0; i < 6; i++) k.box(((i & 1) ? 1.f : -1.f) * Wd * 0.45f, r * 0.25f, L * (0.38f - (i / 2) * 0.08f), Wd * 0.1f, r * 0.25f, 0.008f, c2, 0, false);
        return;
    }
    if (stick) {  // a long twig body, long thin legs, long antennae
        float r = std::max(0.012f, L * 0.03f);
        k.box(0, H * 0.6f, 0, r, r, L * 0.45f, c1);
        k.box(0, H * 0.6f, L * 0.47f, r * 1.2f, r * 1.2f, r * 1.5f, c1);
        for (int i = 0; i < 6; i++) { float s = (i & 1) ? 1.f : -1.f, z = L * (0.25f - (i / 2) * 0.25f); k.seg(s * L * 0.08f, H * 0.6f, z, 0.01f, z + (i / 2 == 0 ? L * 0.12f : -L * 0.06f), r * 0.5f, r * 0.5f, c1, false); k.box(s * L * 0.04f, H * 0.6f, z, L * 0.04f, r * 0.5f, r * 0.5f, c1, 0, false); }
        k.segPair(r, H * 0.62f, L * 0.48f, H * 0.7f, L * 0.75f, 0.005f, 0.005f, c1, false);
        return;
    }
    if (mantis) {  // a long thorax raised up, a triangular head, folded raptorial forelegs, a leafy abdomen
        float r = std::max(0.02f, L * 0.06f);
        k.box(0, H * 0.45f, -L * 0.15f, r * 1.6f, r * 1.2f, L * 0.25f, c1, 0.1f);                 // abdomen
        k.box(-r * 1.8f, H * 0.5f, -L * 0.15f, r * 0.3f, r * 1.0f, L * 0.22f, c2, 0, false);       // folded wings
        k.box(r * 1.8f, H * 0.5f, -L * 0.15f, r * 0.3f, r * 1.0f, L * 0.22f, c2, 0, false);
        k.seg(0, H * 0.5f, L * 0.08f, H * 1.0f, L * 0.28f, r * 0.7f, r * 0.7f, c1);                // the raised thorax
        k.box(0, H * 1.05f, L * 0.33f, r * 1.6f, r * 1.0f, r * 0.8f, c1);                          // the head
        k.pair(r * 1.5f, H * 1.08f, L * 0.34f, r * 0.45f, r * 0.55f, r * 0.45f, mixc(c1, v3{0.9f, 0.9f, 0.4f}, 0.4f));
        for (int s = -1; s <= 1; s += 2) {
            k.seg(s * r * 1.2f, H * 0.9f, L * 0.24f, H * 0.65f, L * 0.4f, r * 0.45f, r * 0.45f, c1);  // the raptorial legs, folded up as in prayer
            k.seg(s * r * 1.2f, H * 0.65f, L * 0.4f, H * 0.95f, L * 0.44f, r * 0.4f, r * 0.4f, c1);
        }
        for (int i = 0; i < 4; i++) { float s = (i & 1) ? 1.f : -1.f, z = (i / 2 ? -L * 0.2f : L * 0.02f); k.seg(s * r * 1.5f, H * 0.5f, z, 0.01f, z + (i / 2 ? -L * 0.12f : L * 0.04f), r * 0.3f, r * 0.3f, c1, false); k.box(s * r * 3.5f, H * 0.35f, z, r * 2.0f, r * 0.3f, r * 0.3f, c1, 0, false); }
        k.segPair(r * 0.5f, H * 1.1f, L * 0.38f, H * 1.4f, L * 0.55f, 0.005f, 0.005f, c1, false);
        return;
    }
    if (centi) {
        int segs = std::max(7, std::min(16, (int)(L * 6)));
        for (int i = 0; i < segs; i++) {
            float z = L * (0.48f - (i + 0.5f) / segs * 0.96f), x = std::sin(m.anim * 1.5f + i * 0.7f) * Wd * 0.25f;
            k.box(x, H * 0.45f, z, Wd * 0.45f, H * 0.38f, L / segs * 0.48f, i == 0 ? c2 : (i & 1) ? c1 : c1 * 0.8f);
            if (has("fungal") && (i & 1)) { k.box(x, H * 0.95f, z, 0.012f, H * 0.15f, 0.012f, WHITE, 0, false); k.box(x, H * 1.12f, z, Wd * 0.3f, H * 0.06f, Wd * 0.3f, v3{0.85f, 0.45f, 0.2f}); }  // mushrooms sprouting from its back
            for (int e = -1; e <= 1; e += 2) { k.box(x + e * Wd * 0.62f, H * 0.38f, z, Wd * 0.2f, 0.012f, 0.012f, c2, 0, false); k.box(x + e * Wd * 0.8f, H * 0.2f, z + ((i & 1) ? sw : -sw) * 0.02f, 0.012f, H * 0.2f, 0.012f, c2, 0, false); }
        }
        k.segPair(Wd * 0.2f, H * 0.6f, L * 0.48f, H * 0.9f, L * 0.65f, 0.01f, 0.01f, c2, false);
        if (has("centipede")) k.pair(Wd * 0.25f, H * 0.3f, L * 0.52f, 0.02f, 0.02f, L * 0.05f, BLACK, 0, false);
        return;
    }
    if (pill) {  // a domed body of overlapping plates
        int segs = 7;
        for (int i = 0; i < segs; i++) { float z = L * (0.42f - i * 0.13f); k.box(0, H * 0.45f, z, Wd * 0.5f, H * 0.45f - (i == 0 || i == segs - 1 ? H * 0.12f : 0), L * 0.075f, i & 1 ? c1 : mixc(c1, WHITE, 0.15f)); }
        for (int i = 0; i < 7; i++) k.pair(Wd * 0.5f, 0.02f, L * (0.35f - i * 0.11f), Wd * 0.1f, 0.015f, 0.01f, c2, 0, false);
        k.segPair(Wd * 0.2f, H * 0.4f, L * 0.5f, H * 0.3f, L * 0.7f, 0.01f, 0.01f, c2, false);
        return;
    }
    if (has("tick")) {  // a swollen grey-brown oval blood-bag, a small dark shield and beaked head at the front, eight short legs crowded forward
        float ow = L * 0.34f, ol = L * 0.38f, oh = L * 0.12f, oz = -L * 0.08f;
        k.box(0, oh, oz, ow, oh * 0.8f, ol * 0.85f, c1);
        k.box(0, oh, oz, ow * 0.85f, oh, ol, c1);
        k.box(0, oh * 1.15f, oz, ow * 0.6f, oh * 0.9f, ol * 0.75f, mixc(c1, WHITE, 0.08f));
        for (int i = 0; i < 4; i++) k.box(0, oh * 1.9f + 0.002f, oz - ol * (0.4f - i * 0.25f), ow * 0.45f, 0.004f, ol * 0.02f, mixc(c1, BLACK, 0.4f), 0, false);  // the fold grooves
        k.box(0, oh * 1.35f, oz + ol * 0.75f, ow * 0.55f, 0.012f, ol * 0.3f, mixc(c1, BLACK, 0.55f), 0, false);  // the dark shield
        k.box(0, oh * 0.9f, oz + ol + L * 0.05f, ow * 0.25f, oh * 0.3f, L * 0.06f, mixc(c2, BLACK, 0.3f));   // the head and beak
        k.box(0, oh * 0.8f, oz + ol + L * 0.13f, ow * 0.1f, oh * 0.15f, L * 0.04f, mixc(c2, BLACK, 0.3f), 0, false);
        float lt = std::max(0.008f, L * 0.025f);
        for (int i = 0; i < 8; i++) {
            float sd = (i & 1) ? 1.f : -1.f; int row = i / 2;
            float ang = 1.0f - row * 0.35f, z0 = oz + ol * (0.85f - row * 0.12f);
            v3 hip{sd * ow * 0.7f, oh * 0.7f, z0}, knee{sd * (ow + L * 0.12f * std::cos(ang)), oh * 1.3f, z0 + L * 0.12f * std::sin(ang)}, foot{sd * (ow + L * 0.22f * std::cos(ang)), 0.006f, z0 + L * 0.22f * std::sin(ang)};
            k.bar3(hip, knee, lt, lt, mixc(c2, BLACK, 0.3f)); k.bar3(knee, foot, lt * 0.8f, lt * 0.8f, mixc(c2, BLACK, 0.3f));
        }
        return;
    }
    if (has("queen")) {  // the termite queen: a vast pale banded egg-sac, the small head and legs of a termite at its front end
        k.box(0, H * 0.45f, -L * 0.1f, Wd * 0.5f, H * 0.45f, L * 0.36f, v3{0.95f, 0.9f, 0.78f});
        for (int i = 0; i < 6; i++) k.box(0, H * 0.45f, -L * 0.1f + L * (0.3f - i * 0.12f), Wd * 0.25f, H * 0.455f, L * 0.025f, mixc(c1, v3{0.95f, 0.9f, 0.78f}, 0.3f), 0, false);
        k.box(0, H * 0.4f, L * 0.3f, Wd * 0.22f, H * 0.16f, L * 0.06f, c1);
        k.box(0, H * 0.42f, L * 0.4f, Wd * 0.2f, H * 0.16f, L * 0.05f, c2);
        for (int i = 0; i < 6; i++) { float s2 = (i & 1) ? 1.f : -1.f; k.box(s2 * Wd * 0.3f, H * 0.15f, L * (0.34f - (i / 2) * 0.04f), Wd * 0.12f, H * 0.15f, 0.01f, c1, 0, false); }
        return;
    }
    if (has("termite") && (has("soldier") || has("worker"))) {
        const bool worker = has("worker");  // a soft pale segmented body, a huge orange armoured head and long black sickle jaws
        v3 pale = mixc(c1, WHITE, 0.3f), headC = mixc(c2, v3{0.85f, 0.45f, 0.1f}, 0.5f);
        float w = L * 0.11f, lt = std::max(0.008f, L * 0.018f), y = L * 0.1f;
        for (int i = 0; i < 5; i++) k.box(0, y, -L * (0.05f + i * 0.07f), w * (1.0f - i * 0.06f), w * 0.8f, L * 0.035f, (i & 1) ? pale : mixc(pale, c2, 0.15f));
        k.box(0, y, L * 0.07f, w * 0.7f, w * 0.6f, L * 0.04f, pale);
        k.box(0, y + w * 0.1f, L * (worker ? 0.15f : 0.22f), w * (worker ? 0.85f : 1.0f), w * (worker ? 0.75f : 0.85f), L * (worker ? 0.05f : 0.11f), headC);     // the head capsule
        for (int e = -1; e <= 1; e += 2) {
            v3 j0{e * w * 0.5f, y, L * 0.33f}, j1{e * w * 0.6f, y + w * 0.1f, L * 0.48f}, j2{-e * w * 0.1f, y + w * 0.05f, L * 0.56f};
            if (!worker) { k.bar3(j0, j1, lt * 1.3f, lt * 1.3f, BLACK); k.bar3(j1, j2, lt, lt, BLACK); }
            k.bar3(v3{e * w * 0.6f, y + w * 0.5f, L * 0.3f}, v3{e * w * 1.6f, y + w * 1.2f, L * 0.42f}, lt * 0.5f, lt * 0.5f, headC);  // antennae
        }
        for (int i = 0; i < 6; i++) {
            float sd = (i & 1) ? 1.f : -1.f; int row = i / 2; float z0 = L * (0.09f - row * 0.04f), fwd = 0.6f - row * 0.6f;
            v3 hip{sd * w * 0.6f, y - w * 0.2f, z0}, knee{sd * w * 2.0f, y + w * 0.5f, z0 + fwd * L * 0.06f}, foot{sd * w * 2.8f, 0.006f, z0 + fwd * L * 0.12f};
            k.bar3(hip, knee, lt, lt, pale * 0.85f); k.bar3(knee, foot, lt * 0.8f, lt * 0.8f, pale * 0.85f);
        }
        return;
    }
    if (has("strider")) {  // a slim body on the water skin, the middle and hind legs very long and splayed
        k.box(0, 0.003f, 0, L * 0.9f, 0.003f, L * 0.9f, v3{0.35f, 0.55f, 0.75f}, 0, false);  // a patch of water
        k.box(0, H * 0.4f, 0, Wd * 0.18f, H * 0.12f, L * 0.3f, c1);
        k.box(0, H * 0.42f, L * 0.33f, Wd * 0.12f, H * 0.1f, L * 0.05f, c1);
        k.segPair(Wd * 0.12f, H * 0.4f, L * 0.3f, H * 0.2f, L * 0.42f, 0.006f, 0.006f, c1, false);
        for (int s2 = -1; s2 <= 1; s2 += 2) { k.box(s2 * L * 0.35f, H * 0.2f, L * 0.08f, L * 0.35f, 0.006f, 0.006f, c1, 0.15f, false); k.box(s2 * L * 0.7f, 0.01f, L * 0.2f, L * 0.08f, 0.006f, 0.006f, c1, 0, false); k.seg(s2 * L * 0.3f, H * 0.2f, -L * 0.1f, 0.01f, -L * 0.7f, 0.006f, 0.006f, c1, false); k.seg(s2 * L * 0.1f, H * 0.35f, -L * 0.05f, 0.01f, -L * 0.5f, 0.006f, 0.006f, c1, false); }
        return;
    }
    if (has("cochineal")) {  // white waxy fluff clinging to a green prickly-pear pad
        float ph = L * 0.35f;
        k.box(0, ph, 0, L * 0.04f, ph, L * 0.3f, v3{0.35f, 0.6f, 0.3f});
        for (int i = 0; i < 9; i++) k.pair(L * 0.06f, ph * (0.5f + 1.2f * ((i * 7) % 5) / 5.0f), L * (0.22f - 0.055f * i), L * 0.035f, L * 0.05f, L * 0.05f, WHITE);
        k.pair(L * 0.09f, ph * 1.3f, L * 0.05f, L * 0.012f, L * 0.03f, L * 0.03f, v3{0.75f, 0.1f, 0.2f}, 0, false);  // a crushed one, carmine red
        for (int i = 0; i < 5; i++) k.pair(L * 0.045f, ph * (0.3f + i * 0.35f), -L * 0.25f, 0.01f, 0.004f, 0.004f, v3{0.9f, 0.9f, 0.6f}, 0, false);  // spines
        return;
    }
    if (has("lac bug")) {  // a twig crusted with red-orange lac resin round the hidden bugs
        k.box(0, H * 0.5f, 0, L * 0.06f, L * 0.06f, L * 0.5f, v3{0.45f, 0.32f, 0.2f});
        for (int i = 0; i < 5; i++) k.box(0, H * 0.5f, L * (0.3f - i * 0.15f), L * 0.11f, L * 0.1f, L * 0.06f, i & 1 ? c1 : mixc(c1, v3{0.9f, 0.5f, 0.1f}, 0.4f));
        for (int i = 0; i < 5; i++) k.box(0, H * 0.5f + L * 0.11f, L * (0.3f - i * 0.15f), 0.008f, 0.012f, 0.008f, WHITE, 0, false);  // the white wax threads
        return;
    }
    // the rest: a head, a thorax and an abdomen; six legs (eight on spiders) bent at the knee
    float abL = L * (spider ? 0.26f : ant ? 0.22f : hopper ? 0.3f : 0.32f), thL = L * (ant ? 0.12f : spider ? 0.14f : 0.12f), hdL = L * (spider ? 0.06f : 0.08f);
    float abW = Wd * (ant ? 0.35f : spider ? 0.5f : 0.5f), by = H * (spider || ant ? 0.55f : 0.45f);
    float zAb = -abL * (ant ? 1.3f : 0.75f), zTh = thL * 0.3f, zHd = thL * 1.3f + hdL;
    v3 shell = c1;
    k.box(0, by + (ant ? H * 0.1f : spider ? H * 0.12f : 0), zAb, abW * (spider ? 1.15f : 1.0f), H * (ant ? 0.28f : spider ? 0.42f : 0.22f), abL * (spider ? 1.15f : 1.0f), shell);
    if (!spider && !ant && !hopper && !scorp) k.box(0, by + H * 0.22f, zAb, abW * 0.8f, H * 0.05f, abL * 0.9f, mixc(shell, WHITE, 0.12f));  // the domed wing cases
    if (ant) k.box(0, by, (zAb + zTh) * 0.5f, abW * 0.25f, H * 0.1f, thL * 0.3f, c1 * 0.7f);  // the waist
    k.box(0, by, zTh, Wd * (ant ? 0.25f : 0.35f), H * 0.25f, thL, c1 * 0.85f);
    k.box(0, by + (ant ? H * 0.05f : 0), zHd, Wd * (ant ? 0.3f : 0.26f), H * 0.22f, hdL, c2);
    if (!spider && !ant && !hopper && !scorp) k.box(0, by + H * 0.275f, zAb + abL * 0.1f, 0.006f, 0.006f, abL * 0.95f, mixc(c1, BLACK, 0.5f), 0, false);  // wing-case seam
    if (has("ladybird")) for (int i = 0; i < 6; i++) k.box(((i & 1) ? 1.f : -1.f) * abW * 0.5f, by + H * 0.28f, zAb + abL * (0.5f - (i / 2) * 0.45f), abW * 0.15f, 0.006f, abL * 0.12f, BLACK, 0, false);
    if (hopper) { k.box(0, by + H * 0.15f, zAb + abL * 0.1f, abW * 0.9f, H * 0.12f, abL * 1.05f, mixc(c1, c2, 0.4f)); k.segPair(abW * 1.1f, by, zTh - thL * 0.5f, by + H * 0.6f, zAb - abL * 0.2f, Wd * 0.08f, Wd * 0.08f, c1); k.segPair(abW * 1.2f, by + H * 0.6f, zAb - abL * 0.2f, 0.01f, zAb - abL * 0.6f, Wd * 0.05f, Wd * 0.05f, c1); }
    int legs = spider ? 8 : 6;
    const bool hairy = has("tarantula") || has("wolf spider") || has("lava beetle");
    for (int i = 0; i < legs; i++) {
        float s = (i & 1) ? 1.f : -1.f, row = (float)(i / 2), nrow = legs / 2.0f;
        float z = zTh + thL * (0.8f - row * (1.6f / std::max(1.0f, nrow - 1))) + (((i / 2) & 1) ? sw : -sw) * L * 0.05f;
        float span = Wd * (spider ? 1.7f : 0.7f), kneeY = by + H * (spider ? 0.5f : 0.18f);
        float lt = std::max(0.006f, std::min(0.035f, Wd * 0.022f)) * (hairy ? 1.9f : 1.0f);
        float zf = z + (row - nrow / 2 + 0.5f) * L * (spider ? 0.22f : 0.08f);
        float x0 = abW * 0.4f, x1 = x0 + span * 0.45f, x2 = x0 + span * 1.1f;
        v3 lc = c2;
        // the leg: up and out to the knee, then down and out to the foot (thin, splayed, jointed)
        float zu = spider ? zTh + (row - 1.5f) * L * 0.1f : z + (zf - z) * 0.25f, zl = spider ? zTh + (row - 1.5f) * L * 0.22f : z + (zf - z) * 0.75f;
        k.barX(zu, s * x0, by, s * x1, kneeY, lt, lt, lc);
        k.barX(zl, s * x1, kneeY, s * x2, 0.01f, lt, lt, lc);
        if (hairy) k.box(s * x1, kneeY, z + (zf - z) * 0.5f, lt * 1.1f, lt * 1.1f, lt * 1.1f, has("lava") ? v3{1.0f, 0.55f, 0.1f} : mixc(c1, v3{0.9f, 0.5f, 0.2f}, 0.5f), 0, false);  // banded knees
    }
    if (!spider && !scorp) k.segPair(Wd * 0.1f, by + H * 0.1f, zHd + hdL, by + H * 0.6f, zHd + hdL + L * 0.18f, 0.006f, 0.006f, c2, false);  // antennae
    k.pair(Wd * 0.2f, by + H * 0.1f, zHd + hdL * 0.8f, 0.012f, 0.012f, 0.012f, BLACK, 0, false);
    if (spider) { k.segPair(Wd * 0.12f, by, zHd + hdL, by - H * 0.15f, zHd + hdL + L * 0.08f, 0.008f, 0.008f, c2, false); for (int e = 0; e < 4; e++) k.pair(Wd * (0.04f + 0.05f * (e & 1)), by + H * 0.2f + (e / 2) * 0.012f, zHd + hdL * (0.5f + 0.2f * (e / 2)), 0.008f, 0.008f, 0.008f, BLACK, 0, false); if (has("tarantula") || has("wolf spider")) k.box(0, by + H * 0.39f, zAb, abW * 0.6f, 0.01f, abL * 0.6f, mixc(c1, WHITE, 0.25f), 0, false); }
    if (has("stag")) { float jw = std::max(0.02f, Wd * 0.1f); k.box(0, by + H * 0.05f, zHd, Wd * 0.4f, H * 0.2f, hdL, c1 * 0.9f); k.segPair(Wd * 0.25f, by + H * 0.05f, zHd + hdL, by + H * 0.4f, zHd + hdL + L * 0.4f, jw, jw, mixc(c1, v3{0.6f, 0.3f, 0.15f}, 0.4f), false); k.segPair(Wd * 0.14f, by + H * 0.4f, zHd + hdL + L * 0.4f, by + H * 0.42f, zHd + hdL + L * 0.48f, jw, jw, mixc(c1, v3{0.6f, 0.3f, 0.15f}, 0.4f), false); for (int e = 0; e < 3; e++) k.pair(Wd * 0.2f, by + H * (0.15f + e * 0.08f), zHd + hdL + L * (0.12f + e * 0.08f), jw * 1.4f, jw * 0.5f, jw * 0.5f, mixc(c1, v3{0.6f, 0.3f, 0.15f}, 0.4f), 0, false); }
    if (has("rhinoceros") || has("giant beetle")) { float hw = std::max(0.025f, Wd * 0.09f); k.seg(0, by + H * 0.05f, zHd + hdL, by + H * 0.9f, zHd + hdL + L * 0.18f, hw, hw, c2, false); k.seg(0, by + H * 0.9f, zHd + hdL + L * 0.18f, by + H * 1.05f, zHd + hdL + L * 0.05f, hw * 0.8f, hw * 0.8f, c2, false); k.seg(0, by + H * 0.4f, zHd - hdL * 0.2f, by + H * 0.75f, zHd + hdL * 0.6f, hw * 0.7f, hw * 0.7f, c2, false); }
    if (ant || has("termite")) k.segPair(Wd * 0.12f, by, zHd + hdL, by - H * 0.05f, zHd + hdL + L * 0.08f, 0.015f, 0.015f, c2 * 0.5f, false);
    if (has("cockroach")) { k.box(0, by + H * 0.2f, zTh + thL * 0.4f, Wd * 0.4f, 0.015f, thL * 0.9f, mixc(c1, v3{0.9f, 0.75f, 0.5f}, 0.5f), 0, false); k.segPair(Wd * 0.1f, by + H * 0.1f, zHd + hdL, by + H * 0.3f, zHd + L * 0.7f, 0.006f, 0.006f, c2, false); k.segPair(abW * 0.3f, by, zAb - abL, by + H * 0.1f, zAb - abL - L * 0.1f, 0.008f, 0.008f, c2, false); }  // pale-rimmed shield, long antennae, tail feelers
    if (has("earwig")) { for (int e = -1; e <= 1; e += 2) { k.seg(e * abW * 0.45f, by, zAb - abL, by + H * 0.15f, zAb - abL - L * 0.3f, Wd * 0.09f, Wd * 0.07f, mixc(c2, BLACK, 0.3f)); k.box(e * abW * 0.25f, by + H * 0.15f, zAb - abL - L * 0.32f, Wd * 0.12f, Wd * 0.06f, Wd * 0.06f, mixc(c2, BLACK, 0.3f), 0, false); } for (int i = 0; i < 5; i++) k.box(0, by + H * 0.23f, zAb - abL * (0.2f - i * 0.2f), abW * 1.01f, 0.008f, abL * 0.02f, mixc(c1, BLACK, 0.5f), 0, false); }  // big rear forceps; the bare ringed abdomen
    if (hopper) { k.segPair(Wd * 0.1f, by + H * 0.1f, zHd + hdL, by + H * 0.5f, zHd + L * 0.9f, 0.005f, 0.005f, c2, false); k.segPair(abW * 0.3f, by, zAb - abL, by + H * 0.15f, zAb - abL - L * 0.15f, 0.007f, 0.007f, c2, false); }  // long antennae, tail cerci
    if (has("dung beetle") || has("scarab")) { float br = L * 0.2f; k.box(0, br, zAb - abL - br * 1.05f, br, br, br, v3{0.38f, 0.28f, 0.18f}); k.box(0, br, zAb - abL - br * 1.05f, br * 0.8f, br * 1.05f, br * 0.8f, v3{0.42f, 0.31f, 0.2f}); for (int t = -2; t <= 2; t++) k.box(t * Wd * 0.08f, by - H * 0.05f, zHd + hdL * 1.1f, Wd * 0.03f, H * 0.04f, hdL * 0.2f, c1 * 0.7f, 0, false); }  // the dung ball it rolls, a toothed shovel head
    if (has("crystal") || has("mite") && has("crystal")) for (int i = 0; i < 7; i++) { float u = ((i * 3) % 7) / 7.0f; k.box(((i & 1) ? 1.f : -1.f) * abW * 0.4f * u, by + H * (0.5f + 0.25f * (i % 3)), zAb + abL * (0.6f - 1.2f * u), Wd * 0.05f, H * (0.25f + 0.12f * (i % 3)), Wd * 0.05f, v3{0.75f, 0.9f, 1.0f}, 0.2f * ((i % 3) - 1), false); }  // crystal prisms growing from its back
    if (has("lava beetle")) for (int i = 0; i < 6; i++) k.box(((i & 1) ? 1.f : -1.f) * abW * 0.35f, by + H * 0.275f, zAb + abL * (0.6f - i * 0.25f), abW * 0.25f, 0.008f, 0.012f, v3{1.0f, 0.5f, 0.05f}, 0.4f * ((i & 1) ? 1 : -1), false);  // glowing cracks
    if (has("bombardier")) for (int i = 0; i < 5; i++) k.box(((i * 3) % 5 - 2) * abW * 0.15f, by + H * (0.05f + 0.15f * (i % 3)), zAb - abL * (1.15f + 0.25f * i), H * (0.08f + 0.03f * i), H * (0.08f + 0.03f * i), H * (0.08f + 0.03f * i), i < 2 ? v3{1.0f, 0.95f, 0.7f} : v3{0.92f, 0.92f, 0.9f}, 0, false);  // the boiling spray puffing from its rear
    if (ant && has("soldier")) { k.box(0, by + H * 0.05f, zHd, Wd * 0.4f, H * 0.3f, hdL * 1.3f, c2); for (int e = -1; e <= 1; e += 2) k.seg(e * Wd * 0.2f, by, zHd + hdL * 1.2f, by - H * 0.02f, zHd + hdL * 1.2f + L * 0.15f, Wd * 0.06f, Wd * 0.05f, BLACK); }  // the soldier's great head and jaws
    if (has("ice beetle")) for (int i = 0; i < 4; i++) k.box(((i & 1) ? 1.f : -1.f) * abW * 0.3f, by + H * 0.35f, zAb + abL * (0.5f - i * 0.3f), 0.012f, H * 0.15f, 0.012f, v3{0.85f, 0.95f, 1.0f}, 0.3f, false);  // frost spikes
    if (scorp) {
        for (int s = -1; s <= 1; s += 2) { k.seg(s * Wd * 0.35f, by, zHd, by + H * 0.1f, zHd + L * 0.15f, Wd * 0.06f, Wd * 0.06f, c1); k.box(s * Wd * 0.38f, by + H * 0.12f, zHd + L * 0.24f, Wd * 0.15f, H * 0.15f, L * 0.08f, c2); }
        k.chain(0, {{by + H * 0.2f, zAb - abL}, {by + H * 0.9f, zAb - abL * 1.3f}, {by + H * 1.4f, zAb - abL * 0.8f}, {by + H * 1.3f, zAb - abL * 0.3f}}, Wd * 0.12f, Wd * 0.07f, c1);
        k.box(0, by + H * 1.15f, zAb - abL * 0.15f, 0.02f, 0.05f, 0.02f, c2 * 0.4f, 0.6f, false);
    }
    if (has("glow") || has("crystal") || has("firefly")) k.box(0, by + H * 0.36f, zAb, abW * 0.5f, 0.01f, abL * 0.5f, has("crystal") ? v3{0.7f, 0.85f, 1.0f} : v3{0.7f, 1.0f, 0.5f}, 0, false);
}
}  // namespace

void mobModel(const MobLook& b, const MobPose& m, std::vector<MobBox>& out) {
    if (b.plan == PN_QUAD || b.plan == PN_BIG) {
        int tx = -1;
        auto has = [&](const char* w) { return hasw(b.name, w); };
        tx = has("elephant") || has("rhino") || has("hippo") || has("boar") || has("warthog") || has("walrus") || has("mole-rat") || has("tapir") || has("aardvark") ? MT_TEX_SKIN
           : has("deer") || has("elk") || has("horse") || has("zebra") || has("cattle") || has("antelope") || has("giraffe") || has("camel") || has("saiga") || has("pronghorn") || has("wildebeest") || has("cheetah") || has("leopard") || has("jaguar") || has("tiger") || has("lion") || has("cougar") ? MT_TEX_SHORTHAIR : MT_TEX_FUR;
        Kit k{m, out, tx, m.hurt};
        buildQuad(k, b, m);
        return;
    }
    auto has = [&](const char* w) { return hasw(b.name, w); };
    int tx = -1;
    switch (b.plan) {
    case PN_BIRD: tx = MT_TEX_FEATHER; break;
    case PN_FLYER: tx = b.mp == MP_BAT ? MT_TEX_FUR : b.mp == MP_MOTH ? -1 : MT_TEX_FEATHER; break;
    case PN_FISH: tx = b.mp == MP_WHALE || b.mp == MP_DOLPHIN || b.mp == MP_SEAL || b.mp == MP_SHARK || b.mp == MP_RAY ? MT_TEX_SKIN : MT_TEX_FISH; break;
    case PN_LOW: tx = has("turtle") || has("tortoise") ? MT_TEX_SHELL : has("salamander") || has("olm") ? MT_TEX_SKIN : MT_TEX_SCALE; break;
    case PN_BUG: case PN_CRAB: tx = MT_TEX_CHITIN; break;
    case PN_SLUG: tx = has("snail") ? MT_TEX_SHELL : MT_TEX_SKIN; break;
    case PN_FROG: tx = MT_TEX_SKIN; break;
    }
    Kit k{m, out, tx, m.hurt};
    if (b.mp == MP_EEL) { k.tex = MT_TEX_SKIN; buildSwimmer(k, b, m); return; }
    switch (b.plan) {
    case PN_BIRD: if (b.hgt > 1.0f && !has("penguin")) buildTallBird(k, b, m); else buildBird(k, b, m, false); return;
    case PN_FLYER: if (b.mp == MP_SOAR || (b.mp != MP_BAT && b.mp != MP_MOTH)) buildBird(k, b, m, true); else buildFlyer(k, b, m); return;
    case PN_LOW: buildLow(k, b, m); return;
    case PN_SNAKE: buildSnake(k, b, m); return;
    case PN_FROG: buildFrog(k, b, m); return;
    case PN_FISH: buildSwimmer(k, b, m); return;
    case PN_CRAB: buildCrab(k, b, m); return;
    case PN_BUG: buildBug(k, b, m); return;
    case PN_SLUG: if (b.mp == MP_OCTOPUS || b.mp == MP_JELLY) buildCephalopod(k, b, m); else buildSlug(k, b, m); return;
    default: break;
    }
    oldModel(b, m, out);
}
