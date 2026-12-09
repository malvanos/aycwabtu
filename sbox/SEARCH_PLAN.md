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

## Tomorrow: block S-box, deeper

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
