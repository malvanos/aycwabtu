#!/usr/bin/env python3
"""Peak-liveness gate-order optimizer for the bitsliced CSA block S-box.

The circuit searches (sbox/block_sbox_search.cpp etc.) minimize the
2-input op COUNT; whether a smaller circuit is actually FASTER depends on
the gate ORDER the emitter produces.  AVX2 has 16 YMM registers while the
S-box body needs ~220 simultaneously-live vector values, so the schedule
decides how much spill traffic the compiler must generate: what matters is
how far above the register count the live curve pushes, and for how long.

This tool replaces anf_cse.py's greedy kill-first scheduler as the emitter
of the scheduled BOOLMODE 12 body.  It loads a G/S circuit, verifies it
against the S-box truth table, builds the full DAG (shared gates +
per-output XOR chains) and searches for a topological gate order that
minimizes peak liveness (primary) and the live-count integral, i.e. the
sum of live values over the schedule (tie-break).

The liveness metric is bit-exbit compatible with
anf_cse.peak_liveness_of, which counts, at each step, the emitted gate
indices s whose signal-id-s still has remaining uses: an object g is live
over the interval [position of gate g, last use of signal id g).  All
historical numbers (committed 657-op circuit ~220, the 656-op kill-first
schedule 225) are in this metric; every result produced here is
cross-checked against anf_cse.peak_liveness_of.  For context the tool
also reports the "true" producer-based liveness (a signal live from its
producing gate to its last consuming gate), which is what a register
allocator actually sees.

Strategies:
  1. baselines: anf_cse.schedule kill-first, tie_last True and False
  2. list scheduling with alternative tie-break scoring (minimize the
     resulting live count after emission, operand-death preference,
     output-fanout preference, latest/earliest created, ...)
  3. simulated annealing over topological orders: moves are gate
     relocations within the dependency slack window (adjacent swaps of
     independent gates are the special case), with INCREMENTAL liveness
     bookkeeping (interval birth/death + delta + histogram); a bookkeeping
     bug shows up as a mismatch in the periodic from-scratch checks
  4. randomized-tie greedy restarts (multiprocess, keep best)

The best order is emitted with anf_cse.emit_scheduled_bitslice.  Like
anf_cse.py, the body contains the leading
'dvbcsa_bs_word_t all1 = BS_VAL8(ff);' line exactly once;
sbox/splice_sbox.py strips exactly one such line when splicing.

anf_cse.py and splice_sbox.py are used as-is (imported, never modified).

Usage:  python3 schedule_opt.py <gs_file> [--emit-best PATH]
            [--emit-top N] [--budget-seconds S] [--jobs J] [--seed N]
"""
import argparse
import math
import os
import random
import sys
import time
from bisect import insort

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import anf_cse                      # noqa: E402  (import-safe: main() guarded)

REGS = 16            # AVX2 YMM register count (spill threshold for reporting)
SA_PEAK_W = 30000    # SA scalar cost weight of peak vs integral (search only;
                     # candidate ranking is strictly lexicographic (peak, integral))


# ---------------------------------------------------------------- loading
def load_gs(path):
    """Parse a block_sbox_search.cpp G/S circuit file (same remapping as
    anf_cse.py --from-search: ids 0..7 inputs, 8 -> const ones (-1),
    9+k -> gate k -> signal id 8+k)."""
    remap = {i: i for i in range(8)}
    remap[8] = -1
    signals = []
    out_sets = [[] for _ in range(8)]
    for line in open(path):
        p = line.split()
        if not p or p[0] == "#":
            continue
        if p[0] == "G":
            w = 8 + len(signals)
            signals.append((p[1], remap[int(p[2])], remap[int(p[3])], w))
            remap[9 + len(signals) - 1] = w
        elif p[0] == "S":
            out_sets[int(p[1])] = [remap[int(x)] for x in p[2:]]
    return signals, [set(t) for t in out_sets]


# ---------------------------------------------------------------- DAG
class Dag:
    """Gate-index view of the full DAG.

    cons_sid[x]  : gate indices consuming signal id x (anf_cse's consumers
                   dict, occurrences counted with multiplicity) - drives
                   the anf_cse-compatible liveness metric.
    consumers[g] : gate indices consuming the OUTPUT of gate g - drives
                   the "true" producer-based liveness reported for context.
    """

    def __init__(self, gates):
        self.gates = gates
        self.n = n = len(gates)
        self.gate_of = {w: i for i, (_, _, _, w) in enumerate(gates)}
        self.opands = [(a, b) for (_, a, b, _) in gates]
        self.cons_sid = {}
        for i, (a, b) in enumerate(self.opands):
            self.cons_sid.setdefault(a, []).append(i)
            self.cons_sid.setdefault(b, []).append(i)
        self.consumers = [[] for _ in range(n)]
        for i, (a, b) in enumerate(self.opands):
            for x in (a, b):
                if not anf_cse._is_leaf(x):
                    self.consumers[self.gate_of[x]].append(i)
        self.deps = []
        self.deps_set = []
        for a, b in self.opands:
            d = [self.gate_of[x] for x in (a, b) if not anf_cse._is_leaf(x)]
            self.deps.append(d)
            self.deps_set.append(frozenset(d))
        self.consumers_set = [frozenset(c) for c in self.consumers]


def valid_order(dag, seq):
    """True iff seq is a permutation of gate indices in topological order."""
    n = dag.n
    if len(seq) != n:
        return False
    seen = bytearray(n)
    count = 0
    for g in seq:
        for d in dag.deps_set[g]:
            if not seen[d]:
                return False
        if seen[g]:
            return False
        seen[g] = 1
        count += 1
    return count == n


def _profile(dag, seq, consumers):
    """Interval-sweep (peak, integral, spill) of liveness over an order,
    where object g is live from its gate's position to its last consumer
    position (consumers = by gate output, or by signal id)."""
    n = dag.n
    pos = [0] * n
    for t, g in enumerate(seq):
        pos[g] = t
    delta = [0] * (n + 1)
    for g in range(n):
        b = pos[g]
        d = b
        for c in consumers(g):
            if pos[c] > d:
                d = pos[c]
        delta[b] += 1
        delta[d] -= 1
    peak = integral = spill = 0
    run = 8
    for t in range(n):
        run += delta[t]
        if run > peak:
            peak = run
        integral += run
        if run > REGS:
            spill += run - REGS
    return peak, integral, spill


def evaluate(dag, seq):
    """(peak, integral, spill), bit-exact with anf_cse.peak_liveness_of:
    object g (gate index) is live in [pos of gate g, last use of signal
    id g) - 8 inputs are always live.  Integral = sum of live values over
    the schedule, spill = slot-time above the AVX2 register count."""
    return _profile(dag, seq, lambda g: dag.cons_sid.get(g, ()))


def evaluate_true(dag, seq):
    """True producer-based liveness (what a register allocator sees):
    signal of gate g is live from pos[g] to the last consumer of g's
    output.  Reported for context, not the search objective."""
    return _profile(dag, seq, lambda g: dag.consumers[g])


# ---------------------------------------------------------------- scheduler
class Scheduler:
    """A topological order with incremental peak/integral/spill bookkeeping
    for the anf_cse-compatible liveness metric.

    Moves are relocations of one gate within its dependency slack window
    (adjacent swaps of independent gates are the |p-q|=1 case); all
    affected intervals and the live-count profile are updated
    incrementally, with a histogram for cheap peak maintenance.  Every
    move can be rolled back; check() re-derives (peak, integral, spill)
    from scratch and must match exactly.
    """

    def __init__(self, dag, seq):
        assert valid_order(dag, seq), "initial order is not topological"
        self.dag = dag
        n = dag.n
        self.seq = list(seq)
        self.pos = [0] * n
        for t, g in enumerate(self.seq):
            self.pos[g] = t
        self.birth = [0] * n
        self.death = [0] * n
        delta = self.delta = [0] * (n + 1)
        cons_sid = dag.cons_sid
        for g in range(n):
            b = self.pos[g]
            d = b
            for c in cons_sid.get(g, ()):
                cp = self.pos[c]
                if cp > d:
                    d = cp
            self.birth[g] = b
            self.death[g] = d
            delta[b] += 1
            delta[d] -= 1
        profile = self.profile = [0] * n
        hist = self.hist = [0] * (n + 16)
        run = 8
        peak = integral = spill = 0
        for t in range(n):
            run += delta[t]
            profile[t] = run
            hist[run] += 1
            integral += run
            if run > peak:
                peak = run
            if run > REGS:
                spill += run - REGS
        self.peak = peak
        self.integral = integral
        self.spill = spill

    # ---- one relocation (caller must have checked topological validity) ----
    def move(self, g, q):
        """Relocate gate g to position q (shifts the gates in between).
        Returns a rollback context."""
        dag = self.dag
        n = dag.n
        pos = self.pos
        seq = self.seq
        delta = self.delta
        p = pos[g]
        lo, hi = (p, q) if p < q else (q, p)
        wgates = seq[lo:hi + 1]
        # touched interval objects: window gates (birth moves) and the
        # signal ids consumed by window gates (their last use may move)
        touched = set(wgates)
        opands = dag.opands
        for h in wgates:
            a, b = opands[h]
            if 0 <= a < n:
                touched.add(a)
            if 0 <= b < n:
                touched.add(b)
        snap = [(s, self.birth[s], self.death[s]) for s in touched]
        oint = self.integral
        osp = self.spill
        opeak = self.peak
        prof = self.profile
        prof_old = prof[lo:hi + 1]
        # shift positions
        if q > p:
            for t in range(p + 1, q + 1):
                h = seq[t]
                seq[t - 1] = h
                pos[h] = t - 1
            seq[q] = g
        else:
            for t in range(p - 1, q - 1, -1):
                h = seq[t]
                seq[t + 1] = h
                pos[h] = t + 1
            seq[q] = g
        pos[g] = q
        # recompute touched intervals
        cons_sid = dag.cons_sid
        birth = self.birth
        death = self.death
        for s in touched:
            nb = pos[s]
            nd = nb
            for c in cons_sid.get(s, ()):
                cp = pos[c]
                if cp > nd:
                    nd = cp
            ob = birth[s]
            od = death[s]
            if ob != nb or od != nd:
                delta[ob] -= 1
                delta[od] += 1
                delta[nb] += 1
                delta[nd] -= 1
                birth[s] = nb
                death[s] = nd
        # recompute profile window (all changed delta entries lie in [lo, hi])
        hist = self.hist
        run = prof[lo - 1] if lo > 0 else 8
        integral = self.integral
        spill = self.spill
        newlocal = 0
        for t in range(lo, hi + 1):
            run += delta[t]
            old = prof[t]
            if old != run:
                hist[old] -= 1
                hist[run] += 1
                prof[t] = run
                integral += run - old
                if old > REGS:
                    spill -= old - REGS
                if run > REGS:
                    spill += run - REGS
            if run > newlocal:
                newlocal = run
        self.integral = integral
        self.spill = spill
        pk = self.peak
        if newlocal > pk:
            self.peak = newlocal
        elif hist[pk] == 0:
            while hist[pk] == 0:
                pk -= 1
            self.peak = pk
        return (g, p, q, snap, prof_old, lo, hi, oint, osp, opeak)

    def rollback(self, ctx):
        g, p, q, snap, prof_old, lo, hi, oint, osp, opeak = ctx
        seq = self.seq
        pos = self.pos
        delta = self.delta
        # reverse shift
        if q > p:
            for t in range(q - 1, p - 1, -1):
                h = seq[t]
                seq[t + 1] = h
                pos[h] = t + 1
            seq[p] = g
        else:
            for t in range(q + 1, p + 1):
                h = seq[t]
                seq[t - 1] = h
                pos[h] = t - 1
            seq[p] = g
        pos[g] = p
        # restore intervals
        birth = self.birth
        death = self.death
        for s, ob, od in snap:
            nb = birth[s]
            nd = death[s]
            if nb != ob or nd != od:
                delta[nb] -= 1
                delta[nd] += 1
                delta[ob] += 1
                delta[od] -= 1
                birth[s] = ob
                death[s] = od
        # restore profile window
        prof = self.profile
        hist = self.hist
        for t in range(lo, hi + 1):
            new = prof[t]
            old = prof_old[t - lo]
            if new != old:
                hist[new] -= 1
                hist[old] += 1
                prof[t] = old
        self.integral = oint
        self.spill = osp
        self.peak = opeak

    def check(self):
        """Re-derive everything from scratch; raise on any drift."""
        pk, itg, sp = evaluate(self.dag, self.seq)
        assert valid_order(self.dag, self.seq), "order became non-topological"
        assert pk == self.peak, f"peak drift: {self.peak} != {pk}"
        assert itg == self.integral, f"integral drift: {self.integral} != {itg}"
        assert sp == self.spill, f"spill drift: {self.spill} != {sp}"


# ---------------------------------------------------------------- greedy
# scoring components (maximized): k = kills (operands at last use),
# m = kills - (1 if output is used later else 0)  [= minimize live after],
# r = -sum of remaining uses of operands, f = output fanout,
# L = latest-created, E = earliest-created
VARIANTS = {
    "kill/rem/early": ("k", "r", "E"),
    "kill/rem/late": ("k", "r", "L"),
    "minlive/rem/early": ("m", "r", "E"),
    "minlive/rem/late": ("m", "r", "L"),
    "minlive/kill/late": ("m", "k", "r", "L"),
    "minlive/kill/early": ("m", "k", "r", "E"),
    "kill/fan/rem/late": ("k", "f", "r", "L"),
    "kill/fan/rem/early": ("k", "f", "r", "E"),
    "minlive/fan/rem/late": ("m", "f", "r", "L"),
    "fan/rem/early": ("f", "r", "E"),
    "rem/kill/early": ("r", "k", "E"),
}
VARIANT_NAMES = sorted(VARIANTS)


def greedy(dag, variant, rng=None, band=False):
    """List scheduling.  variant = tuple of scoring components (see VARIANTS).
    With rng: choose uniformly among candidates tied on the full score key
    (or on the first component only if band=True).  The ready list is kept
    in gate-index order, so rng=None reproduces anf_cse.schedule exactly
    for the matching variants."""
    spec = VARIANTS[variant]
    n = dag.n
    indeg = [len(s) for s in dag.deps_set]
    rem = [len(c) for c in dag.consumers]   # remaining uses of gate outputs
    ready = [g for g in range(n) if indeg[g] == 0]
    opands = dag.opands
    gate_of = dag.gate_of
    consumers = dag.consumers
    deps_set = dag.deps_set
    leaf = anf_cse._is_leaf
    order = []
    while ready:
        bestk = None
        bestg = -1
        pool = None
        bestf = None
        fpool = None
        for g in ready:
            a, b = opands[g]
            xa = -1 if leaf(a) else gate_of[a]
            xb = -1 if leaf(b) else gate_of[b]
            kills = 0
            rs = 0
            if xa >= 0:
                if rem[xa] == 1:
                    kills += 1
                rs += rem[xa]
            if xb >= 0:
                if rem[xb] == 1:
                    kills += 1
                rs += rem[xb]
            if rng is not None and band:
                if spec[0] == "k":
                    f = kills
                elif spec[0] == "m":
                    f = kills - (1 if consumers[g] else 0)
                elif spec[0] == "r":
                    f = -rs
                elif spec[0] == "f":
                    f = len(consumers[g])
                else:
                    f = g
                if bestf is None or f > bestf:
                    bestf = f
                    fpool = [g]
                elif f == bestf:
                    fpool.append(g)
                continue
            ml = kills - (1 if consumers[g] else 0)
            key = []
            for c in spec:
                if c == "k":
                    key.append(kills)
                elif c == "m":
                    key.append(ml)
                elif c == "r":
                    key.append(-rs)
                elif c == "f":
                    key.append(len(consumers[g]))
                elif c == "L":
                    key.append(g)
                else:
                    key.append(-g)
            kt = tuple(key)
            if bestk is None or kt > bestk:
                bestk = kt
                bestg = g
                pool = [g]
            elif kt == bestk:
                pool.append(g)
        if rng is not None:
            g = rng.choice(fpool if band else pool)
        else:
            g = bestg
        order.append(g)
        ready.remove(g)
        a, b = opands[g]
        if not leaf(a):
            rem[gate_of[a]] -= 1
        if not leaf(b):
            rem[gate_of[b]] -= 1
        for c in dag.consumers_set[g]:
            indeg[c] -= 1
            if indeg[c] == 0:
                insort(ready, c)
    return order


# ---------------------------------------------------------------- annealing
OFFSETS = (1, -1, 1, -1, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6,
           8, -8, 11, -11, 16, -16, 22, -22, 32, -32, 48, -48)


def anneal(dag, seq0, rng, seconds, t0, t1, label="", verbose=True):
    """Simulated annealing over topological orders.  Scalar objective:
    SA_PEAK_W * peak + integral; the returned best is ranked strictly
    lexicographically by (peak, integral)."""
    if seconds <= 0:
        seq = list(seq0)
        pk, itg, _ = evaluate(dag, seq)
        return seq, pk, itg, 0, 0
    st = Scheduler(dag, seq0)
    n = dag.n
    end = time.time() + seconds
    t_start = time.time()
    cur = SA_PEAK_W * st.peak + st.integral
    best = (st.peak, st.integral)
    best_seq = list(st.seq)
    seq = st.seq
    csof = dag.consumers_set
    dsof = dag.deps_set
    noff = len(OFFSETS)
    randrange = rng.randrange
    random_ = rng.random
    exp = math.exp
    tried = accepted = improved = 0
    last_check = 0
    last_msg = t_start
    while True:
        now = time.time()
        if now >= end:
            break
        frac = (now - t_start) / seconds
        T = t0 * (t1 / t0) ** frac
        for _ in range(256):
            p = randrange(n)
            q = p + OFFSETS[randrange(noff)]
            if q < 0 or q >= n:
                continue
            g = seq[p]
            if q > p:
                if any(h in csof[g] for h in seq[p + 1:q + 1]):
                    continue
            else:
                if any(h in dsof[g] for h in seq[q:p]):
                    continue
            ctx = st.move(g, q)
            tried += 1
            new = SA_PEAK_W * st.peak + st.integral
            d = new - cur
            if d <= 0 or random_() < exp(-d / T):
                accepted += 1
                cur = new
                cand = (st.peak, st.integral)
                if cand < best:
                    best = cand
                    best_seq = st.seq[:]
                    improved += 1
            else:
                st.rollback(ctx)
        if tried - last_check >= 150000:
            last_check = tried
            st.check()
        now = time.time()
        if verbose and now - last_msg >= 20:
            last_msg = now
            print(f"    [{label}] t={now - t_start:5.0f}s T={T:9.0f} "
                  f"cur {st.peak}/{st.integral} best {best[0]}/{best[1]} "
                  f"moves {tried} acc {accepted}")
    st.check()
    if verbose:
        print(f"    [{label}] done: best {best[0]}/{best[1]} "
              f"({tried} moves, {accepted} accepted, {improved} improvements)")
    return best_seq, best[0], best[1], tried, accepted


# ---------------------------------------------------------------- mp worker
_DAG = None


def _mp_greedy(bundle):
    """One bundle of randomized-tie greedy restarts in a worker process."""
    seed, runs = bundle
    rng = random.Random(seed * 2654435761 % (2 ** 31))
    dag = _DAG
    out = []
    for _ in range(runs):
        name = VARIANT_NAMES[rng.randrange(len(VARIANT_NAMES))]
        band = rng.random() < 0.6
        order = greedy(dag, name, rng=rng, band=band)
        pk, itg, sp = evaluate(dag, order)
        out.append((pk, itg, sp, order))
    return out


# ---------------------------------------------------------------- main
def main(argv=None):
    ap = argparse.ArgumentParser(
        description="peak-liveness gate-order optimizer for the bitsliced "
                    "CSA block S-box")
    ap.add_argument("gs_file", help="G/S circuit file (block_sbox_search format)")
    ap.add_argument("--emit-best", default="/tmp/anf_cse_scheduled.inc",
                    help="path for the best scheduled BOOLMODE 12 body")
    ap.add_argument("--emit-top", type=int, default=3, metavar="N",
                    help="also emit the top N distinct orders as "
                         "--emit-best + '.1', '.2', ...")
    ap.add_argument("--budget-seconds", type=float, default=300,
                    help="wall-clock budget for the search phase")
    ap.add_argument("--jobs", type=int, default=4,
                    help="worker processes for randomized greedy restarts")
    ap.add_argument("--sa-seeds", type=int, default=4,
                    help="number of annealing runs (one per best distinct seed order)")
    ap.add_argument("--seed", type=int, default=20261209)
    args = ap.parse_args(argv)

    t_all = time.time()
    tbl = anf_cse.parse_sbox()
    signals, out_sigs = load_gs(args.gs_file)
    bad = anf_cse.verify(tbl, signals, out_sigs)
    if bad:
        print(f"FAIL: {args.gs_file} does not match the S-box truth table "
              f"({bad} mismatches)")
        return 1
    gates, out_final = anf_cse.build_full_dag(signals, out_sigs)
    dag = Dag(gates)
    n = dag.n
    nand = sum(1 for g in gates if g[0] == "AND")
    print(f"circuit : {args.gs_file}")
    print(f"          {n} 2-input ops in full DAG "
          f"({nand} AND + {n - nand} XOR), verified vs truth table")

    # pool: order tuple -> (peak, integral, spill) in the anf_cse metric
    pool = {}

    def add(seq):
        k = tuple(seq)
        v = evaluate(dag, seq)
        pool.setdefault(k, v)
        return v

    report = []

    # ---- reference: synthesis order
    ident = list(range(n))
    pk, itg, sp = add(ident)
    assert pk == anf_cse.peak_liveness_of(gates, ident)
    tpk, _, _ = evaluate_true(dag, ident)
    report.append(("synthesis (identity) order [reference]", pk, itg, sp, tpk))

    # ---- 1. baselines: anf_cse greedy kill-first
    base_orders = {}
    for tl in (True, False):
        order, pk2 = anf_cse.schedule(gates, tie_last=tl)
        pk, itg, sp = add(order)
        assert pk == pk2 == anf_cse.peak_liveness_of(gates, order)
        base_orders[tl] = order
        tpk, _, _ = evaluate_true(dag, order)
        report.append((f"baseline greedy kill-first tie_last={tl}",
                        pk, itg, sp, tpk))

    # ---- 2. list scheduling variants
    for name in VARIANT_NAMES:
        order = greedy(dag, name)
        pk, itg, sp = add(order)
        if name == "kill/rem/early":
            assert order == base_orders[True], \
                "greedy('kill/rem/early') diverged from anf_cse tie_last=True"
        if name == "kill/rem/late":
            assert order == base_orders[False], \
                "greedy('kill/rem/late') diverged from anf_cse tie_last=False"
        tpk, _, _ = evaluate_true(dag, order)
        report.append((f"list sched variant {name}", pk, itg, sp, tpk))

    t_search = time.time()

    # ---- 4. randomized-tie greedy restarts (multiprocess)
    rg_wall = min(45.0, max(5.0, args.budget_seconds * 0.12))
    rg_end = time.time() + rg_wall
    n_rg = 0
    rg_best = None
    print(f"randomized greedy restarts: {rg_wall:.0f}s wall x "
          f"{args.jobs} jobs ...")
    done = False
    if args.jobs > 1 and rg_wall >= 5:
        try:
            import multiprocessing as mp
            global _DAG
            _DAG = dag
            ctx = mp.get_context("fork")
            with ctx.Pool(processes=args.jobs) as mpool:
                bundles = ((s, 6) for s in range(1 << 30))
                for res in mpool.imap_unordered(_mp_greedy, bundles,
                                                chunksize=1):
                    for pk, itg, sp, order in res:
                        add(order)
                        n_rg += 1
                        if rg_best is None or (pk, itg, sp) < rg_best:
                            rg_best = (pk, itg, sp)
                            rg_best_seq = order
                    if time.time() >= rg_end:
                        mpool.terminate()
                        break
            done = True
        except Exception as exc:                     # pragma: no cover
            print(f"  multiprocessing failed ({exc}); single-process fallback")
    if not done:
        rng = random.Random(args.seed)
        rg_best_seq = None
        while time.time() < rg_end:
            name = VARIANT_NAMES[rng.randrange(len(VARIANT_NAMES))]
            band = rng.random() < 0.6
            order = greedy(dag, name, rng=rng, band=band)
            pk, itg, sp = add(order)
            n_rg += 1
            if rg_best is None or (pk, itg, sp) < rg_best:
                rg_best = (pk, itg, sp)
                rg_best_seq = order
    tpk, _, _ = evaluate_true(dag, rg_best_seq)
    report.append((f"randomized greedy restarts ({n_rg} runs)",
                   *rg_best, tpk))

    # ---- 3. simulated annealing
    def ranked_pool():
        return sorted(pool.items(), key=lambda kv: kv[1])

    seeds = [list(k) for k, _ in ranked_pool()[:max(1, args.sa_seeds)]]
    sa_total = args.budget_seconds - (time.time() - t_search)
    if sa_total < 5:
        sa_total = 5
    per_seed = sa_total * 0.55 / len(seeds)
    polish_wall = sa_total * 0.40
    print(f"simulated annealing: {len(seeds)} seeds x {per_seed:.0f}s + "
          f"{polish_wall:.0f}s polish ...")
    for i, seed_seq in enumerate(seeds):
        init = pool[tuple(seed_seq)]
        rng = random.Random(args.seed + 1000 + i)
        best_seq, pk, itg, tried, acc = anneal(
            dag, seed_seq, rng, per_seed, t0=8000.0, t1=150.0,
            label=f"sa-seed{i + 1}")
        v = add(best_seq)
        assert (v[0], v[1]) == (pk, itg)
        tpk, _, _ = evaluate_true(dag, best_seq)
        report.append((f"simulated annealing seed {i + 1} "
                       f"(init peak/int {init[0]}/{init[1]})",
                       *v, tpk))

    # polish from the global best (two rounds, cooler each time)
    gk, gv = ranked_pool()[0]
    for r, frac in ((0, 0.6), (1, 0.4)):
        gk, gv = ranked_pool()[0]
        rng = random.Random(args.seed + 99991 + r)
        best_seq, pk, itg, tried, acc = anneal(
            dag, list(gk), rng, polish_wall * frac,
            t0=600.0 - 200.0 * r, t1=50.0 - 15.0 * r,
            label=f"polish{r + 1}")
        v = add(best_seq)
        assert (v[0], v[1]) == (pk, itg)
        tpk, _, _ = evaluate_true(dag, best_seq)
        report.append((f"polish hill-descent round {r + 1} "
                       f"(init peak/int {gv[0]}/{gv[1]})", *v, tpk))

    # ---- report
    print()
    w = 58
    print(f"{'strategy':<{w}}{'peak':>6}{'integ':>8}{'spill':>8}"
          f"{'truepk':>8}")
    for name, pk, itg, sp, tpk in report:
        print(f"{name:<{w}}{pk:>6}{itg:>8}{sp:>8}{tpk:>8}")
    print()
    ranked = ranked_pool()
    bk, bv = ranked[0]
    btrue, _, _ = evaluate_true(dag, bk)
    print(f"GLOBAL BEST: peak {bv[0]}  integral {bv[1]}  spill {bv[2]}  "
          f"(true liveness peak {btrue})")

    # ---- emit
    def emit(seq, path):
        seq = list(seq)
        assert valid_order(dag, seq)
        pk, itg, sp = evaluate(dag, seq)
        assert pk == anf_cse.peak_liveness_of(gates, seq), \
            "peak mismatch vs anf_cse.peak_liveness_of"
        tpk, _, _ = evaluate_true(dag, seq)
        body = anf_cse.emit_scheduled_bitslice(gates, seq, out_final)
        assert body.count("      dvbcsa_bs_word_t all1 = BS_VAL8(ff);\n") == 1
        with open(path, "w") as f:
            f.write(body + "\n")
        print(f"emitted {path}: peak {pk}  integral {itg}  spill {sp}  "
              f"true peak {tpk}")

    emit(bk, args.emit_best)
    k = 0
    for key, v in ranked[1:]:
        if k >= args.emit_top:
            break
        k += 1
        emit(key, f"{args.emit_best}.{k}")

    print(f"total wall time: {time.time() - t_all:.1f}s "
          f"(search budget {args.budget_seconds:.0f}s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
