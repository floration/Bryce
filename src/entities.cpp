// Mobs, bosses, projectiles, ruin guardians.
#include "game.h"
#include <algorithm>

const MobDef MOB_DEFS[MOB_COUNT] = {{"Gloop", 45, 5.5f, 10, 0.8f, {0.45f, 0.95f, 0.35f}},
                                    {"Spiker", 85, 7.8f, 15, 0.85f, {0.65f, 0.3f, 0.95f}},
                                    {"Monolith", 260, 3.8f, 28, 1.4f, {0.55f, 0.55f, 0.62f}},
                                    {"Spitter", 60, 4.5f, 12, 0.75f, {0.95f, 0.6f, 0.2f}},
                                    {"Wisp", 35, 9.0f, 9, 0.5f, {0.5f, 0.9f, 1.0f}},
                                    {"Scuttler", 75, 8.5f, 14, 0.9f, {0.85f, 0.62f, 0.38f}},
                                    {"Frostling", 80, 4.0f, 13, 0.8f, {0.7f, 0.9f, 1.0f}},
                                    {"Barkling", 150, 3.2f, 20, 1.1f, {0.45f, 0.32f, 0.2f}}};

float difficultyAt(v3 p) {
    float d = std::sqrt(p.x * p.x + p.z * p.z);
    int beaten = (bossesBeaten & 1) + ((bossesBeaten >> 1) & 1) + ((bossesBeaten >> 2) & 1);
    return (1.0f + d / 1200.0f) * (1.0f + 0.4f * beaten);
}

Mob& spawnMob(int type, v3 pos, float diff) {
    Mob m{};
    m.type = type;
    m.pos = pos;
    m.maxHp = m.hp = MOB_DEFS[type].hp * diff;
    m.dmg = MOB_DEFS[type].dmg * (0.6f + 0.4f * diff);
    m.alive = true;
    m.hop = rng.f();
    m.center = pos;
    mobs.push_back(m);
    return mobs.back();
}

static void killMob(Mob& m) {
    m.alive = false;
    killMark = true;
    const MobDef& d = MOB_DEFS[m.type];
    burst(m.center, d.color, 26, 9, 0.18f, 1.0f);
    playAt(SFX_MOB_DIE, m.center, 1.0f, m.type == MOB_GOLEM ? 0.6f : (m.type == MOB_SPIKER ? 1.2f : 1.0f));
    if (m.bossMinion) return;
    float diff = m.maxHp / d.hp;
    int bonus = diff > 2.0f ? 1 : 0;
    // Everything a mob carried pops out as item drops where it died.
    auto drop = [&](int item, int n) { if (n > 0) dropItem(m.center - v3{0, 0.6f, 0}, item, n); };
    switch (m.type) {
    case MOB_BLOB: drop(IT_GEL, rng.irange(1, 2) + bonus); break;
    case MOB_SPIKER:
        drop(IT_GEL, rng.irange(1, 3) + bonus);
        if (rng.f() < 0.3f) drop(IT_RAW_COPPER, rng.irange(1, 2));
        if (rng.f() < 0.45f) drop(IT_SULFUR, rng.irange(1, 2));
        drop(IT_BONE, rng.irange(0, 2));
        drop(IT_RAW_MEAT, 1);
        if (rng.f() < 0.6f) drop(IT_LEATHER, 1);
        break;
    case MOB_GOLEM:
        drop(IT_COBBLE, rng.irange(4, 8));
        if (rng.f() < 0.4f) drop(IT_RAW_IRON, rng.irange(1, 2) + bonus);
        if (rng.f() < 0.15f) drop(IT_CRYSTAL, 1);
        if (rng.f() < 0.5f) drop(IT_SULFUR, rng.irange(1, 3));
        break;
    case MOB_SPITTER:
        drop(IT_GEL, rng.irange(2, 3) + bonus);
        if (rng.f() < 0.25f) drop(IT_RAW_GOLD, 1);
        if (rng.f() < 0.35f) drop(IT_SULFUR, 1);
        drop(IT_BONE, 1);
        if (rng.f() < 0.5f) drop(IT_RAW_MEAT, 1);
        break;
    case MOB_WISP:
        drop(IT_GEL, rng.irange(1, 2));
        if (rng.f() < 0.2f) drop(IT_CRYSTAL, 1);
        break;
    case MOB_SCUTTLER:
        drop(IT_GEL, rng.irange(1, 2) + bonus);
        if (rng.f() < 0.4f) drop(IT_RAW_COPPER, rng.irange(1, 3));
        drop(IT_BONE, rng.irange(1, 2));
        drop(IT_RAW_MEAT, rng.irange(1, 2));
        if (rng.f() < 0.7f) drop(IT_LEATHER, 1);
        break;
    case MOB_FROSTLING:
        drop(IT_GEL, rng.irange(1, 2));
        if (rng.f() < 0.35f) drop(IT_CRYSTAL, 1);
        if (rng.f() < 0.3f) drop(IT_RAW_IRON, 1);
        drop(IT_BONE, rng.irange(1, 2));
        drop(IT_RAW_MEAT, 1);
        if (rng.f() < 0.5f) drop(IT_LEATHER, 1);  // fur
        break;
    case MOB_BARKLING:
        drop(IT_WOOD, rng.irange(5, 9) + bonus * 2);
        if (rng.f() < 0.4f) drop(IT_BERRY, rng.irange(1, 3));
        break;
    }
}

void damageMob(Mob& m, float dmg, v3 dir) {
    if (!m.alive) return;
    m.hp -= dmg;
    dmgNumber(m.center + v3{0, MOB_DEFS[m.type].radius, 0}, dmg, {1, 0.95f, 0.6f});
    hitMarkT = 0.18f;
    killMark = false;
    audio::play(SFX_HITMARK, 0.5f);
    if (m.hp > 0 && rng.f() < 0.5f) mobVoice(m, 0.7f, 1.3f);
    m.hurtT = 0.15f;
    m.aggro = true;
    float kb = m.type == MOB_GOLEM ? 2.0f : 7.0f;
    m.knock += v3{dir.x, 0, dir.z} * kb;
    playAt(SFX_MOB_HIT, m.center, 0.8f, m.type == MOB_GOLEM ? 0.6f : rng.range(0.9f, 1.2f));
    if (m.hp <= 0) killMob(m);
}

static void hostileShot(v3 from, v3 to, float speed, float dmg, v3 col, bool grav, float r = 0.35f, float splash = 0) {
    v3 d = to - from;
    Proj p{};
    p.p = from;
    p.col = col;
    p.r = r;
    p.dmg = dmg;
    p.life = 6;
    p.grav = grav;
    p.hostile = true;
    p.splash = splash;
    if (grav) {
        // Lob: choose flight time from distance, solve for initial velocity.
        float dist = std::sqrt(d.x * d.x + d.z * d.z);
        float T = clampf(dist / speed, 0.4f, 3.0f);
        p.v = {d.x / T, d.y / T + 0.5f * 14.0f * T, d.z / T};
    } else {
        p.v = norm(d) * speed;
    }
    projs.push_back(p);
}

void updateMobs(float dt, float night) {
    static float spawnT = 3.0f;
    spawnT -= dt;
    int alive = 0;
    for (auto& m : mobs) alive += m.alive && !m.bossMinion;
    int maxMobs = 9 + (int)(night * 12);
    bool underground = terrainHeight(P.pos.x, P.pos.z) > P.pos.y + 8.0f;
    if (spawnT <= 0 && alive < maxMobs && !dead && underground) {
        // In caves: spawn in dark spots nearby (away from torches), whatever the time of day.
        spawnT = rng.range(1.0f, 2.5f);
        float a = rng.range(0, 2 * PI), dist = rng.range(14, 34);
        float x = P.pos.x + std::cos(a) * dist, z = P.pos.z + std::sin(a) * dist, y = P.pos.y + rng.range(-10.0f, 10.0f);
        float gy = groundBelow(x, y + VOX * 3, z);
        bool open = !solidAt(vfloor(x), vfloor(gy + 0.1f), vfloor(z)) && !solidAt(vfloor(x), vfloor(gy + VOX + 0.1f), vfloor(z));
        bool deep = gy < terrainHeight(x, z) - 6.0f;
        bool lit = litArea({x, gy, z});
        if (open && deep && !lit && !safeZone({x, gy, z}, 6, nullptr)) {
            static const int CAVE[5] = {MOB_SPIKER, MOB_SCUTTLER, MOB_SPIKER, MOB_GOLEM, MOB_FROSTLING};
            spawnMob(CAVE[rng.irange(0, 4)], {x, gy, z}, difficultyAt({x, gy, z}) * 1.2f);
        }
    } else if (spawnT <= 0 && alive < maxMobs && !dead) {
        spawnT = rng.range(0.8f, 2.0f);
        float a = rng.range(0, 2 * PI), dist = rng.range(45, 95);
        float x = P.pos.x + std::cos(a) * dist, z = P.pos.z + std::sin(a) * dist;
        float h = terrainHeight(x, z);
        bool nearBase = safeZone({x, h, z}, 15, nullptr);
        if (h > 1.5f && std::sqrt(x * x + z * z) > 40 && !nearBase && !litArea({x, h, z})) {
            Biome b = biomeAt(x, z, h);
            float roll = rng.f();
            // Weighted spawn table per biome; wisps only at night.
            struct W { int t; float w; };
            std::vector<W> table;
            switch (b) {
            case BIOME_PLAINS: table = {{MOB_BLOB, 5}, {MOB_SPIKER, 3}, {MOB_SPITTER, 1.5f}, {MOB_GOLEM, 0.5f}}; break;
            case BIOME_FOREST: table = {{MOB_BARKLING, 3}, {MOB_BLOB, 3}, {MOB_SPIKER, 2}, {MOB_SPITTER, 1}}; break;
            case BIOME_DESERT: table = {{MOB_SCUTTLER, 4}, {MOB_SPITTER, 3}, {MOB_SPIKER, 1.5f}}; break;
            case BIOME_MOUNTAIN: table = {{MOB_GOLEM, 3}, {MOB_SPIKER, 2}, {MOB_FROSTLING, 1.5f}, {MOB_SCUTTLER, 1}}; break;
            case BIOME_JUNGLE: table = {{MOB_SPIKER, 3}, {MOB_BARKLING, 2}, {MOB_SPITTER, 2}, {MOB_BLOB, 2}}; break;
            case BIOME_SAVANNA: table = {{MOB_SCUTTLER, 3}, {MOB_SPIKER, 3}, {MOB_BLOB, 2}}; break;
            case BIOME_SWAMP: table = {{MOB_BLOB, 5}, {MOB_SPITTER, 3}, {MOB_BARKLING, 1}}; break;
            default: table = {{MOB_FROSTLING, 4}, {MOB_GOLEM, 2}, {MOB_SPIKER, 1}}; break;
            }
            if (night > 0.5f) table.push_back({MOB_WISP, 4});
            float total = 0;
            for (auto& e : table) total += e.w;
            float pick = roll * total;
            int type = table[0].t;
            for (auto& e : table) { if (pick < e.w) { type = e.t; break; } pick -= e.w; }
            spawnMob(type, {x, h, z}, difficultyAt({x, h, z}) * (1.0f + 0.25f * night));
        }
    }
    std::vector<Box> boxes;
    int aggroNear = 0;
    for (size_t idx = 0; idx < mobs.size(); idx++) {
        Mob& m = mobs[idx];
        if (!m.alive) continue;
        const MobDef& def = MOB_DEFS[m.type];
        m.hurtT -= dt;
        m.atkCd -= dt;
        m.anim += dt;
        v3 to = P.pos - m.pos;
        to.y = 0;
        float d = len(to);
        if (d > 190 && !m.bossMinion) { m.alive = false; continue; }
        bool wasAggro = m.aggro;
        if ((d < 34 || m.bossMinion) && !dead) m.aggro = true;
        if ((d > 75 && !m.bossMinion) || dead) m.aggro = false;
        // Campfires, beds and lamps repel wild mobs.
        v3 fire;
        // They keep wild mobs away and stop new ones from noticing you, but a mob already chasing you keeps coming.
        bool scared = !m.bossMinion && !wasAggro && safeZone(m.pos, 2, &fire);
        if (scared) m.aggro = false;
        if (m.aggro && !wasAggro) {
            dmgText(m.center + v3{0, MOB_DEFS[m.type].radius + 0.8f, 0}, "!", {1, 0.85f, 0.2f});
            mobVoice(m, 1.0f, 1.15f);
        }
        m.voiceT -= dt;
        if (m.voiceT <= 0) {
            m.voiceT = rng.range(4, 10) * (m.aggro ? 0.5f : 1.0f);
            if (d < 45) mobVoice(m, m.aggro ? 0.7f : 0.45f, 1.0f);
        }
        if (m.aggro && d < 45) aggroNear++;
        v3 dir{0, 0, 0};
        if (m.aggro && d > 0.01f) {
            dir = to * (1.0f / d);
            if (m.type == MOB_SPITTER || m.type == MOB_FROSTLING) {
                if (d < 12) dir = -dir;              // keep distance
                else if (d < 20) dir = {-dir.z, 0, dir.x};  // strafe
            }
        } else {
            m.wanderT -= dt;
            if (m.wanderT <= 0) {
                m.wanderT = rng.range(2, 5);
                float a = rng.range(0, 2 * PI);
                m.wanderDir = rng.f() < 0.4f ? v3{0, 0, 0} : v3{std::cos(a), 0, std::sin(a)};
            }
            dir = m.wanderDir;
        }
        if (!m.bossMinion && !m.aggro) {
            v3 fc;
            if (safeZone(m.pos, 2, &fc)) {  // flee the fire
                v3 aw = m.pos - fc;
                aw.y = 0;
                dir = len(aw) > 0.01f ? norm(aw) : v3{1, 0, 0};
            }
        }
        float spd = def.speed * (m.aggro ? 1.0f : 0.35f);
        if (m.type == MOB_WISP && m.aggro && d > 3) dir = norm(dir + v3{std::sin(m.anim * 3.0f), 0, std::cos(m.anim * 2.3f)} * 0.6f);  // zig-zag
        if (m.type == MOB_BLOB) {
            float prev = m.hop;
            m.hop += dt * (m.aggro ? 2.4f : 1.4f);
            float ph = m.hop - std::floor(m.hop);
            if (std::floor(prev) != std::floor(m.hop) && d < 40) playAt(SFX_HOP, m.pos, 0.5f, rng.range(0.9f, 1.3f));
            if (ph > 0.6f) spd = 0;
            else spd *= 1.5f;
        }
        v3 np = m.pos + dir * (spd * dt) + m.knock * dt;
        m.knock *= std::exp(-dt * 5.0f);
        float nh = groundBelow(np.x, m.pos.y + VOX * 1.1f, np.z);
        bool water = nh < 0.4f && terrainHeight(np.x, np.z) <= nh + 0.1f;  // open water, not a cave floor below sea level
        if (m.type == MOB_WISP || (!water && nh - m.pos.y <= VOX * 1.1f)) { m.pos.x = np.x; m.pos.z = np.z; }
        else m.wanderT = 0;
        // Walls and buildings block mobs (they never break them).
        boxes.clear();
        gatherBoxes(m.pos, 4, boxes);
        float rr = def.radius * 0.8f;
        float footY = groundBelow(m.pos.x, m.pos.y + VOX * 1.1f, m.pos.z);
        for (auto& b : boxes) {
            if (footY + 1.0f < b.mn.y || footY > b.mx.y - 0.3f) continue;
            float cx = clampf(m.pos.x, b.mn.x, b.mx.x), cz = clampf(m.pos.z, b.mn.z, b.mx.z);
            float dx = m.pos.x - cx, dz = m.pos.z - cz, dd = dx * dx + dz * dz;
            if (dd < rr * rr) {
                if (dd > 1e-6f) {
                    float l = std::sqrt(dd);
                    m.pos.x = cx + dx / l * rr;
                    m.pos.z = cz + dz / l * rr;
                } else m.pos.x = b.mn.x - rr;
            }
        }
        m.pos.y = footY;
        v3 face = m.aggro && d > 0.01f ? to * (1.0f / d) : dir;
        if (len(face) > 0.01f) {
            float ty = std::atan2(face.x, -face.z), dy = ty - m.yaw;
            while (dy > PI) dy -= 2 * PI;
            while (dy < -PI) dy += 2 * PI;
            m.yaw += dy * std::min(1.0f, dt * 8.0f);
        }
        if (m.type == MOB_BLOB) {
            float ph = m.hop - std::floor(m.hop);
            float h = ph < 0.6f ? std::sin(ph / 0.6f * PI) * 1.1f : 0;
            m.center = m.pos + v3{0, def.radius * 0.85f + h, 0};
        } else if (m.type == MOB_SPIKER) {
            m.center = m.pos + v3{0, 1.3f + std::sin(m.anim * 3) * 0.2f, 0};
        } else if (m.type == MOB_SPITTER) {
            m.center = m.pos + v3{0, 1.1f, 0};
        } else if (m.type == MOB_WISP) {
            m.center = v3{m.pos.x, std::max(m.pos.y, SEA_LEVEL) + 1.6f + std::sin(m.anim * 2.5f) * 0.5f, m.pos.z};
        } else if (m.type == MOB_SCUTTLER) {
            m.center = m.pos + v3{0, 0.55f, 0};
        } else if (m.type == MOB_FROSTLING) {
            m.center = m.pos + v3{0, 1.0f + std::fabs(std::sin(m.anim * 4)) * 0.15f, 0};
        } else if (m.type == MOB_BARKLING) {
            m.center = m.pos + v3{0, 1.4f, 0};
        } else {
            m.center = m.pos + v3{0, 1.9f, 0};
        }
        if (m.type == MOB_FROSTLING) {
            if (m.aggro && d < 32 && m.atkCd <= 0 && !dead && !losBlocked(m.center, P.pos + v3{0, PLAYER_MID + 0.4f, 0})) {
                for (int k = -1; k <= 1; k++) {
                    v3 aim = norm((P.pos + v3{0, PLAYER_MID, 0}) - m.center);
                    v3 side = norm(cross(aim, {0, 1, 0}));
                    hostileShot(m.center, m.center + norm(aim + side * (k * 0.08f)) * 10, 22, m.dmg * 0.7f, {0.7f, 0.95f, 1.0f}, false, 0.25f);
                }
                mobVoice(m, 0.8f, 1.4f);
                m.atkCd = rng.range(2.2f, 3.2f);
            }
        } else if (m.type == MOB_SPITTER) {
            if (m.aggro && d < 30 && m.atkCd <= 0 && !dead && !losBlocked(m.center, P.pos + v3{0, PLAYER_MID + 0.4f, 0})) {
                hostileShot(m.center + v3{0, 0.3f, 0}, P.pos + v3{0, PLAYER_MID, 0} + P.vel * 0.4f, 16, m.dmg, {0.6f, 1.0f, 0.3f}, true, 0.35f, 1.5f);
                playAt(SFX_HOP, m.center, 0.8f, 0.6f);
                m.atkCd = rng.range(2.0f, 3.0f);
            }
        } else {
            float dyP = std::fabs(P.pos.y + PLAYER_MID - m.center.y) - (m.type == MOB_WISP ? 1.0f : 0.0f);
            if (d < def.radius + 1.2f && dyP < 3.2f && m.atkCd <= 0 && !dead && !losBlocked(m.center, P.pos + v3{0, PLAYER_MID, 0})) {
                hurtPlayer(m.dmg, d > 0.01f ? to * (1.0f / d) : v3{0, 0, 1});
                m.atkCd = 1.2f;
            }
        }
    }
    for (size_t i = 0; i < mobs.size(); i++)
        for (size_t j = i + 1; j < mobs.size(); j++) {
            Mob &a = mobs[i], &b = mobs[j];
            if (!a.alive || !b.alive) continue;
            v3 d = a.pos - b.pos;
            d.y = 0;
            float l = len(d), rr = MOB_DEFS[a.type].radius + MOB_DEFS[b.type].radius;
            if (l < rr && l > 1e-4f) {
                v3 push = d * ((rr - l) / l * 0.5f);
                a.pos += push;
                b.pos -= push;
            }
        }
    mobs.erase(std::remove_if(mobs.begin(), mobs.end(), [](const Mob& m) { return !m.alive; }), mobs.end());
    danger += (clampf(aggroNear / 3.0f + (boss.active ? 1.0f : 0.0f), 0, 1) - danger) * std::min(1.0f, dt * 0.8f);
}

// ---------------- projectiles ----------------
void updateProjectiles(float dt) {
    for (auto& p : projs) {
        p.life -= dt;
        if (p.grav) p.v.y -= 14.0f * dt;
        v3 prevP = p.p;
        p.p += p.v * dt;
        bool hit = false;
        if (losBlocked(prevP, p.p)) hit = true;  // walls stop shots
        if (solidWorld(p.p.x, p.p.y, p.p.z)) hit = true;  // real blocks stop shots (works in caves and under roofs)
        if (p.hostile) {
            v3 pc = P.pos + v3{0, PLAYER_MID, 0};
            if (!dead && (len(p.p - pc) < p.r + 0.7f || len(p.p - (pc + v3{0, 1.0f, 0})) < p.r + 0.7f || len(p.p - (pc - v3{0, 1.0f, 0})) < p.r + 0.7f)) {
                hurtPlayer(p.dmg, norm(v3{p.v.x, 0, p.v.z}));
                p.life = 0;
                burst(p.p, p.col, 10, 5, 0.12f, 0.5f);
                continue;
            }
        }
        if (hit) {
            if (p.splash > 0 && p.hostile && !dead && len(p.p - P.pos) < p.splash + 0.8f) hurtPlayer(p.dmg * 0.6f, norm(P.pos - p.p));
            burst(p.p, p.col, 10, 5, 0.12f, 0.5f);
            if (p.splash > 2) playAt(SFX_BREAK, p.p, 0.8f, 0.7f);
            p.life = 0;
        }
    }
    projs.erase(std::remove_if(projs.begin(), projs.end(), [](const Proj& p) { return p.life <= 0; }), projs.end());
}

// ---------------- ruins ----------------
void updateRuins(float dt) {
    (void)dt;
    W.forNearbyRuins(P.pos, 40, [&](Ruin& r) {
        if (r.guardsSpawned || W.openedChests.count(r.id)) return;
        float d = len(v3{r.c.x - P.pos.x, 0, r.c.z - P.pos.z});
        if (d > 26) return;
        r.guardsSpawned = true;
        int n = 3 + r.tier;
        float diff = difficultyAt(r.c) * (1.2f + 0.3f * r.tier);
        for (int i = 0; i < n; i++) {
            float a = i * 2 * PI / n;
            v3 p = r.c + v3{std::cos(a) * 5, 0, std::sin(a) * 5};
            p.y = terrainHeight(p.x, p.z);
            int type = r.tier == 0 ? (i % 2 ? MOB_SPIKER : MOB_BLOB) : (r.tier == 1 ? (i == 0 ? MOB_GOLEM : MOB_SPITTER) : (i < 2 ? MOB_GOLEM : MOB_SPIKER));
            Mob& m = spawnMob(type, p, diff);
            m.aggro = true;
        }
        msg("Ruin guardians awaken!", {1, 0.6f, 0.3f});
        audio::play(SFX_HURT, 0.4f, 0.5f);
    });
}

// ---------------- bosses ----------------
static const float BOSS_HP[ARENA_COUNT] = {1300, 3200, 6500};
static const float BOSS_RADIUS[ARENA_COUNT] = {2.4f, 3.2f, 3.0f};

static bool bossUnlocked(int k) {
    if (k == 0) return true;
    if (k == 1) return bossesBeaten & 1;
    return (bossesBeaten & 3) == 3;
}

static void startBoss(int k) {
    boss = Boss{};
    boss.kind = k;
    boss.active = true;
    boss.pos = g_arenas[k].pos + v3{0, 0, -g_arenas[k].radius * 0.5f};
    boss.maxHp = boss.hp = BOSS_HP[k];
    boss.center = boss.pos;
    boss.atkT = 3.0f;
    msg(std::string(ARENA_NAMES[k]) + " rises!", {1, 0.4f, 0.3f});
    audio::play(SFX_BREAK, 1.0f, 0.4f);
    audio::play(SFX_HURT, 0.8f, 0.4f);
}

static void endBoss(bool won) {
    int k = boss.kind;
    if (won) {
        bossesBeaten |= 1u << k;
        burst(boss.center, {1, 0.85f, 0.4f}, 120, 16, 0.3f, 2.5f, true, 2.0f);
        audio::play(SFX_BREAK, 1.0f, 0.5f);
        audio::play(SFX_PICKUP, 1.0f, 0.8f);
        if (k == ARENA_WARDEN) {
            G.wardenCore = true;
            msg("Got the Warden Core! The forge can now work iron.", {0.5f, 1, 0.5f});
            addItem(IT_IRON, 10);
            addItem(IT_GEL, 10);
        } else if (k == ARENA_COLOSSUS) {
            G.colossusHeart = true;
            msg("Got the Colossus Heart! You can now build the Arcane Anvil.", {1, 0.8f, 0.3f});
            addItem(IT_GOLD, 8);
            addItem(IT_CRYSTAL, 6);
        } else {
            G.prismCrown = true;
            victory = true;
            victoryT = 0;
            msg("The Prism Tyrant is shattered!", {0.6f, 0.9f, 1});
            addItem(IT_RUBY, 10);
        }
        G.vitality += 2;
        P.hp = P.maxHp();
    }
    for (auto& m : mobs)
        if (m.bossMinion) m.alive = false;
    boss.active = false;
    boss.kind = -1;
    boss.ring = -1;
}

void damageBoss(float dmg, v3 dir) {
    if (!boss.active) return;
    (void)dir;
    boss.hp -= dmg;
    boss.hurtT = 0.12f;
    dmgNumber(boss.center + v3{0, 2, 0}, dmg, {1, 0.7f, 0.5f});
    hitMarkT = 0.18f;
    killMark = false;
    audio::play(SFX_HITMARK, 0.5f, 0.8f);
    playAt(SFX_MOB_HIT, boss.center, 1.0f, 0.5f);
    if (boss.hp <= 0) endBoss(true);
}

void updateBoss(float dt) {
    // Activation by walking into an arena.
    if (!boss.active) {
        for (int k = 0; k < ARENA_COUNT; k++) {
            if (bossesBeaten & (1u << k)) continue;
            const Arena& a = g_arenas[k];
            float d = len(v3{P.pos.x - a.pos.x, 0, P.pos.z - a.pos.z});
            if (d < a.radius - 4 && !dead) {
                if (!bossUnlocked(k)) {
                    static double lastWarn = -10;
                    if (gtime - lastWarn > 5) { msg("The altar is dormant. Defeat the previous guardian first.", {0.8f, 0.8f, 1}); lastWarn = gtime; }
                    continue;
                }
                startBoss(k);
                break;
            }
        }
        return;
    }
    const Arena& A = g_arenas[boss.kind];
    float pd = len(v3{P.pos.x - A.pos.x, 0, P.pos.z - A.pos.z});
    if (dead || pd > A.radius + 45) {
        msg("The guardian returns to slumber.", {0.8f, 0.8f, 1});
        endBoss(false);
        return;
    }
    boss.t += dt;
    boss.hurtT -= dt;
    boss.atkT -= dt;
    boss.summonT -= dt;
    float rage = boss.hp < boss.maxHp * 0.5f ? 1.0f : 0.0f;
    v3 to = P.pos - boss.pos;
    to.y = 0;
    float d = len(to);
    v3 dir = d > 0.01f ? to * (1.0f / d) : v3{0, 0, 1};
    float targetYaw = std::atan2(dir.x, -dir.z), dy = targetYaw - boss.yaw;
    while (dy > PI) dy -= 2 * PI;
    while (dy < -PI) dy += 2 * PI;
    boss.yaw += dy * std::min(1.0f, dt * 3.0f);
    float R = BOSS_RADIUS[boss.kind];

    if (boss.kind == ARENA_WARDEN) {
        // Walks toward the player, slams (shockwave ring), summons gloops.
        if (boss.attack == 0) {
            float spd = 3.5f + rage * 1.5f;
            if (d > R + 1.5f) boss.pos += dir * (spd * dt);
            if (boss.atkT <= 0) { boss.attack = 1; boss.attackT = 0; }
        } else if (boss.attack == 1) {  // windup
            boss.attackT += dt;
            if (boss.attackT > 0.9f - rage * 0.3f) {
                boss.attack = 0;
                boss.ring = 0.5f;
                boss.atkT = 3.2f - rage * 1.2f;
                playAt(SFX_BREAK, boss.pos, 1.0f, 0.5f);
                burst(boss.pos + v3{0, 0.5f, 0}, {0.4f, 0.3f, 0.2f}, 40, 10, 0.25f, 0.8f);
            }
        }
        if (boss.summonT <= 0) {
            boss.summonT = 14 - rage * 5;
            for (int i = 0; i < 2 + (int)rage * 2; i++) {
                float a = rng.range(0, 2 * PI);
                v3 p = boss.pos + v3{std::cos(a) * 6, 0, std::sin(a) * 6};
                p.y = terrainHeight(p.x, p.z);
                Mob& m = spawnMob(MOB_BLOB, p, 1.3f);
                m.bossMinion = true;
                m.aggro = true;
            }
        }
        if (d < R + 1.2f && boss.atkT > 0.6f) {
            static float touchCd = 0;
            touchCd -= dt;
            if (touchCd <= 0) { hurtPlayer(16, dir); touchCd = 1.0f; }
        }
    } else if (boss.kind == ARENA_COLOSSUS) {
        // Slow giant: hurls boulders, stomps when close.
        float spd = 2.5f + rage;
        if (d > 10) boss.pos += dir * (spd * dt);
        if (boss.atkT <= 0) {
            if (d < 9) {
                boss.ring = 0.5f;
                playAt(SFX_BREAK, boss.pos, 1.0f, 0.4f);
                burst(boss.pos + v3{0, 0.5f, 0}, {0.8f, 0.55f, 0.3f}, 50, 12, 0.3f, 0.9f);
                boss.atkT = 2.2f;
            } else {
                int n = 1 + (int)(rage * 2);
                for (int i = 0; i < n; i++) {
                    v3 target = P.pos + P.vel * 0.8f + v3{rng.range(-3, 3) * i, 0, rng.range(-3, 3) * i};
                    hostileShot(boss.pos + v3{0, 7, 0}, target, 18, 26, {0.75f, 0.5f, 0.3f}, true, 1.1f, 3.5f);
                }
                playAt(SFX_JUMP, boss.pos, 1.0f, 0.5f);
                boss.atkT = 2.6f - rage * 0.9f;
            }
        }
        if (boss.summonT <= 0) {
            boss.summonT = 18;
            for (int i = 0; i < 2; i++) {
                float a = rng.range(0, 2 * PI);
                v3 p = boss.pos + v3{std::cos(a) * 8, 0, std::sin(a) * 8};
                p.y = terrainHeight(p.x, p.z);
                Mob& m = spawnMob(MOB_SPITTER, p, 2.2f);
                m.bossMinion = true;
            }
        }
    } else {
        // Prism Tyrant: hovers, fires shard volleys, sweeping beam in rage, summons spikers.
        v3 orbit = A.pos + v3{std::cos(boss.t * 0.3f) * A.radius * 0.45f, 0, std::sin(boss.t * 0.3f) * A.radius * 0.45f};
        boss.pos += (orbit - boss.pos) * std::min(1.0f, dt * 0.8f);
        if (boss.atkT <= 0) {
            int n = 5 + (int)rage * 4;
            v3 aim = norm((P.pos + v3{0, 1, 0}) - boss.center);
            v3 side = norm(cross(aim, {0, 1, 0}));
            for (int i = 0; i < n; i++) {
                float s = (i - (n - 1) * 0.5f) * 0.12f;
                v3 dd = norm(aim + side * s);
                hostileShot(boss.center, boss.center + dd * 10, 26, 16, {0.6f, 0.9f, 1.0f}, false, 0.4f);
            }
            playAt(SFX_SHOOT, boss.center, 1.0f, 0.6f);
            boss.atkT = 2.0f - rage * 0.7f;
            if (rage > 0 && rng.f() < 0.4f) { boss.attack = 2; boss.attackT = 0; boss.beamAng = std::atan2(dir.x, -dir.z) - 1.2f; }
        }
        if (boss.attack == 2) {
            boss.attackT += dt;
            boss.beamAng += dt * 0.9f;
            if (boss.attackT > 0.8f) {  // beam live after telegraph
                v3 bd{std::sin(boss.beamAng), 0, -std::cos(boss.beamAng)};
                float along = dot(to, bd), perp = len(to - bd * along);
                static float beamCd = 0;
                beamCd -= dt;
                if (along > 0 && perp < 1.5f && beamCd <= 0) { hurtPlayer(14, bd); beamCd = 0.35f; }
            }
            if (boss.attackT > 3.2f) boss.attack = 0;
        }
        if (boss.summonT <= 0) {
            boss.summonT = 12;
            for (int i = 0; i < 3; i++) {
                float a = rng.range(0, 2 * PI);
                v3 p = A.pos + v3{std::cos(a) * 12, 0, std::sin(a) * 12};
                p.y = terrainHeight(p.x, p.z);
                Mob& m = spawnMob(MOB_SPIKER, p, 3.0f);
                m.bossMinion = true;
                m.aggro = true;
            }
        }
    }
    // Keep inside arena, on the ground.
    v3 off = boss.pos - A.pos;
    off.y = 0;
    float ol = len(off);
    if (ol > A.radius - 3) boss.pos = A.pos + off * ((A.radius - 3) / ol);
    boss.pos.y = terrainHeight(boss.pos.x, boss.pos.z);
    boss.center = boss.pos + v3{0, boss.kind == ARENA_TYRANT ? 8.0f + std::sin(boss.t * 1.5f) * 0.8f : (boss.kind == ARENA_WARDEN ? 3.5f : 5.0f), 0};
    // Shockwave ring
    if (boss.ring >= 0) {
        float prev = boss.ring;
        boss.ring += dt * 18.0f;
        float maxR = boss.kind == ARENA_COLOSSUS ? 20.0f : 15.0f;
        if (prev < d && boss.ring >= d && P.onGround && !dead) hurtPlayer(boss.kind == ARENA_COLOSSUS ? 30.0f : 22.0f, dir);
        if (prev < 1.0f) shakeAmt = std::max(shakeAmt, clampf(1.0f - d / 40.0f, 0.15f, 0.8f));
        if (boss.ring > maxR) boss.ring = -1;
    }
}
