#!/usr/bin/env python3
"""Measure and check the US -> EU address shifts used by scripts/tj_region.py and src/tj_region.h.

  python -I scripts/region_map.py derive US.ELF EU.ELF   print the shift table
  python -I scripts/region_map.py check  US.ELF EU.ELF   check every address the port uses

derive pairs the two EBOOTs' function descriptors in order (same program, same link order) and
every pointer-looking word of their data segments, then prints the runs of equal shift.

check collects the guest addresses written in the port (TJ_ADDR(...) in src/ and the ps3recomp
patches, lifter-style tokens in the post-lift scripts) and compares the US bytes at each one with
the EU bytes at its translated address: the same instruction (opcode and registers; address
operands may differ) or the same data. Run it after adding a hand-written address.
"""
import collections
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.environ["TJ_REGION"] = "EU"
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import tj_region  # noqa: E402


class Elf:
    def __init__(self, path):
        self.d = open(path, "rb").read()
        self.entry, phoff = struct.unpack_from(">QQ", self.d, 0x18)
        size, count = struct.unpack_from(">HH", self.d, 0x36)
        # (type, flags, file offset, vaddr, file size, memory size)
        self.segs = [tuple(struct.unpack_from(">IIQQQQQQ", self.d, phoff + i * size)[j] for j in (0, 1, 2, 3, 5, 6))
                     for i in range(count)]

    def read(self, va, n):
        for kind, flags, off, sva, fsz, _ in self.segs:
            if kind == 1 and sva <= va and va + n <= sva + fsz:
                return self.d[off + va - sva: off + va - sva + n]
        return None

    def u32(self, va):
        b = self.read(va, 4)
        return None if b is None else struct.unpack(">I", b)[0]


def runs(pairs):
    out = []
    for a, d in sorted(pairs):
        if out and out[-1][2] == d:
            out[-1][1] = a
        else:
            out.append([a, a, d])
    return out


def derive(us, eu):
    toc = us.u32(us.entry + 4)
    if eu.u32(eu.entry + 4) != toc:
        sys.exit("the TOC moved: this table format can't describe it")

    def descriptors(e):
        found = []
        for kind, flags, off, va, fsz, _ in e.segs:
            if kind == 1 and fsz and not flags & 1:
                for k in range(0, fsz - 7, 4):
                    if struct.unpack_from(">I", e.d, off + k + 4)[0] == toc:
                        found.append(struct.unpack_from(">I", e.d, off + k)[0])
        return found

    fu, fe = descriptors(us), descriptors(eu)
    if len(fu) != len(fe):
        sys.exit(f"{len(fu)} US vs {len(fe)} EU function descriptors: pair them another way")
    print("code (function starts):")
    for lo, hi, d in runs(zip(fu, (b - a for a, b in zip(fu, fe)))):
        print(f"  {lo:#010x}..{hi:#010x}  {d:+#x}")
    votes = collections.defaultdict(collections.Counter)
    for su, se in zip(us.segs, eu.segs):
        if su[0] == 1 and su[4]:
            for k in range(0, min(su[4], se[4]) - 3, 4):
                a = struct.unpack_from(">I", us.d, su[2] + k)[0]
                b = struct.unpack_from(">I", eu.d, se[2] + k)[0]
                if a != b and 0x10000 <= a < 0x400000 and abs(b - a) < 0x1000:
                    votes[a][b - a] += 1
    print("data (pointer targets, runs with at least 20 references):")
    for lo, hi, d in runs((a, c.most_common(1)[0][0]) for a, c in votes.items()):
        refs = sum(sum(votes[a].values()) for a in votes if lo <= a <= hi)
        if refs >= 20:
            print(f"  {lo:#010x}..{hi:#010x}  {d:+#x}  ({refs} refs)")


SOURCES = ("scripts/post_lift.py", "scripts/restore_gcm_reference_wait.py", "scripts/gen_stubs.py",
           "scripts/fix_import_slots.py", "scripts/loader_result_trace.py", "scripts/depth_emit_trace.py")
MANIFESTS = ("scripts/vector_compare_record.json",)  # entries[].pc and entries[].signature[0]


def used_addresses():
    found = collections.defaultdict(set)
    for base in ("src", "patches"):
        for dirpath, _, files in os.walk(os.path.join(ROOT, base)):
            for f in files:
                p = os.path.join(dirpath, f)
                for m in re.finditer(r"TJ_ADDR\((0x[0-9A-Fa-f]+)", open(p, encoding="utf-8", errors="replace").read()):
                    found[int(m.group(1), 16)].add(os.path.relpath(p, ROOT))
    for rel in SOURCES:
        text = open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace").read()
        for m in re.finditer(r"(?<![0-9A-Za-z_])(?:0x|func_|loc_|\")(00[0-9A-F]{6})(?![0-9A-Za-z_])", text):
            x = int(m.group(1), 16)
            if 0x10000 <= x < 0x400000:
                found[x].add(rel)
    for rel in MANIFESTS:
        import json
        for e in json.load(open(os.path.join(ROOT, rel)))["entries"]:
            for x in (e["pc"], e["signature"][0]):
                found[int(x, 16)].add(rel)
    return found


def check(us, eu):
    bad = 0
    for x, where in sorted(used_addresses().items()):
        try:
            y = tj_region.addr(x)
        except ValueError as e:
            print(f"FAIL {x:#010x}: {e}  [{', '.join(sorted(where))}]")
            bad += 1
            continue
        a, b = us.read(x, 4), eu.read(y, 4)
        if a is None or b is None:
            note = "outside the ELF (bss)" if a is None and b is None else "only in one ELF"
            print(f"{'ok  ' if a is None and b is None else 'FAIL'} {x:#010x} -> {y:#010x}  {note}")
            bad += a is not None or b is not None
            continue
        wa, wb = struct.unpack(">I", a)[0], struct.unpack(">I", b)[0]
        if wa == wb:
            continue
        # Same opcode and register fields: an address operand (branch offset, lis/addi immediate).
        if (wa >> 26) == (wb >> 26) and (wa >> 16) == (wb >> 16) or (wa >> 26) in (16, 18) and (wa >> 26) == (wb >> 26):
            continue
        print(f"FAIL {x:#010x} -> {y:#010x}  US {wa:08X}  EU {wb:08X}  [{', '.join(sorted(where))}]")
        bad += 1
    print(f"{len(used_addresses())} addresses checked, {bad} problems")
    return bad


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in ("derive", "check"):
        sys.exit(__doc__)
    us_elf, eu_elf = Elf(sys.argv[2]), Elf(sys.argv[3])
    if sys.argv[1] == "derive":
        derive(us_elf, eu_elf)
    else:
        sys.exit(1 if check(us_elf, eu_elf) else 0)
