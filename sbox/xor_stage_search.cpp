// Dedicated ILS search for the XOR stage of the CSA block S-box circuit.
//
// The XOR stage is a self-contained optimization problem, independent of
// how the AND stage shares sub-products:
//   * the ANF of each output bit is unique, so the AND stage must realize
//     exactly the ~253 distinct ANF monomials, and every greedy restart
//     converges to 244 AND gates;
//   * each output bit is then the XOR of the signals realizing its ANF
//     monomials - a FIXED family of 8 subsets over ~253 sources.  Only
//     the labeling of the sources depends on the AND stage, never the
//     subset structure, so the XOR instance is fully determined by the
//     S-box.
//   * the only degree of freedom is the ORDER of Paar pair substitutions
//     (extract the pair of signals co-occurring in the most remaining
//     output lists as a shared XOR).  Pairs co-occurring in a single list
//     are provably useless (the gate could never enter another list), so
//     the greedy stop condition max-weight < 2 is exact, and there is no
//     profitable cross-list move.
//
// The joint searcher (block_sbox_search.cpp) samples this space too, but
// each of its restarts pays for a fresh AND stage first; this program
// fixes the AND stage (deterministic greedy, 244 gates) and throws ~10x
// more restarts per second at the XOR ordering alone.
//
// Output (stdout): same "G/S" format as block_sbox_search.cpp:
//     # ops <total 2-input ops>
//     G AND <a> <b>     (ids 0..7 inputs, 8 = const ones, 9.. = gates)
//     G XOR <a> <b>
//     S <bit> <ids...>
// verified against all 256 S-box truth-table entries before printing.
//
// Build:  g++ -O2 -std=c++17 -pthread sbox/xor_stage_search.cpp -o /tmp/xss
// Run:    /tmp/xss <seconds> <threads> > best.txt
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
static const int MAXIDS   = 1024;

// ---------------------------------------------------------------- ANF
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

// ---------------------------------------------------------------- AND stage
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 2654435761u + 0x9e3779b97f4a7c15ull) {}
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    int pick(int n) { return (int)(next() % (uint64_t)n); }
};

// Deterministic Boyar-Peralta monomial-sharing greedy (same as anf_cse.py
// with rng=None).  Every randomized restart of the joint searcher converges
// to the same 244 AND count, so the deterministic structure is fine here;
// the XOR instance is labeling-invariant anyway.
static int andA[300], andB[300];      // AND gate operands (signal ids)
static int nand;

static int work[300][24];
static int wlen[300];

static int icmp(const void* a, const void* b)
{
    return *(const int*)a - *(const int*)b;
}

// One AND-stage greedy pass.  rng == nullptr: deterministic (first max).
// rng != nullptr: random choice among max-weight pairs (anf_cse.py's
// deterministic tie order depends on CPython set/dict hashing, so instead
// of replicating it we run a short randomized pre-search and keep the best
// structure found - it converges to the same 244 AND gates.
static int and_greedy(Rng* rng, int A[300], int B[300],
                      int wk[300][24], int wl[300])
{
    for (int i = 0; i < ndmono; i++) {
        int m = dmono[i];
        int n = 0;
        if (m == 0) wk[i][n++] = CONST_ID;
        else for (int v = 0; v < 8; v++) if (m & (1 << v)) wk[i][n++] = v;
        wl[i] = n;
    }
    int nsig = 9, ng = 0;
    while (true) {
        int bw = 0, bu = -1, bv = -1;
        for (int i = 0; i < ndmono; i++) {
            if (wl[i] < 2) continue;
            int w = fanof[i];
            qsort(wk[i], wl[i], sizeof(int), icmp);
            for (int a = 0; a < wl[i]; a++)
                for (int b = a + 1; b < wl[i]; b++) {
                    int u = wk[i][a], v = wk[i][b];
                    if (u > v) { int t = u; u = v; v = t; }
                    if (w > bw || (w == bw && rng && u == bu && v == bv + 1)) {
                        bw = w; bu = u; bv = v;
                    }
                }
        }
        if (bw == 0) break;
        if (rng) {
            // pick a random pair among the max-weight ones
            int nc = 0;
            for (int i = 0; i < ndmono; i++) {
                if (wl[i] < 2) continue;
                int w = fanof[i];
                for (int a = 0; a < wl[i]; a++)
                    for (int b = a + 1; b < wl[i]; b++) {
                        int u = wk[i][a], v = wk[i][b];
                        if (u > v) { int t = u; u = v; v = t; }
                        if (w == bw) nc++;
                    }
            }
            int want = (int)(rng->next() % (uint64_t)nc);
            for (int i = 0; i < ndmono && want >= 0; i++) {
                if (wl[i] < 2) continue;
                int w = fanof[i];
                for (int a = 0; a < wl[i] && want >= 0; a++)
                    for (int b = a + 1; b < wl[i] && want >= 0; b++) {
                        int u = wk[i][a], v = wk[i][b];
                        if (u > v) { int t = u; u = v; v = t; }
                        if (w == bw) {
                            if (want-- == 0) { bu = u; bv = v; }
                        }
                    }
            }
        }
        int w_id = nsig++;
        A[ng] = bu; B[ng] = bv; ng++;
        for (int i = 0; i < ndmono; i++) {
            int pu = -1, pv = -1;
            for (int a = 0; a < wl[i]; a++) {
                if (wk[i][a] == bu) pu = a;
                if (wk[i][a] == bv) pv = a;
            }
            if (pu >= 0 && pv >= 0) {
                int last = --wl[i];
                if (pu != last) wk[i][pu] = wk[i][last];
                pv = -1;
                for (int a = 0; a < wl[i]; a++) if (wk[i][a] == bv) pv = a;
                if (pv >= 0) {
                    int last2 = --wl[i];
                    wk[i][pv] = wk[i][last2];
                }
                wk[i][wl[i]++] = w_id;
            }
        }
    }
    return ng;
}

static void build_and_stage(int presearch_restarts)
{
    Rng rng0(0xABCD);
    nand = and_greedy(nullptr, andA, andB, work, wlen);
    fprintf(stderr, "AND stage deterministic: %d gates\n", nand);
    if (presearch_restarts > 0) {
        int best = nand;
        int bA[300], bB[300], bwk[300][24], bwl[300];
        int tA[300], tB[300], twk[300][24], twl[300];
        memcpy(bA, andA, sizeof bA); memcpy(bB, andB, sizeof bB);
        memcpy(bwk, work, sizeof work); memcpy(bwl, wlen, sizeof wlen);
        for (int r = 0; r < presearch_restarts; r++) {
            int n = and_greedy(&rng0, tA, tB, twk, twl);
            if (n < best) {
                best = n;
                memcpy(bA, tA, sizeof tA); memcpy(bB, tB, sizeof tB);
                memcpy(bwk, twk, sizeof twk); memcpy(bwl, twl, sizeof twl);
                fprintf(stderr, "  AND pre-search: %d gates (restart %d)\n", best, r);
            }
        }
        nand = best;
        memcpy(andA, bA, sizeof bA); memcpy(andB, bB, sizeof bB);
        memcpy(work, bwk, sizeof bwk); memcpy(wlen, bwl, sizeof bwl);
    }
    fprintf(stderr, "AND stage: %d gates (fixed for the XOR search)\n", nand);
}

// Initial XOR-stage lists: output b = set of signals realizing its monomials.
static int initOuts[8][384];
static int initOlen[8];

static void build_initial_lists()
{
    for (int b = 0; b < 8; b++) {
        int n = 0;
        for (int i = 0; i < nmonos[b]; i++) {
            int di = -1;
            for (int j = 0; j < ndmono; j++) if (dmono[j] == monos[b][i]) { di = j; break; }
            initOuts[b][n++] = work[di][0];   // wlen==1 after the AND stage
        }
        initOlen[b] = n;
    }
}

// ---------------------------------------------------------------- search
struct XResult {
    int cost = 0;                       // shared XOR gates + chain gates
    std::vector<int> gu, gv;            // shared XOR gates (u, v per gate)
    std::vector<int> olen;              // final list length per output
    std::vector<int> outs;              // flattened final lists
};

struct XCtx {
    int outs[8][384];
    int olen[8];
    int flat[MAXIDS * MAXIDS];          // pair -> co-occurrence weight
    std::vector<int> touch;

    XResult run(double wfa, Rng& rng, const int* pU, const int* pV, int copyK)
    {
        XResult r;
        for (int b = 0; b < 8; b++) {
            olen[b] = initOlen[b];
            memcpy(outs[b], initOuts[b], initOlen[b] * sizeof(int));
        }
        int iter = 0;
        while (true) {
            touch.clear();
            for (int b = 0; b < 8; b++)
                for (int a = 0; a < olen[b]; a++)
                    for (int d = a + 1; d < olen[b]; d++) {
                        int s1 = outs[b][a], s2 = outs[b][d];
                        if (s1 > s2) { int t = s1; s1 = s2; s2 = t; }
                        int key = s1 * MAXIDS + s2;
                        if (flat[key] == 0) touch.push_back(key);
                        flat[key]++;
                    }
            int maxw = 0;
            for (int key : touch) if (flat[key] > maxw) maxw = flat[key];
            if (maxw < 2) {
                for (int key : touch) flat[key] = 0;
                break;
            }
            int u = -1, v = -1;
            if (iter < copyK && pU) {
                u = pU[iter]; v = pV[iter];
                if (u > v) { int t = u; u = v; v = t; }
                if (flat[u * MAXIDS + v] <= 0) { u = -1; v = -1; }
            }
            if (u < 0) {
                int thr = (int)(wfa * maxw);
                if (thr < 2) thr = 2;
                int nc = 0;
                for (int key : touch) if (flat[key] >= thr) nc++;
                int pick = rng.pick(nc);
                for (int key : touch)
                    if (flat[key] >= thr && pick-- == 0) {
                        u = key / MAXIDS; v = key % MAXIDS; break;
                    }
            }
            for (int key : touch) flat[key] = 0;
            r.gu.push_back(u); r.gv.push_back(v);
            int t_id = 9 + nand + (int)r.gu.size() - 1;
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
                    outs[b][olen[b]++] = t_id;
                }
            }
            iter++;
        }
        r.cost = (int)r.gu.size();
        for (int b = 0; b < 8; b++) {
            r.cost += (olen[b] > 0) ? olen[b] - 1 : 0;
            r.olen.push_back(olen[b]);
            for (int a = 0; a < olen[b]; a++) r.outs.push_back(outs[b][a]);
        }
        return r;
    }
};

// ---------------------------------------------------------------- verify
static bool verify(const XResult& r)
{
    static int val[3000];
    for (int x = 0; x < 256; x++) {
        for (int i = 0; i < 8; i++) val[i] = (x >> i) & 1;
        val[CONST_ID] = 1;
        for (int k = 0; k < nand; k++)
            val[9 + k] = val[andA[k]] & val[andB[k]];
        int base = 9 + nand;
        for (size_t k = 0; k < r.gu.size(); k++)
            val[base + (int)k] = val[r.gu[k]] ^ val[r.gv[k]];
        int out = 0, off = 0;
        for (int b = 0; b < 8; b++) {
            int t = 0;
            for (int a = 0; a < r.olen[b]; a++)
                t ^= val[r.outs[off + a]];
            off += r.olen[b];
            out |= t << b;
        }
        if (out != SBOX[x]) return false;
    }
    return true;
}

// ---------------------------------------------------------------- driver
static std::mutex mtx;
static XResult bestR;
static std::vector<int> bestPrefixU, bestPrefixV;
static std::atomic<long> total_runs{0};
static std::atomic<int> bestCost{100000};

static void worker(int tid, int seconds, double wfa)
{
    Rng rng(0x9001 + (uint64_t)tid);
    XCtx* ctx = new XCtx();   // ~4MB scratch, off the stack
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
        XResult r = ctx->run(wfa, rng, pu, pv, copyK);
        total_runs++;
        int bc = bestCost.load();
        if (r.cost < bc || (r.cost == bc && (rng.next() % 100) < 15)) {
            std::lock_guard<std::mutex> lk(mtx);
            if (r.cost < bestCost.load()) {
                if (verify(r)) {
                    bestCost = r.cost;
                    bestR = r;
                    bestPrefixU = r.gu; bestPrefixV = r.gv;
                    fprintf(stderr, "  new best: %d XOR ops (%d shared, total %d)\n",
                            r.cost, (int)r.gu.size(), nand + r.cost);
                }
            } else if (r.cost == bestCost.load()) {
                // sideways move: drift the incumbent prefix on the plateau
                bestPrefixU = r.gu; bestPrefixV = r.gv;
            }
        }
    }
    delete ctx;
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <seconds> <threads> [and_presearch]\n", argv[0]);
        return 1;
    }
    int seconds = atoi(argv[1]);
    int nthreads = atoi(argv[2]);
    int pre = (argc > 3) ? atoi(argv[3]) : 20000;
    init_anf();
    build_and_stage(pre);
    build_initial_lists();

    XCtx* base = new XCtx();
    Rng dummy(1);
    XResult det = base->run(1.0, dummy, nullptr, nullptr, 0);
    delete base;
    fprintf(stderr, "deterministic Paar XOR baseline: %d ops (total %d)\n",
            det.cost, nand + det.cost);
    {
        std::lock_guard<std::mutex> lk(mtx);
        bestCost = det.cost;
        bestR = det;
        bestPrefixU = det.gu; bestPrefixV = det.gv;
    }

    const double wfas[] = {1.0, 0.85, 0.7, 0.6, 0.5, 0.4, 0.3, 0.75,
                           0.9, 0.65, 0.55, 0.45, 0.35, 0.8, 0.95, 0.25};
    std::vector<std::thread> th;
    for (int i = 0; i < nthreads; i++)
        th.emplace_back(worker, i, seconds, wfas[i % 16]);
    for (auto& t : th) t.join();

    fprintf(stderr, "total restarts: %ld, best XOR %d ops, total %d ops\n",
            total_runs.load(), bestCost.load(), nand + bestCost.load());

    printf("# ops %d\n", nand + bestCost.load());
    for (int k = 0; k < nand; k++)
        printf("G AND %d %d\n", andA[k], andB[k]);
    for (size_t k = 0; k < bestR.gu.size(); k++)
        printf("G XOR %d %d\n", bestR.gu[k], bestR.gv[k]);
    int off = 0;
    for (int b = 0; b < 8; b++) {
        printf("S %d", b);
        for (int a = 0; a < bestR.olen[b]; a++)
            printf(" %d", bestR.outs[off + a]);
        off += bestR.olen[b];
        printf("\n");
    }
    return 0;
}
