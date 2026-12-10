#!/usr/bin/env python3
"""Reconstruct the G/S circuit file of the BOOLMODE 12 region in
src/bs_block_ab.c (scheduled C source -> G/S format for anf_cse.py
--from-search / schedule_opt.py).

Every line in the region is either
    dvbcsa_bs_word_t s_N = BS_(AND|XOR)(<leaf>, <leaf>);
    out[b] = BS_(AND|XOR)(<leaf>, <leaf>);
    out[b] = BS_VAL8(00);
    out[b] = <leaf>;
with <leaf> = in[i] | all1 | s_N.  Gates are renumbered 9+k in file order
(which is a valid topological order); outputs become single-id S lines
(the emitted chain gates are already materialized as gates).
"""
import re
import sys

root = sys.argv[1] if len(sys.argv) > 1 else "."
src = open(f"{root}/src/bs_block_ab.c").read()
start = src.index("#elif BOOLMODE==12")
end = src.index("#else", start)
region = src[start:end]

gate_re = re.compile(
    r"(?:dvbcsa_bs_word_t\s+s_(\d+)|out\[(\d)\])\s*=\s*"
    r"BS_(AND|XOR)\(([^;]+)\);")
val_re = re.compile(r"out\[(\d)\]\s*=\s*BS_VAL8\(00\);")
leaf_re = re.compile(r"in\[(\d)\]|all1|s_(\d+)")

gates = []                      # (op, a, b) with ids: 0..7 in, 8 all1, 9+k gate
remap = {}                      # original s_N -> new id
out_final = {}                  # bit -> new id or None

def leaf_id(tok):
    tok = tok.strip()
    m = re.fullmatch(r"in\[(\d)\]", tok)
    if m:
        return int(m.group(1))
    if tok == "all1":
        return 8
    m = re.fullmatch(r"s_(\d+)", tok)
    if m:
        return remap[m.group(1)]
    raise ValueError(f"bad leaf {tok!r}")

def split_args(s):
    depth, args, cur = 0, [], ""
    for ch in s:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            args.append(cur)
            cur = ""
        else:
            cur += ch
    args.append(cur)
    return args

nops = 0
for line in region.splitlines():
    line = line.strip()
    if not line:
        continue
    m = gate_re.search(line)
    if m:
        a, b = [leaf_id(x) for x in split_args(m.group(4))]
        nid = 9 + len(gates)
        gates.append((m.group(3), a, b))
        if m.group(1) is not None:
            remap[m.group(1)] = nid
        else:
            out_final[int(m.group(2))] = nid
        nops += 1
        continue
    m = val_re.search(line)
    if m:
        out_final[int(m.group(1))] = None
        continue
    if line.startswith("out["):
        m = re.fullmatch(r"out\[(\d)\]\s*=\s*(.+);", line)
        out_final[int(m.group(1))] = leaf_id(m.group(2))
        continue
    if line.startswith("/*") or line.startswith("*") or line.startswith("//"):
        continue
    if line.startswith("dvbcsa_bs_word_t"):
        raise ValueError(f"unparsed decl: {line}")

print(f"reconstructed {nops} gates, {sum(v is not None for v in out_final.values())}"
      f" of 8 outputs driven")
print(f"# ops {nops}")
for op, a, b in gates:
    print(f"G {op} {a} {b}")
for bit in range(8):
    fid = out_final.get(bit)
    if fid is None:
        print(f"S {bit}")
    else:
        print(f"S {bit} {fid}")
