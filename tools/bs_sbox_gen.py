#!/usr/bin/env python3
"""Generate the bitsliced block-sbox circuit for src/aycwabtu_bs.cl.

Phase B (B2): the bitsliced OpenCL block cipher must evaluate the CSA
block S-box with pure ALU ops over the lane words (zero LUTs).  The
proven circuit is src/bs_block_ab.c BOOLMODE 12 - the ANF+CSE circuit
found by sbox/block_sbox_search.cpp (657 2-input ops, 244 AND / 413 XOR,
kill-first gate schedule, peak live 228).  This tool extracts that
circuit body verbatim from the CPU reference and emits it as an OpenCL
function `aycw_bs_block_sbox(bsword *out, const bsword *in)`.

The generated function is spliced into src/aycwabtu_bs.cl inside a
marked region (BEGIN/END GENERATED) - OpenCL programs are compiled from
a source string loaded at runtime and cannot resolve `#include`, so the
checked-in .cl carries the generated body directly (same spirit as the
checked-in tools/fused_tables.inc: the build never runs Python).

The generated body only uses: in[0..7], out[0..7], `all1`, s_* temporaries
and the BS_AND / BS_XOR word-layer macros, so it is word-width agnostic
(uint / ulong / uint4 lanes) and compiles unchanged for all three
AYCWABTU_BS_LANES settings.

Usage:
  python3 tools/bs_sbox_gen.py               regenerate the region in
                                            src/aycwabtu_bs.cl
  python3 tools/bs_sbox_gen.py --verify-only re-extract from bs_block_ab.c
                                            and compare against the region
"""
from __future__ import annotations
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
BS_BLOCK_AB = ROOT / "src" / "bs_block_ab.c"
KERNEL = ROOT / "src" / "aycwabtu_bs.cl"

BEGIN = "/* ==== BEGIN GENERATED: aycw_bs_block_sbox (tools/bs_sbox_gen.py) ==== */"
END = "/* ==== END GENERATED: aycw_bs_block_sbox ==== */"


def extract_mode12() -> str:
    """Extract the BOOLMODE 12 body from src/bs_block_ab.c.

    The body is the text between `#elif BOOLMODE==12` and the following
    `#else` / `#endif`, with the C word typedef renamed to the OpenCL
    word typedef.  Only `in[i]`, `out[i]`, `all1` and s_* temporaries are
    referenced (verified below).
    """
    src = BS_BLOCK_AB.read_text()
    m = re.search(r"#elif BOOLMODE==12\r?\n(.*?)\r?\n#(?:else|endif)", src, re.DOTALL)
    if not m:
        raise SystemExit("BOOLMODE 12 body not found in src/bs_block_ab.c")
    body = m.group(1)
    # strip the leading explanatory comment lines, keep the circuit
    body = re.sub(r"^/\*.*?\*/", "", body, flags=re.DOTALL).strip("\n")
    body = body.replace("dvbcsa_bs_word_t", "bsword")
    # sanity: only expected identifiers
    ids = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]*", body))
    allowed = {
        "bsword", "in", "out", "all1", "s", "BS_AND", "BS_XOR",
        "BS_OR", "BS_NOT", "BS_VAL8",
    }
    bad = {i for i in ids if i not in allowed and not re.match(r"s_\d+$", i)}
    if bad:
        raise SystemExit(f"unexpected identifiers in BOOLMODE 12 body: {sorted(bad)}")
    return body


def emit_function() -> str:
    body = extract_mode12()
    ands = len(re.findall(r"BS_AND\b", body))
    xors = len(re.findall(r"BS_XOR\b", body))
    lines = [
        BEGIN,
        "/* aycw_bs_block_sbox: 8-bit CSA block S-box, bitsliced.",
        "   Verbatim port of src/bs_block_ab.c BOOLMODE 12 (ANF+CSE,",
        f"   {ands} AND + {xors} XOR = {ands + xors} 2-input word ops per round).",
        "   Word-width agnostic: works for uint / ulong / uint4 lanes. */",
        "static void aycw_bs_block_sbox(bsword *out, const bsword *in)",
        "{",
        "    bsword all1 = BS_VAL8(ff);",
        body,
        "}",
        END,
    ]
    return "\n".join(lines)


def splice(text: str, region: str) -> str:
    if BEGIN not in text or END not in text:
        raise SystemExit("generated region markers not found in src/aycwabtu_bs.cl")
    pre, rest = text.split(BEGIN, 1)
    _, post = rest.split(END, 1)
    return pre + region + post


def main() -> int:
    verify_only = "--verify-only" in sys.argv[1:]
    region = emit_function()
    body = extract_mode12()
    ands = len(re.findall(r"BS_AND\b", body))
    xors = len(re.findall(r"BS_XOR\b", body))
    print(f"BOOLMODE 12 circuit: {ands} AND + {xors} XOR = {ands + xors} word ops")

    if not KERNEL.exists():
        raise SystemExit("src/aycwabtu_bs.cl not found - create it first")

    text = KERNEL.read_text()
    if verify_only:
        if BEGIN not in text:
            print("NO generated region in src/aycwabtu_bs.cl")
            return 1
        cur = text.split(BEGIN, 1)[1].split(END, 1)[0]
        want = region.split(BEGIN, 1)[1].split(END, 1)[0]
        if cur.strip() == want.strip():
            print("verify: PASS - kernel region matches BOOLMODE 12")
            return 0
        print("verify: FAIL - kernel region differs from BOOLMODE 12")
        return 1

    KERNEL.write_text(splice(text, region))
    print(f"spliced generated sbox into {KERNEL}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
