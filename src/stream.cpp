// Background world generation. Generating a chunk column costs 15-25 ms and each of its sections a few ms more,
// far too much for the frame: done on the main thread it stalled a frame every time a chunk came into view.
// Here worker threads (one per spare CPU thread) generate columns and sections, nearest the player first, into
// objects of their own; the main thread moves finished ones into the world once a frame (streamPump), so the
// world map and the sections in it are only ever touched by the main thread. The generator is read through a
// private copy per world (Gen is plain data, its caches are per thread), and work started for a world that has
// since been replaced (VoxelWorld::epoch) or regenerated with new knobs (Gen::key) is thrown away.
#include "bryce.h"
#include <windows.h>
#include <algorithm>
#include <bitset>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

struct Job {
    bool column = true;          // a column (and nothing else), or sections of an existing column
    int cx = 0, cz = 0;
    uint32_t epoch = 0, key = 0;
    std::shared_ptr<const Gen> gen;
    std::unique_ptr<Chunk> src;  // sections: a copy of the column data the generator reads
    std::bitset<NSEC> want;      // sections: which
    // results
    std::unique_ptr<Chunk> col;
    std::vector<std::pair<int, std::unique_ptr<Section>>> secs;
};

CRITICAL_SECTION g_cs;
CONDITION_VARIABLE g_cv;
std::vector<HANDLE> g_threads;
std::vector<Job*> g_queue, g_done;
int g_running = 0;
bool g_quit = false;
int g_pcx = 0, g_pcz = 0;  // the player's chunk (priorities), under g_cs

// main thread only
std::unordered_set<int64_t> g_colReq;
std::unordered_map<int64_t, std::bitset<NSEC>> g_secReq;
std::shared_ptr<const Gen> g_gen;
uint32_t g_genKey = 0, g_epoch = ~0u;

void run(Job& j) {
    if (j.column) {
        j.col = std::make_unique<Chunk>();
        j.col->cx = j.cx; j.col->cz = j.cz;
        j.gen->column(*j.col);
        return;
    }
    for (int s = 0; s < NSEC; s++) {
        if (!j.want[s]) continue;
        auto sec = std::make_unique<Section>();
        j.gen->fill(*j.src, s, *sec);
        sec->compact();
        j.secs.push_back({s, std::move(sec)});
    }
}

DWORD WINAPI worker(void*) {
    EnterCriticalSection(&g_cs);
    for (;;) {
        while (!g_quit && g_queue.empty()) SleepConditionVariableCS(&g_cv, &g_cs, INFINITE);
        if (g_quit) break;
        // nearest the player first (columns before sections at the same distance: sections wait on them)
        size_t best = 0;
        long bd = LONG_MAX;
        for (size_t i = 0; i < g_queue.size(); i++) {
            const Job* q = g_queue[i];
            long dx = q->cx - g_pcx, dz = q->cz - g_pcz;
            long d = (dx * dx + dz * dz) * 2 + (q->column ? 0 : 1);
            if (d < bd) { bd = d; best = i; }
        }
        Job* j = g_queue[best];
        g_queue[best] = g_queue.back();
        g_queue.pop_back();
        g_running++;
        LeaveCriticalSection(&g_cs);
        run(*j);
        EnterCriticalSection(&g_cs);
        g_running--;
        g_done.push_back(j);
    }
    LeaveCriticalSection(&g_cs);
    return 0;
}

void start() {
    if (!g_threads.empty()) return;
    InitializeCriticalSection(&g_cs);
    InitializeConditionVariable(&g_cv);
    // every CPU thread but two (the game's own and the distant terrain's), at least one, at most 8
    int n = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    n = std::max(1, std::min(8, n - 2));
    for (int i = 0; i < n; i++) {
        HANDLE h = CreateThread(nullptr, 1 << 20, worker, nullptr, 0, nullptr);
        SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);  // (the frame comes first)
        g_threads.push_back(h);
    }
    logf("world generation: %d worker threads\n", n);
}

// The generator copy and request lists follow the world: a new world or new knobs drop everything asked for.
void syncWorld() {
    if (g_epoch == W.epoch && g_gen && g_genKey == W.gen.key()) return;
    g_epoch = W.epoch;
    g_genKey = W.gen.key();
    g_gen = std::make_shared<const Gen>(W.gen);
    g_colReq.clear();
    g_secReq.clear();
    if (g_threads.empty()) return;
    EnterCriticalSection(&g_cs);
    for (Job* j : g_queue) delete j;
    g_queue.clear();
    LeaveCriticalSection(&g_cs);
}

void submit(Job* j) {
    j->epoch = g_epoch;
    j->key = g_genKey;
    j->gen = g_gen;
    EnterCriticalSection(&g_cs);
    g_queue.push_back(j);
    LeaveCriticalSection(&g_cs);
    WakeConditionVariable(&g_cv);
}

}  // namespace

void streamPump(int pcx, int pcz, int keepR) {
    start();
    syncWorld();
    std::vector<Job*> done, dropped;
    EnterCriticalSection(&g_cs);
    g_pcx = pcx; g_pcz = pcz;
    done.swap(g_done);
    // requests that fell out of range before they started are dropped
    for (size_t i = 0; i < g_queue.size();) {
        Job* q = g_queue[i];
        if (std::abs(q->cx - pcx) > keepR || std::abs(q->cz - pcz) > keepR) {
            dropped.push_back(q);
            g_queue[i] = g_queue.back();
            g_queue.pop_back();
        } else i++;
    }
    LeaveCriticalSection(&g_cs);
    for (Job* j : dropped) {
        int64_t k = colKey(j->cx, j->cz);
        if (j->column) g_colReq.erase(k);
        else if (auto it = g_secReq.find(k); it != g_secReq.end()) { it->second &= ~j->want; if (it->second.none()) g_secReq.erase(it); }
        delete j;
    }
    for (Job* j : done) {
        bool current = j->epoch == g_epoch && j->key == g_genKey;
        int64_t k = colKey(j->cx, j->cz);
        if (j->column) {
            if (current) {
                g_colReq.erase(k);
                if (!W.chunks.count(k)) W.chunks[k] = std::move(j->col);  // (unless the game made it itself meanwhile)
            }
        } else if (current) {
            if (auto it = g_secReq.find(k); it != g_secReq.end()) { it->second &= ~j->want; if (it->second.none()) g_secReq.erase(it); }
            if (Chunk* c = W.chunk(j->cx, j->cz, false))
                for (auto& s : j->secs)
                    if (!c->sec[s.first]) c->sec[s.first] = std::move(s.second);
        }
        delete j;
    }
}

bool streamColumn(int cx, int cz) {
    int64_t k = colKey(cx, cz);
    if (W.chunks.count(k)) return true;
    if (!chunkInWorld(cx, cz)) { W.chunk(cx, cz); return true; }  // (beyond the edge: empty, nothing to generate)
    if (g_colReq.insert(k).second) {
        Job* j = new Job;
        j->column = true; j->cx = cx; j->cz = cz;
        submit(j);
    }
    return false;
}

bool streamSections(Chunk& c, const bool need[NSEC]) {
    if (c.outside) return true;
    std::bitset<NSEC> miss;
    for (int s = 0; s < NSEC; s++) if (need[s] && !c.sec[s]) miss.set(s);
    if (miss.none()) return true;
    std::bitset<NSEC>& req = g_secReq[colKey(c.cx, c.cz)];
    std::bitset<NSEC> ask = miss & ~req;
    if (ask.any()) {
        req |= ask;
        Job* j = new Job;
        j->column = false; j->cx = c.cx; j->cz = c.cz; j->want = ask;
        // the column data the generator reads (never the live chunk: it may be unloaded meanwhile)
        auto& s = j->src = std::make_unique<Chunk>();
        s->cx = c.cx; s->cz = c.cz;
        std::copy(std::begin(c.col), std::end(c.col), std::begin(s->col));
        std::copy(std::begin(c.skyTop), std::end(c.skyTop), std::begin(s->skyTop));
        s->deco = c.deco;
        s->minGround = c.minGround; s->maxTop = c.maxTop;
        submit(j);
    }
    return false;
}

int streamBusy() {
    if (g_threads.empty()) return 0;
    EnterCriticalSection(&g_cs);
    int n = (int)g_queue.size() + g_running + (int)g_done.size();
    LeaveCriticalSection(&g_cs);
    return n;
}

void streamShutdown() {
    if (g_threads.empty()) return;
    EnterCriticalSection(&g_cs);
    g_quit = true;
    LeaveCriticalSection(&g_cs);
    WakeAllConditionVariable(&g_cv);
    WaitForMultipleObjects((DWORD)g_threads.size(), g_threads.data(), TRUE, 10000);
    for (HANDLE h : g_threads) CloseHandle(h);
    g_threads.clear();
    for (Job* j : g_queue) delete j;
    for (Job* j : g_done) delete j;
    g_queue.clear();
    g_done.clear();
}
