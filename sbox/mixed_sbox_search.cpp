// Threaded ILS synthesis of the DVB-CSA block S-box as a GENERAL mixed
// AND/XOR circuit.
//
// sbox/block_sox_search.cpp searches the restricted "monomial" family: AND
// operands may only be inputs or other AND outputs, so every signal feeding
// the final XOR stage is a pure ANF monomial.  The committed best of that
// family is 657 total 2-input ops (244 AND + 413 XOR), and a dedicated
// XOR-ordering search proved ~412-413 XOR is close to its floor.  This tool
// searches the far richer GENERAL mixed family: an AND gate may take ANY
// existing signal - including XOR intermediates and their negations - as
// an operand.
//
// Representation: every signal is a 256-bit truth table (4 x uint64_t).
// Pool = 8 input bits + all-ones constant + created gates; pool index ==
// final signal id (0..7 inputs, 8 const, 9+k = k-th gate in file order).
// Targets = the 8 output-bit truth tables.
//
// Three phases per restart:
//
//   A. Mixed greedy (the general-family differentiator): a candidate
//      z = op(u,v) (op in {AND, XOR}; ordered pairs from a restricted
//      active set - K most recent signals, the M signals closest to each
//      target, and the 9 base signals - crossed with the whole pool) is
//      scored by distance progress:
//          score(z) = sum over targets b of max(0, d_b - dist_b(z)),
//      where d_b is the best pool-to-target distance (maintained exactly
//      over all 1- and 2-term pool combinations as gates are added) and
//      dist_b(z) is the distance of z itself, or - since the linear
//      endgame expresses targets as XORs of MANY pool signals - of z
//      XORed with the signals currently closest to t_b.  The best-scoring
//      gate is added, randomized among near-best (per-thread threshold
//      "temperature").  Phase A ends at the first stall (no candidate
//      improves any distance), at an early-stop distance threshold
//      (portfolio), or at the gate cap.
//
//   B. Lazy restricted-family completion (ported from
//      block_sox_search.cpp's AND stage): compute each output's ANF
//      (Moebius); for every distinct monomial that Phase A's span can NOT
//      already represent (Gaussian reduction over the incremental GF(2)
//      basis, kept with combination masks as gates are added) with at
//      most REPCAP terms, build it with the classic fanout-weighted
//      shared-pair extraction over the remaining monomial work-sets.
//      This guarantees span coverage: each target is the XOR of its ANF
//      monomials, so once every needed monomial is in the span, the
//      endgame must succeed.  Randomized among near-max like Phase A.
//
//   C. Linear endgame: express each target as an XOR of pool signals -
//      the best (smallest support) of the exact-hit / exact-pair /
//      plain-echelon / RREF solutions, or the structural ANF solution
//      (per-target XOR of the monomial representations built above) -
//      then Paar-style shared-XOR extraction (ported from
//      block_sox_search.cpp's XOR stage).  Total = gates + shared XORs +
//      chain XORs.  Gates unreachable from the final expressions are
//      pruned (and renumbered) before costing, so junk Phase-A gates that
//      the endgame does not use cost nothing.
//
// ILS: threads run a temperature portfolio; restarts replay a random
// prefix of the incumbent's gate choice sequence - across phases A and B
// (replay skips candidate scoring, so it is cheap and exact) - and then
// diverge.
//
// Output (stdout): best circuit in the G/S format consumed by
//   python3 anf_cse.py --from-search <file>
// i.e. line 1 "# ops <n>"; "G AND|XOR <a> <b>" with ids 0..7 = input bits,
// 8 = constant ones, 9+k = k-th gate in file order (DAG order); "S <bit>
// <ids...>" = XOR of the listed signals.  A candidate must pass a full
// 256-entry truth-table simulation before it can become the incumbent.
//
// Build: g++ -O2 -std=c++17 -pthread sbox/mixed_sbox_search.cpp -o /tmp/mss
// Run:   /tmp/mss <seconds> <threads> > best.txt     (progress on stderr)
// Debug: MSS_DEBUG=1 prints failed-restart diagnostics.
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
static const int SIG_CAP  = 640;                  // pool capacity: 9 + gates
static const int A_MAX    = 160;                  // Phase-A (mixed) gate cap
static const int B_MAX    = 420;                  // Phase-B (monomial) gate cap
static const int MAXID    = 896;                  // max id incl. Paar XORs
static const int PAAR_MAX = 300;                  // shared-XOR extraction cap
static const int MASKW    = (SIG_CAP + 63) / 64;   // GE mask words (10)
static const int ACT_CAP  = 96;                   // active-set members
static const int NCANDCAP = 81920;                // candidate storage
static const int REPCAP   = 12;                   // max terms for "covered"

struct TT { uint64_t w[4]; };

static inline int pcxor(const TT& a, const TT& b)
{
    return __builtin_popcountll(a.w[0] ^ b.w[0]) + __builtin_popcountll(a.w[1] ^ b.w[1])
         + __builtin_popcountll(a.w[2] ^ b.w[2]) + __builtin_popcountll(a.w[3] ^ b.w[3]);
}

static inline int pc3(const TT& t, const TT& a, const TT& b)
{
    return __builtin_popcountll(t.w[0] ^ a.w[0] ^ b.w[0])
         + __builtin_popcountll(t.w[1] ^ a.w[1] ^ b.w[1])
         + __builtin_popcountll(t.w[2] ^ a.w[2] ^ b.w[2])
         + __builtin_popcountll(t.w[3] ^ a.w[3] ^ b.w[3]);
}

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 2654435761u + 0x9e3779b97f4a7c15ull) {}
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    int pick(int n) { return (int)(next() % (uint64_t)n); }
};

struct Choice { int op, u, v; };   // one gate decision (op 0=AND, 1=XOR)

struct Circuit {
    int nops = 1 << 29;            // sentinel "failed" until assembled
    int ngates = 0, nand = 0, nchain = 0, na = 0, nb = 0;
    std::vector<int> gop, ga, gb;
    std::vector<std::vector<int>> out;
};

// ----------------------------------------------------- ANF (shared, const)
// monos[b][]: ANF monomial masks of output bit b; dmono[]: distinct union
// with fanof[] fanout; mtt[m]: truth table of monomial m; mask2idx[].
static int monos[8][257];
static int nmonos[8];
static int dmono[257];
static int ndmono;
static int fanof[257];
static int mask2idx[256];
static TT mtt[256];

static void init_anf()
{
    static int g[256];
    for (int b = 0; b < 8; b++) {
        for (int x = 0; x < 256; x++) g[x] = (SBOX[x] >> b) & 1;
        for (int i = 0; i < 8; i++)
            for (int x = 0; x < 256; x++)
                if (x & (1 << i)) g[x] ^= g[x ^ (1 << i)];
        int n = 0;
        for (int m = 0; m < 256; m++)
            if (g[m]) monos[b][n++] = m;
        nmonos[b] = n;
    }
    memset(fanof, 0, sizeof(fanof));
    ndmono = 0;
    for (int b = 0; b < 8; b++)
        for (int i = 0; i < nmonos[b]; i++) {
            int m = monos[b][i], j = 0;
            while (j < ndmono && dmono[j] != m) j++;
            if (j == ndmono) dmono[ndmono++] = m;
            fanof[j]++;
        }
    for (int j = 0; j < ndmono; j++) mask2idx[dmono[j]] = j;
    for (int m = 0; m < 256; m++) {
        mtt[m].w[0] = mtt[m].w[1] = mtt[m].w[2] = mtt[m].w[3] = ~0ull;
        for (int x = 0; x < 256; x++) {
            int prod = 1;
            for (int v = 0; v < 8; v++)
                if (m & (1 << v)) prod &= (x >> v) & 1;
            if (!prod) mtt[m].w[x >> 6] &= ~(1ull << (x & 63));
        }
    }
}

// All per-worker scratch lives in this heap-allocated instance: large
// thread_local arrays go into glibc's static TLS block, which is carved out
// of the pthread stack area and overflows it (see block_sox_search.cpp).
struct SearchCtx {
    // pool + targets
    TT sig[SIG_CAP];
    TT tgt[8];
    int nsig = 0;
    int sdist[8][SIG_CAP];         // per-signal distance to each target
    int dbest[8];                  // best 1-term distance per target
    int dbidx[8];                  // ... and its argmin pool signal
    int dbest2[8];                 // best <=2-term distance per target
    int d2pa[8], d2pb[8];          // ... and its pair (d2pb < 0: single term)

    // candidate generation (Phase A)
    int act[ACT_CAP];
    int nact = 0;
    int topb[8][4];                // M closest signals per target (partners)
    int ntopb[8];
    int cand[NCANDCAP];
    int csc[NCANDCAP];
    int ncand = 0;
    unsigned char pmark[(SIG_CAP * SIG_CAP) / 8 + 1];  // pair dedup per step

    // incremental GF(2) echelon basis of the pool, with combination masks
    TT btt[256];
    unsigned long long bmask[256][MASKW];
    int bpcol[256];                // pivot column per basis row
    int piv_col[256];              // column -> basis row, or -1
    int nbasis = 0;

    // monomial work-sets (Phase B) and representations
    int wset[257][9];
    int wlen[257];
    int mrep[257][REPCAP];
    int mreplen[257];
    bool mcovered[257];
    int scnt[SIG_CAP];

    // endgame
    int outs[8][SIG_CAP];          // chosen per-output XOR term lists
    int olen[8];
    int outsA[8][SIG_CAP];         // plain-echelon solution (pre-RREF)
    int olenA[8];
    int outsS[8][SIG_CAP];         // structural ANF solution
    int olenS[8];
    int xflat[MAXID * MAXID];      // Paar pair-count scratch
    int bflat[MAXID * MAXID];      // Phase-B pair-weight scratch

    std::vector<Choice> lastCh;    // gate choices of the current restart

    inline int dcur(int b) const { return dbest[b] < dbest2[b] ? dbest[b] : dbest2[b]; }

    // ---------------------------------------------------------------- setup
    void init_static()
    {
        for (int i = 0; i < 8; i++) {
            uint64_t w[4] = {0, 0, 0, 0};
            for (int x = 0; x < 256; x++)
                if ((x >> i) & 1) w[x >> 6] |= 1ull << (x & 63);
            sig[i].w[0] = w[0]; sig[i].w[1] = w[1];
            sig[i].w[2] = w[2]; sig[i].w[3] = w[3];
        }
        for (int k = 0; k < 4; k++) sig[CONST_ID].w[k] = ~0ull;
        for (int b = 0; b < 8; b++) {
            uint64_t w[4] = {0, 0, 0, 0};
            for (int x = 0; x < 256; x++)
                if ((SBOX[x] >> b) & 1) w[x >> 6] |= 1ull << (x & 63);
            tgt[b].w[0] = w[0]; tgt[b].w[1] = w[1];
            tgt[b].w[2] = w[2]; tgt[b].w[3] = w[3];
        }
    }

    void reset()
    {
        nsig = 9;
        nbasis = 0;
        for (int c = 0; c < 256; c++) piv_col[c] = -1;
        for (int b = 0; b < 8; b++) {
            int best = 1 << 29, bi = -1;
            for (int i = 0; i < 9; i++) {
                int sd = pcxor(tgt[b], sig[i]);
                sdist[b][i] = sd;
                if (sd < best) { best = sd; bi = i; }
            }
            dbest[b] = best;
            dbidx[b] = bi;
            int b2 = best, pa = bi, pb = -1;      // 2-term over the base pool
            for (int i = 0; i < 9; i++)
                for (int j = i + 1; j < 9; j++) {
                    int pd = pc3(tgt[b], sig[i], sig[j]);
                    if (pd < b2) { b2 = pd; pa = i; pb = j; }
                }
            dbest2[b] = b2;
            d2pa[b] = pa;
            d2pb[b] = pb;
        }
        lastCh.clear();
    }

    // ------------------------------------------------------- active set
    void build_active(int krec, int mclose)
    {
        nact = 0;
        for (int i = 0; i < 9; i++) act[nact++] = i;   // base signals always
        for (int k = 0; k < krec; k++) {               // most recent gates
            int id = nsig - 1 - k;
            if (id <= CONST_ID) break;
            bool dup = false;
            for (int j = 0; j < nact; j++) if (act[j] == id) { dup = true; break; }
            if (!dup) act[nact++] = id;
        }
        for (int b = 0; b < 8; b++) {                  // closest per target
            int bid[4], bd[4];
            for (int m = 0; m < mclose; m++) { bid[m] = -1; bd[m] = 1 << 30; }
            for (int i = 0; i < nsig; i++) {
                int sd = sdist[b][i];
                int wi = 0;
                for (int m = 1; m < mclose; m++) if (bd[m] > bd[wi]) wi = m;
                if (sd < bd[wi]) { bd[wi] = sd; bid[wi] = i; }
            }
            int n = 0;
            for (int m = 0; m < mclose; m++) {
                if (bid[m] < 0) continue;
                topb[b][n++] = bid[m];                 // partner set for scoring
                bool dup = false;
                for (int j = 0; j < nact; j++) if (act[j] == bid[m]) { dup = true; break; }
                if (!dup) act[nact++] = bid[m];
            }
            ntopb[b] = n;
        }
    }

    // --------------------------------------------------- candidate scoring
    // dist_b(z): distance of z itself, or - if that does not beat d_b - of z
    // XORed with the signals currently closest to t_b (2-term lookahead).
    inline int score(uint64_t z0, uint64_t z1, uint64_t z2, uint64_t z3) const
    {
        int sc = 0;
        for (int b = 0; b < 8; b++) {
            int d = dcur(b);
            int pc = __builtin_popcountll(z0 ^ tgt[b].w[0])
                   + __builtin_popcountll(z1 ^ tgt[b].w[1])
                   + __builtin_popcountll(z2 ^ tgt[b].w[2])
                   + __builtin_popcountll(z3 ^ tgt[b].w[3]);
            if (pc >= d) {
                for (int m = 0; m < ntopb[b]; m++) {
                    const TT& p = sig[topb[b][m]];
                    int q = __builtin_popcountll(z0 ^ tgt[b].w[0] ^ p.w[0])
                          + __builtin_popcountll(z1 ^ tgt[b].w[1] ^ p.w[1])
                          + __builtin_popcountll(z2 ^ tgt[b].w[2] ^ p.w[2])
                          + __builtin_popcountll(z3 ^ tgt[b].w[3] ^ p.w[3]);
                    if (q < pc) pc = q;
                }
            }
            if (pc < d) sc += d - pc;
        }
        return sc;
    }

    void gen_candidates()
    {
        ncand = 0;
        memset(pmark, 0, sizeof(pmark));
        for (int ai = 0; ai < nact; ai++) {
            int a = act[ai];
            for (int v = 0; v < nsig; v++) {
                if (v == a) continue;
                int u = a < v ? a : v;
                int w = a < v ? v : a;
                int idx = u * SIG_CAP + w;
                if (pmark[idx >> 3] & (1 << (idx & 7))) continue;
                pmark[idx >> 3] |= (unsigned char)(1 << (idx & 7));
                const TT& su = sig[u];
                const TT& sw = sig[w];
                if (u != CONST_ID && w != CONST_ID) {       // AND (never const)
                    uint64_t z0 = su.w[0] & sw.w[0], z1 = su.w[1] & sw.w[1];
                    uint64_t z2 = su.w[2] & sw.w[2], z3 = su.w[3] & sw.w[3];
                    if ((z0 | z1 | z2 | z3) != 0 && (z0 & z1 & z2 & z3) != ~0ull) {
                        cand[ncand] = (0 << 20) | (u << 10) | w;
                        csc[ncand++] = score(z0, z1, z2, z3);
                    }
                }
                {                                          // XOR (const = NOT)
                    uint64_t z0 = su.w[0] ^ sw.w[0], z1 = su.w[1] ^ sw.w[1];
                    uint64_t z2 = su.w[2] ^ sw.w[2], z3 = su.w[3] ^ sw.w[3];
                    cand[ncand] = (1 << 20) | (u << 10) | w;
                    csc[ncand++] = score(z0, z1, z2, z3);
                }
                if (ncand >= NCANDCAP) return;
            }
        }
    }

    // ---------------------------------------------------- GF(2) basis
    void basis_add(const TT& z, int poolidx)
    {
        TT t = z;
        unsigned long long mask[MASKW];
        memset(mask, 0, sizeof(mask));
        mask[poolidx >> 6] |= 1ull << (poolidx & 63);
        for (int wd = 0; wd < 4; wd++) {
            while (t.w[wd]) {
                int c = wd * 64 + __builtin_ctzll(t.w[wd]);
                int p = piv_col[c];
                if (p < 0) {
                    btt[nbasis] = t;
                    memcpy(bmask[nbasis], mask, sizeof(mask));
                    bpcol[nbasis] = c;
                    piv_col[c] = nbasis++;
                    return;
                }
                t.w[0] ^= btt[p].w[0]; t.w[1] ^= btt[p].w[1];
                t.w[2] ^= btt[p].w[2]; t.w[3] ^= btt[p].w[3];
                for (int m = 0; m < MASKW; m++) mask[m] ^= bmask[p][m];
            }
        }
        // z was already in the span: no new basis row
    }

    bool covers_all() const
    {
        for (int b = 0; b < 8; b++) {
            TT t = tgt[b];
            for (int wd = 0; wd < 4; wd++) {
                while (t.w[wd]) {
                    int c = wd * 64 + __builtin_ctzll(t.w[wd]);
                    int p = piv_col[c];
                    if (p < 0) return false;
                    t.w[0] ^= btt[p].w[0]; t.w[1] ^= btt[p].w[1];
                    t.w[2] ^= btt[p].w[2]; t.w[3] ^= btt[p].w[3];
                }
            }
        }
        return true;
    }

    // Row-reduce the basis (pivots keep "zeros below own pivot", so future
    // inserts stay valid).  Process rows in descending pivot-column order;
    // XOR only ever sets bits above the current column, so one ascending
    // column scan per row suffices.
    void basis_rref()
    {
        int ord[256];
        for (int i = 0; i < nbasis; i++) ord[i] = i;
        for (int i = 1; i < nbasis; i++) {
            int v = ord[i], j = i - 1;
            while (j >= 0 && bpcol[ord[j]] > bpcol[v]) { ord[j + 1] = ord[j]; j--; }
            ord[j + 1] = v;
        }
        for (int oi = nbasis - 1; oi >= 0; oi--) {
            int i = ord[oi], own = bpcol[i];
            for (int wd = 0; wd < 4; wd++) {
                for (int bit = 0; bit < 64; bit++) {
                    int c = wd * 64 + bit;
                    if (c == own) continue;
                    if (!((btt[i].w[wd] >> bit) & 1)) continue;
                    int q = piv_col[c];
                    if (q < 0 || q == i) continue;
                    btt[i].w[0] ^= btt[q].w[0]; btt[i].w[1] ^= btt[q].w[1];
                    btt[i].w[2] ^= btt[q].w[2]; btt[i].w[3] ^= btt[q].w[3];
                    for (int m = 0; m < MASKW; m++) bmask[i][m] ^= bmask[q][m];
                }
            }
        }
    }

    // express vector t over the basis (no insertion); write pool-index list
    bool solve_vec(const TT& t0, int* dst, int* len)
    {
        TT t = t0;
        unsigned long long mask[MASKW];
        memset(mask, 0, sizeof(mask));
        for (int wd = 0; wd < 4; wd++) {
            while (t.w[wd]) {
                int c = wd * 64 + __builtin_ctzll(t.w[wd]);
                int p = piv_col[c];
                if (p < 0) return false;
                t.w[0] ^= btt[p].w[0]; t.w[1] ^= btt[p].w[1];
                t.w[2] ^= btt[p].w[2]; t.w[3] ^= btt[p].w[3];
                for (int m = 0; m < MASKW; m++) mask[m] ^= bmask[p][m];
            }
        }
        int n = 0;
        for (int m = 0; m < MASKW; m++) {
            unsigned long long bits = mask[m];
            while (bits) {
                dst[n++] = m * 64 + __builtin_ctzll(bits);
                bits &= bits - 1;
            }
        }
        *len = n;
        return true;
    }

    // ------------------------------------------------------- Phase B prep
    // For every distinct ANF monomial: covered (span representation with at
    // most REPCAP terms) or open (work-set of its input variables).
    void resolve_monomials()
    {
        for (int i = 0; i < ndmono; i++) {
            int m = dmono[i];
            mcovered[i] = false;
            mreplen[i] = 0;
            if (m == 0) {
                mrep[i][0] = CONST_ID;
                mreplen[i] = 1;
                mcovered[i] = true;
                continue;
            }
            if (__builtin_popcount(m) == 1) {
                mrep[i][0] = __builtin_ctz(m);
                mreplen[i] = 1;
                mcovered[i] = true;
                continue;
            }
            int dst[64], len = 0;
            if (solve_vec(mtt[m], dst, &len) && len <= REPCAP) {
                memcpy(mrep[i], dst, len * sizeof(int));
                mreplen[i] = len;
                mcovered[i] = true;
            } else {
                int n = 0;
                for (int v = 0; v < 8; v++)
                    if (m & (1 << v)) wset[i][n++] = v;
                wlen[i] = n;
            }
        }
    }

    // Structural ANF solution: each target = XOR over its monomials of the
    // monomial representations (parity cancels duplicate terms).
    void build_structural()
    {
        for (int b = 0; b < 8; b++) {
            memset(scnt, 0, sizeof(int) * (size_t)nsig);
            for (int i = 0; i < nmonos[b]; i++) {
                int idx = mask2idx[monos[b][i]];
                for (int t = 0; t < mreplen[idx]; t++)
                    scnt[mrep[idx][t]] ^= 1;
            }
            int n = 0;
            for (int id = 0; id < nsig; id++)
                if (scnt[id]) outsS[b][n++] = id;
            olenS[b] = n;
        }
    }

    // Paar-style shared-XOR extraction over the out sets (ported from
    // block_sox_search.cpp's XOR stage).  Appends shared gate pairs.
    void paar_stage(Rng& rng, double wfx, std::vector<int>& pga, std::vector<int>& pgb)
    {
        int nid = nsig;
        std::vector<int> xtouch;
        while ((int)pga.size() < PAAR_MAX) {
            xtouch.clear();
            for (int b = 0; b < 8; b++)
                for (int i = 0; i < olen[b]; i++)
                    for (int j = i + 1; j < olen[b]; j++) {
                        int s1 = outs[b][i], s2 = outs[b][j];
                        if (s1 > s2) { int t = s1; s1 = s2; s2 = t; }
                        int key = s1 * MAXID + s2;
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
            int cnt = 0;
            for (int key : xtouch) if (xflat[key] >= thr) cnt++;
            int pk = rng.pick(cnt);
            int u = -1, v = -1;
            for (int key : xtouch)
                if (xflat[key] >= thr && pk-- == 0) { u = key / MAXID; v = key % MAXID; break; }
            for (int key : xtouch) xflat[key] = 0;
            int t = nid++;
            pga.push_back(u); pgb.push_back(v);
            for (int b = 0; b < 8; b++) {
                int pu = -1, pv = -1;
                for (int i = 0; i < olen[b]; i++) {
                    if (outs[b][i] == u) pu = i;
                    if (outs[b][i] == v) pv = i;
                }
                if (pu >= 0 && pv >= 0) {
                    int last = --olen[b];
                    if (pu != last) outs[b][pu] = outs[b][last];
                    pv = -1;
                    for (int i = 0; i < olen[b]; i++) if (outs[b][i] == v) pv = i;
                    if (pv >= 0) {
                        int last2 = --olen[b];
                        outs[b][pv] = outs[b][last2];
                    }
                    outs[b][olen[b]++] = t;
                }
            }
        }
    }

    // Try to finish: targets must be in the span of the pool.  allow_struct
    // uses the Phase-B structural ANF solution as a per-target candidate.
    // On success fills outs/olen and the shared-XOR gate list.
    bool try_endgame(Rng& rng, double wfx, std::vector<int>& pga,
                     std::vector<int>& pgb, bool allow_struct)
    {
        pga.clear(); pgb.clear();
        if (!covers_all()) return false;
        for (int b = 0; b < 8; b++)                            // echelon
            if (!solve_vec(tgt[b], outsA[b], &olenA[b])) return false;
        basis_rref();
        for (int b = 0; b < 8; b++) {
            if (dbest[b] == 0) {                                // exact hit
                outs[b][0] = dbidx[b];
                olen[b] = 1;
                continue;
            }
            if (dbest2[b] == 0) {                              // exact pair
                if (d2pb[b] < 0) {
                    outs[b][0] = d2pa[b];
                    olen[b] = 1;
                } else {
                    outs[b][0] = d2pa[b];
                    outs[b][1] = d2pb[b];
                    olen[b] = 2;
                }
                continue;
            }
            int lenB;
            if (!solve_vec(tgt[b], outs[b], &lenB)) return false;  // RREF
            if (olenA[b] < lenB) {
                memcpy(outs[b], outsA[b], olenA[b] * sizeof(int));
                lenB = olenA[b];
            }
            if (allow_struct && olenS[b] < lenB) {
                memcpy(outs[b], outsS[b], olenS[b] * sizeof(int));
                lenB = olenS[b];
            }
            olen[b] = lenB;
        }
        paar_stage(rng, wfx, pga, pgb);
        if (allow_struct && getenv("MSS_DEBUG")) {
            static std::mutex dm;
            std::lock_guard<std::mutex> lk(dm);
            fprintf(stderr, "   [end] S:");
            for (int b = 0; b < 8; b++) fprintf(stderr, " %d", olenS[b]);
            fprintf(stderr, "  A:");
            for (int b = 0; b < 8; b++) fprintf(stderr, " %d", olenA[b]);
            fprintf(stderr, "  pick:");
            for (int b = 0; b < 8; b++) fprintf(stderr, " %d", olen[b]);
            fprintf(stderr, "\n");
        }
        return true;
    }

    // ---------------------------------------------------- greedy iteration
    void apply_gate(const Choice& ch)
    {
        int id = nsig++;
        TT& s = sig[id];
        const TT& a = sig[ch.u];
        const TT& b = sig[ch.v];
        if (ch.op == 0) {
            s.w[0] = a.w[0] & b.w[0]; s.w[1] = a.w[1] & b.w[1];
            s.w[2] = a.w[2] & b.w[2]; s.w[3] = a.w[3] & b.w[3];
        } else {
            s.w[0] = a.w[0] ^ b.w[0]; s.w[1] = a.w[1] ^ b.w[1];
            s.w[2] = a.w[2] ^ b.w[2]; s.w[3] = a.w[3] ^ b.w[3];
        }
        for (int b2 = 0; b2 < 8; b2++) {
            int sd = pcxor(tgt[b2], s);
            sdist[b2][id] = sd;
            if (sd < dbest[b2]) { dbest[b2] = sd; dbidx[b2] = id; }
            // exact <=2-term distance update: all pairs (z, s_j)
            int best = dbest2[b2], pa = d2pa[b2], pb = d2pb[b2];
            if (sd < best) { best = sd; pa = id; pb = -1; }
            const TT& t = tgt[b2];
            int bs = 1 << 29, bsj = -1;
            for (int j = 0; j < id; j++) {
                int q = pc3(t, s, sig[j]);
                if (q < bs) { bs = q; bsj = j; }
            }
            if (bs < best) { best = bs; pa = id; pb = bsj; }
            dbest2[b2] = best;
            d2pa[b2] = pa;
            d2pb[b2] = pb;
        }
        basis_add(s, id);
    }

    Circuit run(Rng& rng, double wf, double wfx, int dmax, int krec, int mclose,
                double sidep, const Choice* prefix, int copyK, int incALen)
    {
        Circuit c;
        reset();
        for (int i = 0; i < 9; i++) basis_add(sig[i], i);   // affine base rows
        bool armed = (dmax > 0);
        std::vector<int> pga, pgb;
        bool ok = false;

        // ---------------- Phase A: mixed distance greedy ----------------
        while (true) {
            // replay the incumbent prefix: pool state evolves identically,
            // so the stored gates are always valid - no scoring needed
            if (prefix && (int)lastCh.size() < copyK && (int)lastCh.size() < incALen) {
                Choice ch = prefix[lastCh.size()];
                lastCh.push_back(ch);
                apply_gate(ch);
                continue;
            }
            if ((int)lastCh.size() >= A_MAX) break;
            int maxd = 0;
            for (int b = 0; b < 8; b++) if (dcur(b) > maxd) maxd = dcur(b);
            if (maxd == 0) { ok = try_endgame(rng, wfx, pga, pgb, false); break; }
            if (armed && maxd <= dmax) {
                armed = false;      // one early-stop attempt per restart
                if (try_endgame(rng, wfx, pga, pgb, false)) { ok = true; break; }
            }
            build_active(krec, mclose);
            gen_candidates();
            int best = 0;
            for (int i = 0; i < ncand; i++) if (csc[i] > best) best = csc[i];
            if (best == 0) break;                      // stall: Phase B next
            int thr = (int)(wf * best);
            if (thr < 1) thr = 1;
            if (sidep > 0.0 && (int)(rng.next() % 100000) < (int)(sidep * 100000.0))
                thr = 0;           // plateau acceptance: pick any candidate
            int pick;
            if (thr == 0) {
                pick = rng.pick(ncand);
            } else {
                int cnt = 0;
                for (int i = 0; i < ncand; i++) if (csc[i] >= thr) cnt++;
                int pk = rng.pick(cnt);
                pick = -1;
                for (int i = 0; i < ncand; i++)
                    if (csc[i] >= thr && pk-- == 0) { pick = i; break; }
            }
            int cd = cand[pick];
            Choice ch;
            ch.op = (cd >> 20) & 1; ch.u = (cd >> 10) & 1023; ch.v = cd & 1023;
            lastCh.push_back(ch);
            apply_gate(ch);
        }
        int aLen = (int)lastCh.size();

        if (!ok) {
            // ------- Phase B: lazy restricted-family monomial completion --
            resolve_monomials();
            int nopen = 0;
            for (int i = 0; i < ndmono; i++)
                if (!mcovered[i]) nopen++;
            std::vector<int> btouch;
            while (nopen > 0 && (int)lastCh.size() < aLen + B_MAX) {
                btouch.clear();
                int maxw = 0;
                for (int i = 0; i < ndmono; i++) {
                    if (mcovered[i] || wlen[i] < 2) continue;
                    int wgt = fanof[i];
                    for (int a = 0; a < wlen[i]; a++)
                        for (int b = a + 1; b < wlen[i]; b++) {
                            int u = wset[i][a], v = wset[i][b];
                            if (u > v) { int t = u; u = v; v = t; }
                            int key = u * MAXID + v;
                            if (bflat[key] == 0) btouch.push_back(key);
                            bflat[key] += wgt;
                        }
                }
                for (int key : btouch) if (bflat[key] > maxw) maxw = bflat[key];
                if (maxw == 0) break;                   // only single-signal sets
                int u = -1, v = -1;
                // replay the incumbent's Phase-B prefix if the phases align
                if (prefix && aLen == incALen && (int)lastCh.size() < copyK) {
                    Choice f = prefix[lastCh.size()];
                    int lo = f.u < f.v ? f.u : f.v, hi = f.u < f.v ? f.v : f.u;
                    if (bflat[lo * MAXID + hi] > 0) { u = lo; v = hi; }
                }
                if (u < 0) {
                    int thr = (int)(wf * maxw);
                    if (thr < 1) thr = 1;
                    int cnt = 0;
                    for (int key : btouch) if (bflat[key] >= thr) cnt++;
                    int pk = rng.pick(cnt);
                    for (int key : btouch)
                        if (bflat[key] >= thr && pk-- == 0) {
                            u = key / MAXID; v = key % MAXID; break;
                        }
                }
                for (int key : btouch) bflat[key] = 0;
                Choice ch = {0, u, v};
                int id = nsig;
                apply_gate(ch);
                lastCh.push_back(ch);
                for (int i = 0; i < ndmono; i++) {      // substitute in sets
                    if (mcovered[i]) continue;
                    int pu = -1, pv = -1;
                    for (int a = 0; a < wlen[i]; a++) {
                        if (wset[i][a] == u) pu = a;
                        if (wset[i][a] == v) pv = a;
                    }
                    if (pu >= 0 && pv >= 0) {
                        int last = --wlen[i];
                        if (pu != last) wset[i][pu] = wset[i][last];
                        pv = -1;
                        for (int a = 0; a < wlen[i]; a++) if (wset[i][a] == v) pv = a;
                        if (pv >= 0) {
                            int last2 = --wlen[i];
                            wset[i][pv] = wset[i][last2];
                        }
                        wset[i][wlen[i]++] = id;
                        if (wlen[i] == 1) {
                            mrep[i][0] = wset[i][0];
                            mreplen[i] = 1;
                            mcovered[i] = true;
                            nopen--;
                        }
                    }
                }
            }
            for (int i = 0; i < ndmono; i++)            // safety net
                if (!mcovered[i] && wlen[i] == 1) {
                    mrep[i][0] = wset[i][0];
                    mreplen[i] = 1;
                    mcovered[i] = true;
                }
            build_structural();

            // ---------------- Phase C: guaranteed linear endgame ----------
            ok = try_endgame(rng, wfx, pga, pgb, true);
        }
        if (!ok) {
            static const bool dbg = getenv("MSS_DEBUG") != nullptr;
            if (dbg) {
                int maxd2 = 0;
                for (int b = 0; b < 8; b++) if (dcur(b) > maxd2) maxd2 = dcur(b);
                fprintf(stderr, "   [fail] aLen=%d gates=%d maxd=%d nbasis=%d covered=%d\n",
                        aLen, nsig - 9, maxd2, nbasis, (int)covers_all());
            }
            return c;   // nops stays 1<<29
        }

        // ---- assemble, then prune gates unreachable from the outputs ----
        int greedy = (int)lastCh.size();
        int shared = (int)pga.size();
        int chain = 0;
        for (int b = 0; b < 8; b++) chain += olen[b] > 0 ? olen[b] - 1 : 0;
        c.gop.resize(greedy + shared);
        c.ga.resize(greedy + shared);
        c.gb.resize(greedy + shared);
        for (int i = 0; i < greedy; i++) {
            c.gop[i] = lastCh[i].op;
            c.ga[i] = lastCh[i].u;
            c.gb[i] = lastCh[i].v;
        }
        for (int i = 0; i < shared; i++) {
            c.gop[greedy + i] = 1;
            c.ga[greedy + i] = pga[i];
            c.gb[greedy + i] = pgb[i];
        }
        c.out.resize(8);
        for (int b = 0; b < 8; b++) c.out[b].assign(outs[b], outs[b] + olen[b]);

        int totalg = greedy + shared;
        std::vector<char> used(totalg, 0);
        std::vector<int> stack;
        for (int b = 0; b < 8; b++)
            for (int id : c.out[b])
                if (id >= 9 && !used[id - 9]) { used[id - 9] = 1; stack.push_back(id - 9); }
        while (!stack.empty()) {
            int k = stack.back();
            stack.pop_back();
            if (c.ga[k] >= 9 && !used[c.ga[k] - 9]) { used[c.ga[k] - 9] = 1; stack.push_back(c.ga[k] - 9); }
            if (c.gb[k] >= 9 && !used[c.gb[k] - 9]) { used[c.gb[k] - 9] = 1; stack.push_back(c.gb[k] - 9); }
        }
        int ng = 0;
        std::vector<int> idmap(9 + totalg, -1);
        for (int k = 0; k < totalg; k++)
            if (used[k]) idmap[9 + k] = 9 + ng++;
        if (ng < totalg) {
            std::vector<int> ngop, nga, ngb;
            ngop.reserve(ng); nga.reserve(ng); ngb.reserve(ng);
            for (int k = 0; k < totalg; k++) {
                if (!used[k]) continue;
                ngop.push_back(c.gop[k]);
                nga.push_back(c.ga[k] < 9 ? c.ga[k] : idmap[c.ga[k]]);
                ngb.push_back(c.gb[k] < 9 ? c.gb[k] : idmap[c.gb[k]]);
            }
            c.gop.swap(ngop);
            c.ga.swap(nga);
            c.gb.swap(ngb);
            for (int b = 0; b < 8; b++)
                for (size_t i = 0; i < c.out[b].size(); i++) {
                    int id = c.out[b][i];
                    if (id >= 9) c.out[b][i] = idmap[id];
                }
        }
        int nand = 0;
        for (int k = 0; k < ng; k++) if (c.gop[k] == 0) nand++;
        c.ngates = ng;
        c.nand = nand;
        c.nchain = chain;
        c.na = aLen;
        c.nb = greedy - aLen;
        c.nops = ng + chain;
        return c;
    }
};

// ------------------------------------------------------------- verification
// Full 256-entry truth-table simulation (same convention as
// block_sox_search.cpp's verify()).  Called only under the global mutex.
static bool verify(const Circuit& c)
{
    static int val[MAXID + 16];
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
            for (int id : c.out[b]) t ^= val[id];   // gate k is stored at val[9+k]
            out |= t << b;
        }
        if (out != SBOX[x]) return false;
    }
    return true;
}

// ------------------------------------------------------------- search driver
static std::mutex mtx;
static Circuit bestC;
static std::vector<Choice> bestCh;
static int bestALen = 0;
static std::atomic<long> total_runs{0}, ok_runs{0}, fail_runs{0};
static std::atomic<int> bestOps{100000};

struct Port { double wf, wfx, sidep; int dmax, krec, mclose; };
static const Port PORTS[] = {
    {1.00, 1.00, 0.000,  0, 20, 3},
    {1.00, 0.75, 0.000,  8, 24, 3},
    {0.90, 1.00, 0.000,  0, 20, 3},
    {0.90, 0.85, 0.010,  6, 32, 4},
    {0.80, 1.00, 0.000,  0, 24, 2},
    {0.80, 0.75, 0.030, 12, 20, 4},
    {0.70, 0.90, 0.000,  4, 32, 3},
    {0.70, 1.00, 0.020,  0, 16, 2},
    {1.00, 0.90, 0.000,  4, 16, 4},
    {0.60, 0.80, 0.000,  0, 24, 3},
    {0.85, 0.75, 0.010, 10, 20, 3},
    {0.95, 1.00, 0.000,  0, 40, 2},
    {0.75, 0.85, 0.000, 16, 24, 4},
    {0.50, 0.70, 0.030,  0, 20, 3},
    {1.00, 1.00, 0.005,  2, 24, 3},
    {0.65, 1.00, 0.000,  8, 16, 4},
};

static void worker(int tid, int seconds, double wf, double wfx, int dmax,
                   int krec, int mclose, double sidep)
{
    Rng rng(0x5eed1234 + 7919ull * (uint64_t)tid);
    SearchCtx* ctx = new SearchCtx();   // ~7MB scratch, off the stack
    ctx->init_static();
    Choice lp[A_MAX + B_MAX + 16];   // prefix replay buffer (stack, ~7KB)
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    auto laststat = std::chrono::steady_clock::now();
    long runs = 0, lastruns = 0;
    while (std::chrono::steady_clock::now() < deadline) {
        const Choice* pf = nullptr;
        int copyK = 0;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (!bestCh.empty() && (int)(rng.next() % 100) < 40) {
                int want = 1 + (int)(rng.next() % (uint64_t)bestCh.size());
                if (want > A_MAX + B_MAX) want = A_MAX + B_MAX;
                memcpy(lp, bestCh.data(), want * sizeof(Choice));
                pf = lp;
                copyK = want;
            }
        }
        Circuit c = ctx->run(rng, wf, wfx, dmax, krec, mclose, sidep, pf, copyK, bestALen);
        runs++;
        total_runs++;
        if (c.nops >= (1 << 29)) {
            fail_runs++;
        } else {
            ok_runs++;
            if (c.nops < bestOps.load()) {
                std::lock_guard<std::mutex> lk(mtx);
                if (c.nops < bestOps.load() && verify(c)) {
                    bestOps.store(c.nops);
                    bestC = c;
                    bestCh = ctx->lastCh;
                    bestALen = c.na;
                    int nxor = c.ngates - c.nand;
                    fprintf(stderr,
                            "  new best: %d ops = %d gates (%d AND + %d XOR;"
                            " A=%d, B=%d) + %d chain XORs\n",
                            c.nops, c.ngates, c.nand, nxor, c.na, c.nb, c.nchain);
                }
            }
        }
        auto now = std::chrono::steady_clock::now();
        if (now - laststat >= std::chrono::seconds(5)) {
            double el = std::chrono::duration<double>(now - laststat).count();
            fprintf(stderr, "  [t%02d] %ld restarts (%.1f/s), ok %ld, best %d ops\n",
                    tid, runs, (double)(runs - lastruns) / el,
                    ok_runs.load(), bestOps.load());
            lastruns = runs;
            laststat = now;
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
    int nports = (int)(sizeof(PORTS) / sizeof(PORTS[0]));
    init_anf();

    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> th;
    for (int i = 0; i < nthreads; i++) {
        const Port& p = PORTS[i % nports];
        th.emplace_back(worker, i, seconds, p.wf, p.wfx, p.dmax, p.krec,
                        p.mclose, p.sidep);
    }
    for (auto& t : th) t.join();
    double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    fprintf(stderr, "done: %ld restarts in %.1fs, %.1f restarts/s/thread"
                    " (ok %ld, failed %ld)\n",
            total_runs.load(), el, (double)total_runs.load() / (el * nthreads),
            ok_runs.load(), fail_runs.load());
    if (bestC.gop.empty()) {
        fprintf(stderr, "no circuit found\n");
        return 1;
    }
    fprintf(stderr, "best: %d ops = %d gates (%d AND + %d XOR) + %d chain XORs"
                    " (A=%d, B=%d)\n",
            bestC.nops, bestC.ngates, bestC.nand,
            bestC.ngates - bestC.nand, bestC.nchain, bestC.na, bestC.nb);

    printf("# ops %d\n", bestC.nops);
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
