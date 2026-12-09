#!/usr/bin/env python3
"""Gate-level synthesis / verification for the 7 CSA stream-cipher S-boxes.

The stream cipher in src/bs_stream.c uses seven 5-input / 2-output
boolean S-boxes (aycw_bs_stream_sbox1..7).  Unlike the block S-box
(sbox/anf_cse.py, where ANF+CSE is a big win), these functions are
OR-heavy with high ANF density - pure ANF+CSE synthesizes WORSE than
the original hand-written expressions (260 vs 172 word-ops).  The
method that works here:

  1. parse the existing C expressions into a gate DAG
     (hash-consing gives free CSE)
  2. fold NOT into binary gates: AND(x,~y) -> BS_ANDN (a single
     vpandn / BIC on every backend; ORN/XNOR/NAND stay 2 ops)
  3. strict local search: gate deletion with consumer relinking +
     neutral op-swap / rewire moves, accepted only while the circuit
     still matches the truth tables exactly
  4. emit ready-to-paste C functions (BS_ANDN was added to all four
     backend headers for this)

Gate cost model (word ops on SSE2/AVX2/NEON):
  AND/ANDN/XOR/OR/NOT = 1;  NOR/XNOR/ORN/NAND = 2;  copies/const = 0.

Truth tables below are the canonical CSA stream S-boxes, extracted from
the original FFdecsa-derived expressions by compiling them scalar-wise;
they are the spec.  Parsing src/bs_stream.c and checking it against
these tables doubles as a regression test for hand edits.

Usage:
  python3 sbox/stream_sbox_synth.py            # verify source + minimize
  python3 sbox/stream_sbox_synth.py --emit     # also print C functions
  python3 sbox/stream_sbox_synth.py --rounds N # search restarts (default 4)
"""
import random
import re
import sys
import os

SRC = os.path.join(os.path.dirname(__file__), "..", "src", "bs_stream.c")
MASK = 0xFFFFFFFF
IN = 5           # inputs a..e
CONST1 = 5       # signal id of the ones constant
NSRC = 6

# ---------------------------------------------------------------- truth tables
# TRUTH[name][m] = (sa, sb) bits for input m = a | b<<1 | c<<2 | d<<3 | e<<4
_TT_GEN = {
    'S1': [16, 17, 16, 1, 1, 16, 17, 0, 0, 16, 17, 1, 1, 0, 0, 17, 0, 16, 16, 1, 17, 0, 1, 17, 17, 16, 16, 1, 0, 17, 1, 0],
    'S2': [17, 1, 16, 0, 0, 16, 17, 1, 1, 17, 17, 0, 16, 1, 0, 16, 17, 0, 17, 16, 0, 1, 0, 17, 1, 0, 16, 1, 17, 16, 16, 1],
    'S3': [16, 1, 16, 17, 1, 0, 17, 16, 0, 1, 17, 0, 16, 17, 1, 0, 1, 16, 17, 0, 0, 1, 16, 17, 17, 0, 0, 17, 1, 16, 16, 1],
    'S4': [17, 1, 0, 17, 16, 0, 1, 0, 1, 16, 16, 0, 17, 1, 16, 17, 1, 0, 16, 1, 17, 16, 0, 16, 0, 17, 17, 16, 1, 0, 17, 1],
    'S5': [16, 0, 17, 1, 0, 17, 17, 16, 0, 1, 16, 0, 1, 17, 16, 1, 16, 1, 0, 17, 16, 17, 1, 0, 17, 0, 17, 1, 0, 16, 1, 16],
    'S6': [0, 0, 1, 16, 16, 17, 16, 1, 1, 1, 16, 17, 17, 0, 0, 17, 16, 16, 17, 0, 0, 1, 1, 17, 17, 1, 0, 17, 16, 16, 1, 0],
    'S7': [0, 17, 17, 1, 16, 1, 0, 16, 17, 0, 0, 16, 16, 17, 1, 1, 1, 16, 0, 16, 17, 1, 1, 0, 0, 17, 1, 17, 17, 0, 16, 16],
}


# ---------------------------------------------------------------- gate model
# unpack the packed (sa<<4 | sb) table into per-entry tuples
TRUTH = {name: [((v >> 4) & 1, v & 1) for v in vals]
         for name, vals in _TT_GEN.items()}

def gate_eval(op, a, b):
    if op == 0: return 0
    if op == 1: return a & b
    if op == 2: return (a & (~b)) & MASK
    if op == 3: return a
    if op == 4: return (~a & b) & MASK
    if op == 5: return b
    if op == 6: return a ^ b
    if op == 7: return a | b
    if op == 8: return (~(a | b)) & MASK
    if op == 9: return (~(a ^ b)) & MASK
    if op == 10: return (~b) & MASK
    if op == 11: return (a | (~b)) & MASK
    if op == 12: return (~a) & MASK
    if op == 13: return ((~a) | b) & MASK
    if op == 14: return (~(a & b)) & MASK
    return MASK

def input_tt(i):
    if i < IN:
        t = 0
        for x in range(32):
            if (x >> i) & 1:
                t |= 1 << x
        return t
    return MASK

# true word-op cost of each gate op on the SIMD backends (SSE2/AVX2/NEON)
OP_COST = [0, 1, 1, 0, 1, 0, 1, 1, 2, 2, 1, 2, 1, 2, 2, 0]

def op_str(op, e1, e2):
    return ["BS_VAL8(00)",
            "BS_AND(%s, %s)" % (e1, e2),
            "BS_ANDN(%s, %s)" % (e1, e2),        # e1 & ~e2
            e1,
            "BS_ANDN(%s, %s)" % (e2, e1),        # ~e1 & e2
            e2,
            "BS_XOR(%s, %s)" % (e1, e2),
            "BS_OR(%s, %s)" % (e1, e2),
            "BS_NOT(BS_OR(%s, %s))" % (e1, e2),
            "BS_NOT(BS_XOR(%s, %s))" % (e1, e2),
            "BS_NOT(%s)" % e2,
            "BS_OR(%s, BS_NOT(%s))" % (e1, e2),
            "BS_NOT(%s)" % e1,
            "BS_OR(BS_NOT(%s), %s)" % (e1, e2),
            "BS_NOT(BS_AND(%s, %s))" % (e1, e2),
            "BS_VAL8(FF)"][op]

class Circuit:
    __slots__ = ("gates", "outs")
    def __init__(self, gates, outs):
        self.gates = gates      # list of (op, i, j), parents < NSRC + position
        self.outs = outs       # two signal ids
    def eval_from(self, t, k):
        t = list(t)
        for x in range(k, len(self.gates)):
            op, i, j = self.gates[x]
            t.append(gate_eval(op, t[i], t[j]))
        return t
    def outputs(self, t=None):
        if t is None:
            t = self.eval_from([input_tt(i) for i in range(NSRC)], 0)
        return t[self.outs[0]], t[self.outs[1]]
    def valid(self, targets, t=None):
        a, b = self.outputs(t)
        return a == targets[0] and b == targets[1]
    def weight(self):
        return sum(OP_COST[op] for op, i, j in self.gates)

def targets_of(name):
    return [sum(TRUTH[name][m][o] << m for m in range(32)) for o in (0, 1)]

# ---------------------------------------------------------------- local search
def try_delete(c, k, targets, rng, tries=60):
    g = c.gates
    n = len(g)
    consumers = [(x, s) for x in range(n) for s in (0, 1)
                 if g[x][1 + s] == NSRC + k]
    consumers += [(None, s) for s in (0, 1) if c.outs[s] == NSRC + k]
    prefix = c.eval_from([input_tt(i) for i in range(NSRC)], 0)[:NSRC + k]
    for _ in range(tries):
        newg = list(g)
        newouts = list(c.outs)
        for x, s in consumers:
            repl = rng.randrange(NSRC + k)
            if x is None:
                newouts[s] = repl
            else:
                op, i, j = newg[x]
                newg[x] = (op, repl, j) if s == 0 else (op, i, repl)
        del newg[k]
        for x in range(k, len(newg)):
            op, i, j = newg[x]
            i = i - 1 if i > NSRC + k else i
            j = j - 1 if j > NSRC + k else j
            newg[x] = (op, i, j)
        newouts = [o - 1 if o > NSRC + k else o for o in newouts]
        c2 = Circuit(newg, newouts)
        if c2.valid(targets):
            return c2
    return None

def neutral_pass(c, targets, rng, budget=400):
    changed = False
    for _ in range(budget):
        n = len(c.gates)
        if n == 0:
            return c, changed
        k = rng.randrange(n)
        op, i, j = c.gates[k]
        kind = rng.random()
        if kind < 0.34:
            op2 = rng.randrange(16)
        elif kind < 0.67:
            op2, i, j = op, rng.randrange(NSRC + k), j
        else:
            op2, i, j = op, i, rng.randrange(NSRC + k)
        if (op2, i, j) == c.gates[k]:
            continue
        prefix = c.eval_from([input_tt(x) for x in range(NSRC)], 0)[:NSRC + k]
        c2 = Circuit(list(c.gates), list(c.outs))
        c2.gates[k] = (op2, i, j)
        if c2.valid(targets, c2.eval_from(prefix, k)):
            c = c2
            changed = True
    return c, changed

def minimize(seed, targets, rng):
    c = seed
    while True:
        k = len(c.gates) - 1
        deleted = False
        while k >= 0:
            c2 = try_delete(c, k, targets, rng)
            if c2 is not None:
                c = c2
                deleted = True
                k = min(k, len(c.gates))
            k -= 1
        if not deleted:
            c, ch = neutral_pass(c, targets, rng)
            found = False
            k = len(c.gates) - 1
            while k >= 0:
                c3 = try_delete(c, k, targets, rng, tries=25)
                if c3 is not None:
                    c = c3
                    found = True
                    k = min(k, len(c.gates))
                k -= 1
            if not ch and not found:
                return c

# ---------------------------------------------------------------- C parsing
def parse_sbox(n):
    """Parse aycw_bs_stream_sbox<n>() from src/bs_stream.c into a gate DAG."""
    src = open(SRC).read()
    m = re.search(r"aycw_bs_stream_sbox%d\(dvbcsa_bs_word_t \*fa.*?\n\}" % n, src, re.S)
    body = re.sub(r"/\*.*?\*/", "", m.group(0), flags=re.S)

    gates = []
    htab = {}
    named = {}

    def canon(op, a, b, comm):
        if comm and a > b:
            a, b = b, a
        return (op, a, b)

    def emit(op, a, b, comm):
        key = canon(op, a, b, comm)
        if key in htab:
            return htab[key]
        gates.append(key)
        sid = NSRC + len(gates) - 1
        htab[key] = sid
        return sid

    def mk(op, a, b):
        na, sa = a
        nb, sb = b
        if op == 1:      # AND
            if nb:
                return emit(2, sa, sb, False)
            if na:
                return emit(4, sa, sb, False)
            return emit(1, sa, sb, True)
        if op == 7:      # OR
            if nb:
                return emit(11, sa, sb, False)
            if na:
                return emit(13, sa, sb, False)
            return emit(7, sa, sb, True)
        if op == 6:      # XOR
            if na and nb:
                return emit(6, sa, sb, True)
            if na or nb:
                return emit(9, sa, sb, True)
            return emit(6, sa, sb, True)
        raise ValueError(op)

    s = body
    def parse_expr(i):
        i = skip_ws(i)
        m = re.match(r"BS_NOT\s*\(", s[i:])
        if m:
            j = i + m.end()
            (neg, sid), j = parse_expr(j)
            j = skip_ws(j)
            assert s[j] == ")"
            return (not neg, sid), j + 1
        m = re.match(r"BS_(XOR|OR|AND)\s*\(", s[i:])
        if m:
            j = i + m.end()
            a, j = parse_expr(j)
            j = skip_ws(j)
            assert s[j] == ","
            b, j = parse_expr(j + 1)
            j = skip_ws(j)
            assert s[j] == ")"
            return (False, mk({"XOR": 6, "OR": 7, "AND": 1}[m.group(1)], a, b)), j + 1
        m = re.match(r"BS_VAL8\s*\(\s*FF\s*\)", s[i:])
        if m:
            return (False, CONST1), i + m.end()
        m = re.match(r"BS_ANDN\s*\(", s[i:])
        if m:
            j = i + m.end()
            a, j = parse_expr(j)
            j = skip_ws(j)
            assert s[j] == ","
            b, j = parse_expr(j + 1)
            j = skip_ws(j)
            assert s[j] == ")"
            return (False, emit(2, a[1], b[1], False)), j + 1
        m = re.match(r"\(\s*\*(f[a-e])\s*\)|\*(f[a-e])", s[i:])
        if m:
            g = m.group(1) or m.group(2)
            return (False, "abcde".index(g[1])), i + m.end()
        m = re.match(r"\(\s*\*(sa|sb)\s*\)|\*(sa|sb)", s[i:])
        if m:
            g = m.group(1) or m.group(2)
            return (False, named["*" + g]), i + m.end()
        m = re.match(r"(tmp\d|t\d+)", s[i:])
        if m:
            return (False, named[m.group(1)]), i + m.end()
        raise SyntaxError("token at %r" % s[i:i + 30])

    def skip_ws(i):
        while i < len(s) and s[i] in " \t\r\n":
            i += 1
        return i

    outs = []
    for m in re.finditer(r"(tmp\d|t\d+|\*sa|\*sb)\s*=\s*", body):
        (neg, sid), _ = parse_expr(m.end())
        tgt = m.group(1)
        if neg:
            sid = mk(6, (False, sid), (False, CONST1))
        named[tgt] = sid
        if tgt.startswith("*s"):
            outs.append(sid)
    assert len(outs) == 2
    return Circuit(gates, outs)

# ---------------------------------------------------------------- main
def emit_c(name, c):
    var = ["(*fa)", "(*fb)", "(*fc)", "(*fd)", "(*fe)", "BS_VAL8(FF)"]
    def ex(sid):
        return var[sid] if sid < NSRC else "t%d" % (sid - NSRC)
    n = int(name[1:])
    print("static AYCW_INLINE void aycw_bs_stream_sbox%d(dvbcsa_bs_word_t *fa, dvbcsa_bs_word_t *fb," % n)
    print("               dvbcsa_bs_word_t *fc,")
    print("               dvbcsa_bs_word_t *fd,")
    print("               dvbcsa_bs_word_t *fe,")
    print("               dvbcsa_bs_word_t *sa, dvbcsa_bs_word_t *sb)")
    print("{")
    decl = ", ".join("t%d" % k for k in range(len(c.gates)))
    if decl:
        print("  dvbcsa_bs_word_t %s;" % decl)
    for k, (op, i, j) in enumerate(c.gates):
        print("  t%d = %s;" % (k, op_str(op, ex(i), ex(j))))
    print("  *sa = %s;" % ex(c.outs[0]))
    print("  *sb = %s;" % ex(c.outs[1]))
    print("}")

def main():
    rounds = 4
    do_emit = "--emit" in sys.argv
    if "--rounds" in sys.argv:
        rounds = int(sys.argv[sys.argv.index("--rounds") + 1])
    rng = random.Random(2026)
    cur_total = best_total = 0
    best = {}
    for n in range(1, 8):
        name = "S%d" % n
        targets = targets_of(name)
        c0 = parse_sbox(n)
        if not c0.valid(targets):
            print("%s: MISMATCH vs canonical truth table - src/bs_stream.c is wrong!" % name)
            return 1
        b = c0
        for _ in range(rounds):
            c = minimize(c0, targets, rng)
            if c.weight() < b.weight():
                b = c
        assert b.valid(targets)
        best[name] = b
        cur_total += c0.weight()
        best_total += b.weight()
        print("%s: source %d word-ops -> minimized %d word-ops (verified)" %
              (name, c0.weight(), b.weight()))
    print("totals: source %d, minimized %d" % (cur_total, best_total))
    if do_emit:
        print("")
        for name in sorted(best):
            print("")
            emit_c(name, best[name])
    return 0

if __name__ == "__main__":
    sys.exit(main())
