// Randomized-restart ANF+CSE synthesis search for the CSA block S-box.
//
// The deterministic greedy in sbox/anf_cse.py (Boyar-Peralta AND stage +
// Paar XOR stage) gives 666 ops; ties-only randomized restarts in Python
// reach 660 in ~200s.  This program is the same search in C++ with
// threads, a wider exploration portfolio (each thread uses a different
// candidate-window "temperature"), and iterated local search (restarts
// copy a random prefix of the incumbent best's greedy choices, then
// diverge), so it can run millions of restarts per minute.
//
// Cost model: 2-input word ops.  Total = #AND + #sharedXOR + chain XORs.
//
// Output (stdout): the best circuit found, as
//     G <op> <a> <b>       op is AND or XOR; signal ids: 0..7 = inputs,
//                          8 = constant ones, 9.. = gates in order
//     S <bit> <ids...>     XOR-terms of output bit (ids as above)
// plus progress on stderr.  anf_cse.py --from-search <file> verifies
// this against the S-box truth table, schedules it and emits the
// BOOLMODE 12 body.
//
// Build:  g++ -O2 -std=c++17 -pthread sbox/block_sbox_search.cpp -o /tmp/bss
// Run:    /tmp/bss <seconds> <threads> > best.txt
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

static const uint8_t SBOX[256] = {
    0x3a,0xea,0x68,0xfe,0x33,0xe9,0x88,0x1a,0x83,0xcf,0xe1,0x7f,0xba,0xe2,0x38,0x12,
    0xe8,0x27,0x61,0x95,0x0c,0x36,0xe5,0x70,0xa2,0x06,0x82,0x7c,0x17,0xa3,0x26,0x49,
    0xbe,0x7a,0x6d,0x47,0xc1,0x51,0x8f,0xf3,0xcc,0x5b,0x67,0xbd,0xcd,0x18,0x08,0xc9,
    0xff,0x69,0xef,0x03,0x4e,0x48,0x4a,0x84,0x3f,0xb4,0x10,0x04,0xdc,0xf5,0x5c,0xc6,
    0x16,0xab,0xac,0x4c,0xf1,0x6a,0x2f,0x3c,0x3b,0xd4,0xd5,0x94,0xd0,0xc4,0x63,0x62,
    0x71,0xa1,0xf9,0x4f,0x2e,0xaa,0xc5,0x56,0xe3,0x39,0x93,0xce,0x65,0x64,0xe4,0x58,
    0x6c,0x19,0x42,0x79,0xdd,0xee,0x96,0xf6,0x8a,0xec,0x1e,0x85,0x53,0x45,0xde,0xbb,
    0x7e,0x0a,0x9a,0x13,0x2a,0x9d,0xc2,0x5e,0x5a,0x1f,0x32,0x35,0x9c,0xa8,0x73,0x30,
    0x29,0x3d,0xe7,0x92,0x87,0x1b,0x2b,0x4b,0xa5,0x57,0x97,0x40,0x15,0xe6,0xbc,0x0e,
    0xeb,0xc3,0x34,0x2d,0xb8,0x44,0x25,0xa4,0x1c,0xc7,0x23,0xed,0x90,0x6e,0x50,0x00,
    0x99,0x9e,0x4d,0xd9,0xda,0x8d,0x6f,0x5f,0x3e,0xd7,0x21,0x74,0x86,0xdf,0x6b,0x05,
    0x8e,0x5d,0x37,0x11,0xd2,0x28,0x75,0xd6,0xa7,0x77,0x24,0xbf,0xf0,0xb0,0x02,0xb7,
    0xf8,0xfc,0x81,0x09,0xb1,0x01,0x76,0x91,0x7d,0x0f,0xc8,0xa0,0xf2,0xcb,0x78,0x60,
    0xd1,0xf7,0xe0,0xb5,0x98,0x22,0xb3,0x20,0x1d,0xa6,0xdb,0x7b,0x59,0x9f,0xae,0x31,
    0xfb,0xd3,0xb6,0xca,0x43,0x72,0x07,0xf4,0xd8,0x41,0x14,0x55,0x0d,0x54,0x8b,0xb9,
    0xad,0x46,0x0b,0xaf,0x80,0x52,0x2c,0xfa,0x8c,0x89,0x66,0xfd,0xb2,0xa9,0x9b,0xc0,
};

static const int CONST_ID = 8;
static const int MAXSIG  = 1024;

struct Circuit {
    int nops = 0;
    std::vector<int> gop, ga, gb;          // gates (0=AND,1=XOR), ids 9+k
    std::vector<std::vector<int>> out;     // per-output term sets
};

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 2654435761u + 0x9e3779b97f4a7c15ull) {}
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    int pick(int n) { return (int)(next() % (uint64_t)n); }
};

static int monos[8][257];
static int nmonos[8];
static int dmono[300];
static int fanof[300];
static int ndmono;

static void init_anf()
{
    static int g[256];
    static bool seen[256];
    for (int b = 0; b < 8; b++) {
        for (int x = 0; x < 256; x++) g[x] = (SBOX[x] >> b) & 1;
        for (int i = 0; i < 8; i++)
            for (int x = 0; x < 256; x++)
                if (x & (1 << i)) g[x] ^= g[x ^ (1 << i)];
        int n = 0;
        for (int m = 0; m < 256; m++)
            if (g[m]) monos[b][n++] = m;
        nmonos[b] = n;
        for (int i = 0; i < n; i++) {
            int m = monos[b][i];
            if (!seen[m]) { seen[m] = true; dmono[ndmono++] = m; }
        }
    }
    for (int b = 0; b < 8; b++)
        for (int i = 0; i < nmonos[b]; i++) {
            for (int j = 0; j < ndmono; j++)
                if (dmono[j] == monos[b][i]) { fanof[j]++; break; }
        }
}

// scratch lives in a heap-allocated per-worker instance: large thread_local
// arrays go into glibc's static TLS block, which is carved out of the
// pthread stack area - 8MB of TLS against an 8MB stack overflows instantly.
struct SearchCtx {
    int work[300][24];
    int wlen[300];
    int outs[8][320];
    int olen[8];
    int flat[MAXSIG * MAXSIG];
    int xflat[MAXSIG * MAXSIG];

    Circuit run(double wfa, double wfx, Rng& rng,
                const int* pU, const int* pV, int copyK)
    {
        Circuit c;
        int nsig = 9;
        for (int i = 0; i < ndmono; i++) {
            int m = dmono[i];
            int n = 0;
            if (m == 0) work[i][n++] = CONST_ID;
            else for (int v = 0; v < 8; v++) if (m & (1 << v)) work[i][n++] = v;
            wlen[i] = n;
        }
        std::vector<int> touch;
        int iter = 0;
        while (true) {
            touch.clear();
            for (int i = 0; i < ndmono; i++) {
                if (wlen[i] < 2) continue;
                int w = fanof[i];
                for (int a = 0; a < wlen[i]; a++)
                    for (int b = a + 1; b < wlen[i]; b++) {
                        int u = work[i][a], v = work[i][b];
                        if (u > v) { int t = u; u = v; v = t; }
                        int key = u * MAXSIG + v;
                        if (flat[key] == 0) touch.push_back(key);
                        flat[key] += w;
                    }
            }
            int maxw = 0;
            for (int key : touch) if (flat[key] > maxw) maxw = flat[key];
            int u = -1, v = -1;
            if (maxw == 0) break;
            if (iter < copyK && pU && pV) {
                u = pU[iter]; v = pV[iter];
                if (u > v) { int t = u; u = v; v = t; }
                int key = u * MAXSIG + v;
                bool ok = flat[key] > 0;
                if (!ok) { u = -1; v = -1; }
            }
            if (u < 0) {
                int thr = (int)(wfa * maxw);
                int nc = 0;
                for (int key : touch) if (flat[key] >= thr) nc++;
                int pick = rng.pick(nc);
                for (int key : touch)
                    if (flat[key] >= thr && pick-- == 0) {
                        u = key / MAXSIG; v = key % MAXSIG; break;
                    }
            }
            for (int key : touch) flat[key] = 0;
            int w_id = nsig++;
            c.gop.push_back(0); c.ga.push_back(u); c.gb.push_back(v);
            for (int i = 0; i < ndmono; i++) {
                int pu = -1, pv = -1;
                for (int a = 0; a < wlen[i]; a++) {
                    if (work[i][a] == u) pu = a;
                    if (work[i][a] == v) pv = a;
                }
                if (pu >= 0 && pv >= 0) {
                    int last = --wlen[i];
                    if (pu != last) work[i][pu] = work[i][last];
                    pv = -1;
                    for (int a = 0; a < wlen[i]; a++) if (work[i][a] == v) pv = a;
                    if (pv >= 0) {
                        int last2 = --wlen[i];
                        work[i][pv] = work[i][last2];
                    }
                    work[i][wlen[i]++] = w_id;
                }
            }
            iter++;
        }
        for (int b = 0; b < 8; b++) {
            int n = 0;
            for (int i = 0; i < nmonos[b]; i++) {
                int m = monos[b][i];
                int di = -1;
                for (int j = 0; j < ndmono; j++) if (dmono[j] == m) { di = j; break; }
                for (int a = 0; a < wlen[di]; a++) outs[b][n++] = work[di][a];
            }
            olen[b] = n;
        }
        std::vector<int> xtouch;
        while (true) {
            xtouch.clear();
            for (int b = 0; b < 8; b++)
                for (int a = 0; a < olen[b]; a++)
                    for (int d = a + 1; d < olen[b]; d++) {
                        int s1 = outs[b][a], s2 = outs[b][d];
                        if (s1 > s2) { int t = s1; s1 = s2; s2 = t; }
                        int key = s1 * MAXSIG + s2;
                        if (xflat[key] == 0) xtouch.push_back(key);
                        xflat[key]++;
                    }
            int maxk = 0;
            for (int key : xtouch) if (xflat[key] > maxk) maxk = xflat[key];
            if (maxk < 2) {
                for (int key : xtouch) xflat[key] = 0;
                break;
            }
            int thr = (int)(wfx * maxk);
            if (thr < 2) thr = 2;
            int nc = 0;
            for (int key : xtouch) if (xflat[key] >= thr) nc++;
            int pick = rng.pick(nc);
            int u = -1, v = -1;
            for (int key : xtouch)
                if (xflat[key] >= thr && pick-- == 0) {
                    u = key / MAXSIG; v = key % MAXSIG; break;
                }
            for (int key : xtouch) xflat[key] = 0;
            int t = nsig++;
            c.gop.push_back(1); c.ga.push_back(u); c.gb.push_back(v);
            for (int b = 0; b < 8; b++) {
                int pu = -1, pv = -1;
                for (int a = 0; a < olen[b]; a++) {
                    if (outs[b][a] == u) pu = a;
                    if (outs[b][a] == v) pv = a;
                }
                if (pu >= 0 && pv >= 0) {
                    int last = --olen[b];
                    if (pu != last) outs[b][pu] = outs[b][last];
                    pv = -1;
                    for (int a = 0; a < olen[b]; a++) if (outs[b][a] == v) pv = a;
                    if (pv >= 0) {
                        int last2 = --olen[b];
                        outs[b][pv] = outs[b][last2];
                    }
                    outs[b][olen[b]++] = t;
                }
            }
        }
        int ands = 0, shared = 0;
        for (size_t k = 0; k < c.gop.size(); k++) {
            if (c.gop[k] == 0) ands++; else shared++;
        }
        int chain = 0;
        for (int b = 0; b < 8; b++) chain += (olen[b] > 0) ? olen[b] - 1 : 0;
        c.nops = ands + shared + chain;
        c.out.resize(8);
        for (int b = 0; b < 8; b++)
            c.out[b].assign(outs[b], outs[b] + olen[b]);
        return c;
    }
};

static bool verify(const Circuit& c)
{
    static int val[4200];   // benign: each x loop fully overwrites
    for (int x = 0; x < 256; x++) {
        for (int i = 0; i < 8; i++) val[i] = (x >> i) & 1;
        val[CONST_ID] = 1;
        for (size_t k = 0; k < c.gop.size(); k++) {
            int r = c.gop[k] == 0 ? (val[c.ga[k]] & val[c.gb[k]])
                                 : (val[c.ga[k]] ^ val[c.gb[k]]);
            val[9 + (int)k] = r;
        }
        int out = 0;
        for (int b = 0; b < 8; b++) {
            int t = 0;
            for (int id : c.out[b])
                t ^= id < 9 ? val[id] : val[9 + (id - 9)];
            out |= t << b;
        }
        if (out != SBOX[x]) return false;
    }
    return true;
}

static std::mutex mtx;
static Circuit bestC;
static std::vector<int> bestPrefixU, bestPrefixV;
static std::atomic<long> total_runs{0};
static std::atomic<int> bestOps{100000};

static void worker(int tid, int seconds, double wfa, double wfx)
{
    Rng rng(0x1234 + (uint64_t)tid);
    SearchCtx* ctx = new SearchCtx();   // ~8.5MB scratch, off the stack
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    int lpU[4096], lpV[4096];
    while (std::chrono::steady_clock::now() < deadline) {
        const int* pu = nullptr; const int* pv = nullptr;
        int copyK = 0;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (!bestPrefixU.empty() && (rng.next() % 100) < 40) {
                int want = rng.pick((int)bestPrefixU.size() + 1);
                if (want > 4096) want = 4096;
                memcpy(lpU, bestPrefixU.data(), want * sizeof(int));
                memcpy(lpV, bestPrefixV.data(), want * sizeof(int));
                pu = lpU; pv = lpV; copyK = want;
            }
        }
        Circuit c = ctx->run(wfa, wfx, rng, pu, pv, copyK);
        total_runs++;
        if (c.nops < bestOps.load()) {
            std::lock_guard<std::mutex> lk(mtx);
            if (c.nops < bestOps.load() && verify(c)) {
                bestOps = c.nops;
                bestC = c;
                bestPrefixU.clear(); bestPrefixV.clear();
                for (size_t k = 0; k < c.gop.size() && c.gop[k] == 0; k++) {
                    int a = c.ga[k], b = c.gb[k];
                    if (a > b) { int t = a; a = b; b = t; }
                    bestPrefixU.push_back(a); bestPrefixV.push_back(b);
                }
                fprintf(stderr, "  new best: %d ops (%d gates)\n",
                        c.nops, (int)c.gop.size());
            }
        }
    }
    delete ctx;
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <seconds> <threads>\n", argv[0]);
        return 1;
    }
    int seconds = atoi(argv[1]);
    int nthreads = atoi(argv[2]);
    init_anf();

    const double ports[][2] = {
        {1.0, 1.0}, {1.0, 0.75}, {0.9, 0.9}, {0.85, 1.0},
        {0.75, 0.75}, {0.9, 0.6}, {0.7, 0.9}, {0.6, 0.7},
        {1.0, 0.9}, {0.8, 0.8}, {0.95, 0.95}, {0.65, 0.85},
    };
    std::vector<std::thread> th;
    for (int i = 0; i < nthreads; i++)
        th.emplace_back(worker, i, seconds,
                        ports[i % 12][0], ports[i % 12][1]);
    for (auto& t : th) t.join();

    fprintf(stderr, "total restarts: %ld, best %d ops\n",
            total_runs.load(), bestOps.load());
    printf("# ops %d\n", bestOps.load());
    for (size_t k = 0; k < bestC.gop.size(); k++)
        printf("G %s %d %d\n", bestC.gop[k] == 0 ? "AND" : "XOR",
               bestC.ga[k], bestC.gb[k]);
    for (int b = 0; b < 8; b++) {
        printf("S %d", b);
        for (int id : bestC.out[b]) printf(" %d", id);
        printf("\n");
    }
    return 0;
}
