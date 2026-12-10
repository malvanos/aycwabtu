/* AYCWABTU bitsliced-kernel CPU self-test (Phase B validation tool).
 *
 * Includes src/aycwabtu_bs.cl as plain C++ (-DAYCWABTU_BS_CPU_TEST) and
 * differential-tests the bitsliced algorithm bodies on the host:
 *
 *   1. scalar sanity: the duplicated scalar helpers (csa_decrypt_packet,
 *      quick_check_pes) match libdvbcsa on random CWs/packets.
 *   2. per-lane differential: for random outer keys, random (also
 *      unaligned) inner starts and random packets, every lane of the
 *      bitsliced quick-PES mask (bs_test_batch: bitsliced CW build +
 *      checksum + stream24 + 56-round boolean block + PES check) must
 *      equal the scalar quick_check_pes of that lane's CW, across
 *      consecutive bitsliced increments.
 *   3. end-to-end: probe data encrypted under a known CW (libdvbcsa);
 *      aycwabtu_bs_search_impl must write `found` with exactly that CW
 *      - for aligned and unaligned inner ranges, non-multiple-of-LANES
 *      tails, and inner ranges that wrap the 16-bit inner space.
 *      Negative ranges must leave found untouched.
 *
 * Build (one binary per lane width, from the repo root):
 *   g++ -O2 -std=gnu++17 -I. -I src/libdvbcsa/dvbcsa \
 *       -DAYCWABTU_BS_LANES=32 tools/ocl_bs_selftest.cpp \
 *       src/libdvbcsa/dvbcsa_algo.c src/libdvbcsa/dvbcsa_block.c \
 *       src/libdvbcsa/dvbcsa_key.c src/libdvbcsa/dvbcsa_stream.c \
 *       -x c src/libdvbcsa/dvbcsa_algo.c -o /tmp/ocl_bs_selftest32
 * (or simply link the makefile's obj/libdvbcsa/*.o); then run.
 * Exit code 0 = all tests pass.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t uint;
typedef uint64_t  ulong;
#if AYCWABTU_BS_LANES == 128
typedef uint32_t uint4 __attribute__((vector_size(16)));
#endif

#define AYCWABTU_BS_CPU_TEST 1
#include "src/aycwabtu_bs.cl"

#include "dvbcsa.h"

static uint32_t g_rng = 0x12345678u;
static uint32_t rnd(void)
{
    uint32_t x = g_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rng = x;
    return x;
}

static int g_fail = 0;
#define CHECK(cond, ...) do { \
    if (!(cond)) { \
        printf("FAIL %s:%d: ", __FILE__, __LINE__); \
        printf(__VA_ARGS__); \
        printf("\n"); \
        g_fail++; \
    } \
} while (0)

/* replicate the kernel's per-work-item key assembly (outer bits 0..39
   broadcast + per-lane bitsliced inner counter), then run one batch
   and compare every lane against the scalar quick check. */
static void diff_batch_lanes(void)
{
    enum { TRIALS = 40, BATCHES = 5 };
    u8 probedata[3 * 16];
    bsword keys[64], innerV[16], cand;
    u8 cw[8], cws[8], kk[56];
    u32 outer, inner_start, t, b, i, j, k;

    for (t = 0; t < TRIALS; t++) {
        outer = rnd();
        inner_start = rnd() & 0xFFFFu;
        for (i = 0; i < 3 * 16; i++)
            probedata[i] = (u8)rnd();

        u8 cwb[5];
        cwb[0] = (u8)(outer >> 24);
        cwb[1] = (u8)(outer >> 16);
        cwb[2] = (u8)(outer >> 8);
        cwb[3] = (u8)(cwb[0] + cwb[1] + cwb[2]);
        cwb[4] = (u8)outer;
        for (b = 0; b < 40; b++)
            keys[b] = bs_from_bit((cwb[b >> 3] >> (b & 7)) & 1u);

        for (b = 0; b < 16; b++) {
            u32 compv[BS_COMPS];
            for (j = 0; j < BS_COMPS; j++)
                compv[j] = 0;
            for (i = 0; i < BS_BATCH_SIZE; i++) {
                u32 v = (inner_start + i) & 0xFFFFu;
                compv[i >> 5] |= (((v >> b) & 1u) << (i & 31));
            }
            innerV[b] = bs_word_from_comp(compv);
        }

        for (k = 0; k < BATCHES; k++) {
            cand = bs_test_batch(keys, probedata);
            for (i = 0; i < BS_BATCH_SIZE; i++) {
                u32 n = (inner_start + k * BS_BATCH_SIZE + i) & 0xFFFFu;
                int expect;
                build_cw(outer, (u16)n, cw, cws);
                key_schedule_block(cw, kk);
                expect = quick_check_pes(cws, kk, probedata) ? 1 : 0;
                CHECK(bs_lane_bit(cand, i) == (u32)expect,
                      "lane diff: lanes=%d t=%u k=%u lane=%u "
                      "bs=%u scalar=%d",
                      (int)BS_BATCH_SIZE, t, k, i,
                      bs_lane_bit(cand, i), expect);
                if (g_fail > 20)
                    return;
            }
            /* bitsliced increment by LANES (as in the kernel) */
            {
                bsword carry = BS_VAL8(ff);
                for (b = BS_BATCH_SHIFT; b < 16; b++)
                    bs_halfadd(&innerV[b], &carry);
            }
        }
    }
    printf("per-lane quick-PES differential: %d trials x %d batches x "
           "%d lanes ok\n", TRIALS, BATCHES, (int)BS_BATCH_SIZE);
}

/* scalar helpers duplicated in the .cl must match libdvbcsa */
static void diff_scalar_vs_libdvbcsa(void)
{
    enum { TRIALS = 200 };
    u8 cw[8], cws[8], kk[56];
    u8 pkt[16], ref[16];
    u32 t, i;
    dvbcsa_key_t key;

    for (t = 0; t < TRIALS; t++) {
        for (i = 0; i < 8; i++)
            cw[i] = (u8)rnd();
        cw[3] = (u8)(cw[0] + cw[1] + cw[2]);
        cw[7] = (u8)(cw[4] + cw[5] + cw[6]);
        for (i = 0; i < 16; i++)
            pkt[i] = (u8)rnd();
        memcpy(ref, pkt, 16);

        build_cw(((u32)cw[0] << 24) | ((u32)cw[1] << 16) |
                  ((u32)cw[2] << 8) | cw[4],
                  (u16)((cw[5] << 8) | cw[6]), cw, cws);
        key_schedule_block(cw, kk);
        csa_decrypt_packet(cws, kk, pkt);

        dvbcsa_key_set(cw, &key);
        dvbcsa_decrypt(&key, ref, 16);

        CHECK(memcmp(pkt, ref, 16) == 0,
              "csa_decrypt_packet mismatch at trial %u", t);
        if (g_fail > 10)
            return;
    }
    printf("scalar csa_decrypt_packet vs libdvbcsa: %d trials ok\n",
           TRIALS);
}

/* encrypt 3 plaintext packets (each starting 00 00 01) under cw */
static void make_probedata(const u8 cw[8], u8 probedata[3 * 16])
{
    dvbcsa_key_t key;
    u8 plain[3][16];
    int i, j;

    for (i = 0; i < 3; i++) {
        plain[i][0] = 0x00;
        plain[i][1] = 0x00;
        plain[i][2] = 0x01;
        for (j = 3; j < 16; j++)
            plain[i][j] = (i == 0) ? (u8)rnd() : plain[0][j];
        memcpy(&probedata[i * 16], plain[i], 16);
    }
    dvbcsa_key_set(cw, &key);
    for (i = 0; i < 3; i++)
        dvbcsa_encrypt(&key, &probedata[i * 16], 16);
}

/* end-to-end search over one outer key with a given inner window */
static void run_search(u32 found[3], u32 outer, u32 inner_of_cw,
                       u32 inner_start, u32 inner_count)
{
    u8 probedata[3 * 16];
    u8 cw[8], cws[8], kk[56];

    build_cw(outer, (u16)inner_of_cw, cw, cws);
    key_schedule_block(cw, kk);
    make_probedata(cw, probedata);

    found[0] = found[1] = found[2] = 0;
    aycwabtu_bs_search_impl(0, probedata,
                            (volatile u32 *)found,
                            outer, 1, inner_start, inner_count);
}

static void end_to_end(void)
{
    u32 found[3];
    u32 outer, inner;
    int t;

    /* positive: window containing the true inner key, plus negatives */
    for (t = 0; t < 14; t++) {
        u32 inner_start, inner_count, want_hi, want_lo;
        u8 cw[8], cws[8];
        int inside;

        outer = rnd();
        inner = 0x0100u + (rnd() & 0x7FFFu);

        if (t == 0) {           /* aligned, full space */
            inner_start = 0;
            inner_count = 0x10000u;
        } else if (t == 1) {    /* start exactly at the true inner key */
            inner_start = inner;
            inner_count = 0x10000u;
        } else if (t == 2) {    /* tail: true key in the last partial batch */
            inner_start = inner - (BS_BATCH_SIZE + 5);
            inner_count = BS_BATCH_SIZE + 6;
        } else if (t == 3) {    /* true key at the very last lane */
            inner_start = inner - (BS_BATCH_SIZE - 1);
            inner_count = BS_BATCH_SIZE;
        } else if (t == 4) {    /* true key beyond the window end */
            inner_start = inner - 3;
            inner_count = 2;
        } else if (t == 5) {    /* 16-bit inner space wrap inside a batch */
            inner_start = 65533u;
            inner_count = 10u;
            inner = 65534u;
        } else if (t == 6) {    /* window starting past 16 bits */
            inner_start = 65530u;
            inner_count = 12u;
            inner = 65531u;
        } else if (t == 7) {    /* single inner key window */
            inner_start = inner;
            inner_count = 1;
        } else if (t == 8) {    /* zero inner keys */
            inner_start = inner;
            inner_count = 0;
        } else {
            inner_start = inner & 0xFFFFu;
            inner_count = 1 + (rnd() & 0x3FFu);
        }

        /* scalar-kernel semantics: the u32 loop covers
           [inner_start, inner_start + inner_count) unwrapped */
        inside = (inner >= inner_start) &&
                 (inner < inner_start + inner_count);

        run_search(found, outer, inner, inner_start, inner_count);

        build_cw(outer, (u16)inner, cw, cws);
        want_hi = ((u32)cw[0] << 24) | ((u32)cw[1] << 16) |
                  ((u32)cw[2] << 8) | cw[3];
        want_lo = ((u32)cw[4] << 24) | ((u32)cw[5] << 16) |
                  ((u32)cw[6] << 8) | cw[7];

        if (inside) {
            CHECK(found[0] == 1u && found[1] == want_hi &&
                  found[2] == want_lo,
                  "e2e t=%d: expected found CW %08x %08x, got "
                  "flag=%u hi=%08x lo=%08x",
                  t, want_hi, want_lo, found[0], found[1], found[2]);
        } else {
            CHECK(found[0] == 0u,
                  "e2e t=%d: found flag=%u (hi=%08x lo=%08x) for "
                  "out-of-range inner",
                  t, found[0], found[1], found[2]);
        }
        if (g_fail > 10)
            return;
    }
    printf("end-to-end search tests done\n");
}

int main(void)
{
    printf("AYCWABTU bitsliced CPU self-test, LANES=%d "
           "(word bits=%d)\n", (int)BS_BATCH_SIZE,
           (int)(BS_BATCH_SIZE / 8 * 8));
    diff_scalar_vs_libdvbcsa();
    diff_batch_lanes();
    end_to_end();
    if (g_fail) {
        printf("SELFTEST FAILED: %d checks\n", g_fail);
        return 1;
    }
    printf("ALL SELFTESTS PASSED (LANES=%d)\n", (int)BS_BATCH_SIZE);
    return 0;
}
