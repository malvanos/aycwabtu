#!/usr/bin/env python3
"""ANF + common-subexpression sharing synthesis for the CSA block S-box.

Alternative to the qm.py/qm2bs.pl pipeline (which minimizes 2-level AND/OR
covers - see run.sh).  A bitsliced S-box wants the *cheapest shared circuit*
over 2-input AND/XOR, which is a different problem:

  1. Exact algebraic normal form (Reed-Muller / Moebius transform) of each
     output bit.  Across all 8 outputs the ANF contains 1024 monomial
     occurrences but only ~253 DISTINCT monomials - the bulk of the win is
     computing each distinct monomial once and sharing it.
  2. Greedy AND-stage sharing (Boyar-Peralta style): repeatedly extract the
     input pair contained in the most (fanout-weighted) remaining monomials
     as a new shared signal, until every monomial is a single signal.
  3. Paar-style XOR-stage sharing: each output is a XOR of shared signals;
     repeatedly extract the signal PAIR co-occurring in the most outputs
     as a new shared XOR, which saves (k-1) ops when used in k outputs.

The result is verified against all 256 S-box entries and emitted as:
  * a scalar C file (self-verifying, prints a mismatch count)
  * a BS_AND/BS_XOR macro body for src/bs_block_ab.c (BOOLMODE 12)

Usage:  python3 anf_cse.py [--emit-bitslice]
"""
import random
import re
import sys
import time
from collections import Counter

HERE = __file__


# ---------------------------------------------------------------- tables
def parse_sbox():
    src = open(HERE.replace("anf_cse.py", "csablocksbox2bool.c")).read()
    tbl = [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]{2}", src)][:256]
    assert len(tbl) == 256 and tbl[0] == 0x3A, "sbox table parse failed"
    return tbl


def anf_of_bit(tbl, bit):
    """Moebius transform: f(x) = XOR_{m subset of x} g[m].
    Returns list of monomials (as bitmasks over input vars) with g[m]=1."""
    f = [(tbl[x] >> bit) & 1 for x in range(256)]
    g = f[:]
    for i in range(8):
        for x in range(256):
            if x & (1 << i):
                g[x] ^= g[x ^ (1 << i)]
    return [m for m in range(256) if g[m]]


# ---------------------------------------------------------------- synthesis
def synth_monos(monos_per_out, rng=None):
    """Boyar-Peralta AND stage + Paar XOR stage.  With rng set, both greedy
    choices are made randomly among near-max candidates (randomized
    restarts explore better sharing than the single deterministic run)."""
    fan = Counter()                     # distinct monomial -> #outputs using it
    for o in monos_per_out:
        fan.update(set(o))

    CONST = -1
    # working state: each distinct monomial = frozenset of signal ids
    sig_vars = {}                        # signal id -> frozenset of input vars
    signals = []                         # created shared signals: (op, a, b)
    next_id = 8
    for v in range(8):
        sig_vars[v] = frozenset([v])
    sig_vars[CONST] = frozenset()

    work = {}                            # monomial mask -> frozenset signal ids
    for m in fan:
        if m == 0:
            work[m] = frozenset([CONST])
        else:
            work[m] = frozenset([v for v in range(8) if m & (1 << v)])

    and_count = 0
    while True:
        # weighted pair frequency
        freq = Counter()
        for m, sigs in work.items():
            if len(sigs) < 2:
                continue
            w = fan[m]
            sigs = sorted(sigs)
            for i in range(len(sigs)):
                for j in range(i + 1, len(sigs)):
                    freq[(sigs[i], sigs[j])] += w
        if not freq:
            break
        maxw = max(freq.values())
        if rng is None:
            (u, v), _ = freq.most_common(1)[0]
        else:
            cands = [p for p, w in freq.items() if w == maxw]
            (u, v) = rng.choice(cands)
        w_id = next_id; next_id += 1
        sig_vars[w_id] = sig_vars[u] | sig_vars[v]
        signals.append(("AND", u, v, w_id))
        and_count += 1
        for m, sigs in work.items():
            if u in sigs and v in sigs:
                work[m] = (sigs - {u, v}) | {w_id}
        # some monomials may now be single signals -> done

    # per-output linear combinations over available signals
    out_sigs = []
    for o in monos_per_out:
        s = set()
        for m in o:
            s |= work[m]
        out_sigs.append(s)

    # Paar XOR sharing
    xor_count = 0
    while True:
        co = Counter()
        for s in out_sigs:
            ss = sorted(s)
            for i in range(len(ss)):
                for j in range(i + 1, len(ss)):
                    co[(ss[i], ss[j])] += 1
        if not co:
            break
        maxk = max(co.values())
        if maxk < 2:
            break
        if rng is None:
            (a, b), k = co.most_common(1)[0]
        else:
            cands = [p for p, k in co.items() if k == maxk]
            (a, b) = rng.choice(cands)
        t = next_id; next_id += 1
        signals.append(("XOR", a, b, t))
        xor_count += 1
        for s in out_sigs:
            if a in s and b in s:
                s.discard(a); s.discard(b); s.add(t)

    # remaining per-output chains
    for s in out_sigs:
        xor_count += max(0, len(s) - 1)

    return signals, out_sigs, and_count, xor_count, next_id



def synth(tbl):
    monos_per_out = [anf_of_bit(tbl, b) for b in range(8)]
    return synth_monos(monos_per_out)

# ---------------------------------------------------------------- verify
def verify(tbl, signals, out_sigs):
    tt = {i: _tt_of_var(i) for i in range(8)}
    tt[-1] = (1 << 256) - 1              # constant 1
    n = 8
    for op, a, b, w in signals:
        ta, tb = tt[a], tt[b]
        tt[w] = (ta & tb) if op == "AND" else (ta ^ tb)
    bad = 0
    for bit in range(8):
        got = 0
        for s in out_sigs[bit]:
            got ^= tt[s]
        for x in range(256):
            if ((got >> x) & 1) != ((tbl[x] >> bit) & 1):
                bad += 1
    return bad


def _tt_of_var(v):
    t = 0
    for x in range(256):
        if x & (1 << v):
            t |= 1 << x
    return t


# ---------------------------------------------------------------- scheduling
def build_full_dag(signals, out_sigs):
    """signals + per-output XOR chain gates as explicit DAG nodes.
    Returns (gates, out_final) where out_final[bit] is the signal id of the
    output value (or None for constant zero)."""
    gates = list(signals)
    nid = max(w for _, _, _, w in gates) + 1
    out_final = {}
    for bit in range(8):
        terms = sorted(out_sigs[bit])
        if not terms:
            out_final[bit] = None
            continue
        cur = terms[0]
        for t in terms[1:]:
            gates.append(("XOR", cur, t, nid))
            nid += 1
            cur = nid - 1
        out_final[bit] = cur
    return gates, out_final


def _is_leaf(s):
    return s < 8 or s == -1


def schedule(gates, tie_last=True):
    """Kill-first greedy DAG scheduling to minimize simultaneous live
    values (the 666-op circuit needs far more intermediates than there are
    vector registers; statement order drives the compiler's spill count).

    At each step pick the ready gate that
      1. kills the most operands (their last use),
      2. whose operands have the fewest total remaining uses (close to
         death),
      3. that was created latest (deeper in the DAG -> shorter distance
         to its consumers).  tie_last=False prefers the earliest-created
         (shallow lattice nodes first), which often schedules better on
         randomized-restart circuits.
    Returns (order, peak_live) with order = list of gate indices."""
    n = len(gates)
    gate_of = {w: i for i, (_, _, _, w) in enumerate(gates)}
    consumers = {}
    for i, (_, a, b, _) in enumerate(gates):
        for x in (a, b):
            consumers.setdefault(x, []).append(i)
    remaining = {x: len(v) for x, v in consumers.items()}
    computed = set()
    order = []
    peak = 0
    while len(order) < n:
        ready = [i for i in range(n)
                 if i not in computed
                 and (_is_leaf(gates[i][1]) or gate_of[gates[i][1]] in computed)
                 and (_is_leaf(gates[i][2]) or gate_of[gates[i][2]] in computed)]
        assert ready, "DAG has a cycle or bad index"
        best = max(ready, key=lambda i: (
            sum(1 for x in (gates[i][1], gates[i][2])
                if not _is_leaf(x) and remaining[x] == 1),
            -sum(remaining.get(x, 1) for x in (gates[i][1], gates[i][2])
                 if not _is_leaf(x)),
            -i if tie_last else i))
        order.append(best)
        computed.add(best)
        for x in (gates[best][1], gates[best][2]):
            if x in remaining:
                remaining[x] -= 1
        live = 8 + sum(1 for s in computed if remaining.get(s, 0) > 0)
        if live > peak:
            peak = live
    return order, peak


def peak_liveness_of(gates, order):
    consumers = {}
    for i, (_, a, b, _) in enumerate(gates):
        for x in (a, b):
            consumers.setdefault(x, []).append(i)
    remaining = {x: len(v) for x, v in consumers.items()}
    peak = 0
    for i in order:
        for x in (gates[i][1], gates[i][2]):
            if x in remaining:
                remaining[x] -= 1
        computed = set(order[:order.index(i) + 1])
        live = 8 + sum(1 for s in computed if remaining.get(s, 0) > 0)
        if live > peak:
            peak = live
    return peak


def emit_scheduled_bitslice(gates, order, out_final):
    """BOOLMODE 12 body with gates emitted in scheduled order."""
    lines = ["      dvbcsa_bs_word_t all1 = BS_VAL8(ff);"]
    final_of = {w: bit for bit, w in
                ((b, out_final[b]) for b in range(8)) if w is not None}
    for i in order:
        op, a, b, w = gates[i]
        mop = "BS_AND" if op == "AND" else "BS_XOR"
        e = f"{mop}({_expr(a, None)}, {_expr(b, None)})"
        if w in final_of:
            lines.append(f"      out[{final_of[w]}] = {e};")
        else:
            lines.append(f"      dvbcsa_bs_word_t s_{w} = {e};")
    for bit in range(8):
        if out_final[bit] is None:
            lines.append(f"      out[{bit}] = BS_VAL8(00);")
    return "\n".join(lines)


# ---------------------------------------------------------------- emit
def emit_scalar(signals, out_sigs, path):
    lines = ["#include <stdio.h>", "typedef int batch;", ""]
    lines.append("int main(void) {")
    lines.append("    int i, bad = 0;")
    lines.append("    static const unsigned char sbox[256] = {")
    tbl = parse_sbox()
    for i in range(0, 256, 16):
        lines.append("        " + ", ".join(f"0x{v:02x}" for v in tbl[i:i+16]) + ",")
    lines.append("    };")
    lines.append("    for (i = 0; i < 256; i++) {")
    lines.append("        batch b_0 = i & 1, b_1 = (i>>1)&1, b_2 = (i>>2)&1, b_3 = (i>>3)&1;")
    lines.append("        batch b_4 = (i>>4)&1, b_5 = (i>>5)&1, b_6 = (i>>6)&1, b_7 = (i>>7)&1;")
    lines.append("        batch all1 = -1;")
    for op, a, b, w in signals:
        ea = _expr(a, "b_")
        eb = _expr(b, "b_")
        lines.append(f"        batch s_{w} = ({ea}) {'&' if op=='AND' else '^'} ({eb});")
    for bit in range(8):
        terms = [_expr(s, "b_") if s != -1 else "all1" for s in sorted(out_sigs[bit])]
        # XOR-reduce
        if not terms:
            e = "0"
        else:
            e = terms[0]
            for t in terms[1:]:
                e = f"({e} ^ {t})"
        lines.append(f"        batch out_{bit} = {e};")
    lines.append("        int r = ((out_7&1)<<7)|((out_6&1)<<6)|((out_5&1)<<5)|((out_4&1)<<4)"
                 "|((out_3&1)<<3)|((out_2&1)<<2)|((out_1&1)<<1)|(out_0&1);")
    lines.append("        if (r != sbox[i]) { bad++;"
                 " printf(\"%02x: got %02x want %02x\\n\", i, r, sbox[i]); }")
    lines.append("    }")
    lines.append('    printf("%s (%d mismatches)\\n", bad ? "FAIL" : "all 256 match", bad);')
    lines.append("    return bad != 0;")
    lines.append("}")
    open(path, "w").write("\n".join(lines) + "\n")


def emit_bitslice(signals, out_sigs):
    """Body for aycw_block_sbox() in src/bs_block_ab.c (BOOLMODE 12)."""
    decls, code = [], []
    decls.append("      dvbcsa_bs_word_t all1 = BS_VAL8(ff);")
    for op, a, b, w in signals:
        ea = _expr(a, None)
        eb = _expr(b, None)
        mop = "BS_AND" if op == "AND" else "BS_XOR"
        decls.append(f"      dvbcsa_bs_word_t s_{w} = {mop}({ea}, {eb});")
    for bit in range(8):
        terms = ["all1" if s == -1 else f"in[{s}]" if s < 8 else f"s_{s}"
                 for s in sorted(out_sigs[bit])]
        if not terms:
            code.append(f"      out[{bit}] = BS_VAL8(00);")
        else:
            e = terms[0]
            for t in terms[1:]:
                e = f"BS_XOR({e}, {t})"
            code.append(f"      out[{bit}] = {e};")
    return "\n".join(decls + code)


def _expr(s, prefix):
    if s == -1:
        return "all1"
    if s < 8:
        return f"in[{s}]" if prefix is None else f"b_{s}"
    return f"s_{s}"


# ---------------------------------------------------------------- main
def main():
    tbl = parse_sbox()
    signals, out_sigs, ands, xors, nid = synth(tbl)
    bad = verify(tbl, signals, out_sigs)
    total = ands + xors
    print(f"AND gates : {ands}")
    print(f"XOR gates : {xors}")
    print(f"TOTAL     : {total} 2-input ops  (Diett BOOLMODE 1: 1881)")
    print(f"verify    : {'PASS - all 256 outputs match' if bad==0 else f'FAIL - {bad} mismatches'}")

    emit_scalar(signals, out_sigs, "/tmp/anf_cse_scalar.c")
    print("emitted /tmp/anf_cse_scalar.c (scalar self-verifying C)")

    if "--emit-bitslice" in sys.argv:
        body = emit_bitslice(signals, out_sigs)
        open("/tmp/anf_cse_bitslice.inc", "w").write(body + "\n")
        print("emitted /tmp/anf_cse_bitslice.inc (BS_AND/BS_XOR body for bs_block_ab.c)")

    if "--emit-scheduled" in sys.argv or "--search" not in sys.argv:
        gates, out_final = build_full_dag(signals, out_sigs)
        order, peak = schedule(gates)
        orig_peak = peak_liveness_of(gates, list(range(len(gates))))
        print(f"peak live values: synthesis order {orig_peak}, scheduled {peak}")
        body = emit_scheduled_bitslice(gates, order, out_final)
        open("/tmp/anf_cse_scheduled.inc", "w").write(body + "\n")
        print(f"emitted /tmp/anf_cse_scheduled.inc ({len(gates)} ops, kill-first order)")

    if "--search" in sys.argv:
        n = int(sys.argv[sys.argv.index("--search") + 1])
        rng = random.Random(20261209)
        monos = [anf_of_bit(tbl, b) for b in range(8)]
        best = (ands + xors, signals, out_sigs)
        t0 = time.time()
        for i in range(n):
            mp = [list(o) for o in monos]
            sg, os_, a2, x2, _ = synth_monos(mp, rng)
            if verify(tbl, sg, os_) != 0:
                continue
            tot = a2 + x2
            if tot < best[0]:
                best = (tot, sg, os_)
                print(f"  restart {i}: {a2} AND + {x2} XOR = {tot} ops (new best)")
            if (i + 1) % 20 == 0:
                print(f"  ... {i + 1}/{n} restarts, best {best[0]} ops, "
                      f"{time.time() - t0:.0f}s")
        tot, sg, os_ = best
        a2 = sum(1 for g in sg if g[0] == "AND")
        x2 = tot - a2
        print(f"search result: best {tot} ops ({a2} AND + {x2} XOR) "
              f"vs deterministic 666")
        if tot < ands + xors:
            gates, out_final = build_full_dag(sg, os_)
            o1, p1 = schedule(gates, tie_last=True)
            o2, p2 = schedule(gates, tie_last=False)
            order, peak = (o1, p1) if p1 <= p2 else (o2, p2)
            assert verify(tbl, sg, os_) == 0
            body = emit_scheduled_bitslice(gates, order, out_final)
            open("/tmp/anf_cse_scheduled.inc", "w").write(body + "\n")
            print(f"emitted /tmp/anf_cse_scheduled.inc from best circuit "
                  f"({len(gates)} ops, scheduled peak {peak})")
    if "--from-search" in sys.argv:
        # load a circuit emitted by sbox/block_sbox_search.cpp, verify it
        # against the S-box truth table, schedule and emit BOOLMODE 12 body.
        # C ids: 0..7 = inputs, 8 = const ones, 9+k = gate k.
        path = sys.argv[sys.argv.index("--from-search") + 1]
        remap = {i: i for i in range(8)}
        remap[8] = -1
        signals_s = []
        out_sets = [[] for _ in range(8)]
        for line in open(path):
            p = line.split()
            if not p or p[0] == "#":
                continue
            if p[0] == "G":
                w = 8 + len(signals_s)
                signals_s.append((p[1], remap[int(p[2])], remap[int(p[3])], w))
                remap[9 + len(signals_s) - 1] = w
            elif p[0] == "S":
                out_sets[int(p[1])] = [remap[int(x)] for x in p[2:]]
        out_sigs2 = [set(t) for t in out_sets]
        bad2 = verify(tbl, signals_s, out_sigs2)
        if bad2:
            print(f"from-search: FAIL - {bad2} mismatches vs truth table")
            return 1
        print(f"from-search: {len(signals_s)} shared gates verified")
        gd, out_final = build_full_dag(signals_s, out_sigs2)
        o1, p1 = schedule(gd, tie_last=True)
        o2, p2 = schedule(gd, tie_last=False)
        order, peak = (o1, p1) if p1 <= p2 else (o2, p2)
        body = emit_scheduled_bitslice(gd, order, out_final)
        open("/tmp/anf_cse_scheduled.inc", "w").write(body + "\n")
        print(f"emitted /tmp/anf_cse_scheduled.inc ({len(gd)} ops incl. "
              f"chains, scheduled peak {peak})")
        return 0

    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
