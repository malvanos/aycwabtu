# S-box search plan

Campaign notes for re-running the circuit searches and integrating the
results.  Everything is one command:

```bash
sbox/run_search.sh <hours> [threads] [--force]
```

The script builds the searcher, runs it, re-verifies the winning circuit
against all 256 S-box truth-table entries, splices it into
`src/bs_block_ab.c` (only if it beats the current op count), builds, runs
self-tests + `make test`, benchmarks, and prints a summary.  It never
commits - review `git diff src/bs_block_ab.c` and commit manually.

## Where we are (2026-12-09)

| circuit | ops | notes |
|---------|-----|-------|
| Diett (BOOLMODE 1) | 1881 | original 2-level expression |
| ANF+CSE greedy | 666 | `anf_cse.py` deterministic run |
| ties-random Python | 660 | 220 restarts, 200 s, 1 core |
| C++ ILS search     | **657** | 143k restarts, 600 s, 8 threads |

AVX2 single-thread moved 36.2 -> 38.4 Mcw/s over the whole session
(stream S-boxes 172->154 ops + scheduling + 666->657).

## Campaign results (2026-12-10): 657 is a robust optimum - stop here

Three new search tools ran a full campaign against the committed 657-op
circuit.  Every alternative found fewer ops and *lost the benchmark*:

| circuit                         | schedule   | peak live | AVX2 Mcw/s |
|---------------------------------|------------|-----------|------------|
| 657 committed                   | kill-first | 220       | **40.57**  |
| 657 (extracted, rescheduled)     | kill-first | 175       | 40.57      |
| 657 SA-optimized order          | SA         | 156/152   | 39.08/38.6 |
| 658 mixed-family (2h, 1.35M rst)| kill-first | ~220      | 39.86      |
| 656 = 244 AND + 412 XOR         | kill-first | 225       | 38.40      |
| 656                             | SA         | 160       | 36.87      |

Lessons (all A/B-verified on an idle 5700X, release build):

1. **Op count is a weak proxy.**  A 1-op-smaller circuit lost by 5%.
   The DAG *structure* drives GCC codegen quality, not the op count.
2. **Low liveness is anti-correlated with speed.**  SA-scheduled orders
   (peak 225 -> 160) serialize the DAG and destroy the instruction-level
   parallelism the OoO core feeds on; every SA variant benched slower
   (up to -9%).  Kill-first is not just fine - the compact orders are
   actively bad.  Do NOT re-run liveness-minimizing scheduling.
3. The restricted monomial family is exhausted: AND stage pinned at 244,
   XOR ordering floor ~412 (30 min, 8 threads, dedicated searcher).
   The mixed family (AND-of-XOR gates, truth-table ILS) reaches 658 ops
   but its structures still bench below the champion.

New tools (kept for reference and the GPU work):
- `xor_stage_search.cpp` - dedicated XOR-ordering ILS (self-contained,
  regenerates the 244-AND stage; emits G/S).
- `mixed_sbox_search.cpp` - general mixed AND/XOR family over truth
  tables (Gaussian endgame + Paar).  Searches a strictly larger space
  than block_sbox_search.cpp; plateau ~658 in 2h.
- `schedule_opt.py` - peak-liveness order optimizer (fast, works, but
  see lesson 2: its objective is anti-correlated with throughput).
- `extract_circuit.py` - reconstruct G/S from the BOOLMODE 12 C body.
- `splice_sbox.py` - standalone splice (same logic as run_search.sh).

CPU S-box work is parked.  The remaining multi-fold lever is the Phase B
bitsliced OpenCL kernel (plan.md B1-B6), where the same circuit-level
ideas apply with 3-input LOP3 gates as a bonus.

## Older notes: block S-box, deeper

The 600 s run was still finding improvements at the end (658 -> 657 in
the last minute).  Run:

```bash
git status                       # tree must be clean
sbox/run_search.sh 2 8           # 2 hours, 8 threads
```

Budget options: 30 min (quick check), 2 h (recommended), 8 h overnight.
Expected: 657 -> ~650; the AND stage seems pinned at 244 gates (every
restart converges there), so gains come from XOR sharing only.  If a
run finishes without beating the committed circuit, the script says so
and leaves the best in /tmp/bss_best.txt.

### If the plateau holds

Ideas to extend `block_sbox_search.cpp` (in rough order of value):

1. ILS prefix currently copies only AND-stage choices; record and reuse
   Paar-stage choices too.
2. Accept sideways moves (equal op count, different structure) with a
   small probability - classic plateau escape.
3. Add a second ILS mode seeded from the 2nd-best incumbent for
   diversity.
4. Try threshold XOR windows below 0.6 with the ILS on (pure restarts
   at 0.6 wander, prefix-anchored ones may not).

Do NOT bother with grouped-output synthesis again: measured 8x1 = 2077
ops (see README); recomputation costs far more than the spills it saves.

## Tomorrow: stream S-boxes, re-check

One command, no search binary needed (the 7 circuits are small enough
for Python):

```bash
cd sbox && python3 stream_sbox_synth.py --rounds 20 --emit
```

Compares the source circuits against the canonical truth tables
(also a regression check for hand edits), re-minimizes with 20
randomized restarts, and prints ready-to-paste functions if anything
beats 154 word-ops.  Today's 8-round run found 153 but it was within
noise; only splice if it clearly beats 154.

## Tomorrow: re-benchmark on the M2 Pro (manual, Apple side)

The scheduling + 657-op changes should also help NEON (32 registers,
so scheduling matters less; op count matters the same).  Re-run on the
Mac:

```bash
make -j8 && ./aycwabtu -b -S neon -p 1   # compare vs 21.6 Mcw/s baseline
```

## Housekeeping before starting

- Push the 4 local commits (`74922fe`, `ce298cb`, `27b8250`, `e12a23c`)
  or rebase first - `run_search.sh` refuses a dirty tree anyway.
- The big remaining items after the search campaign: per-batch 2 KB
  memcpy elimination in the block decrypt input path (5.5% of runtime),
  and the Phase B bitsliced OpenCL kernel (multi-fold, plan.md B1-B6).
