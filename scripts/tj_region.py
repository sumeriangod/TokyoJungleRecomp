"""Which Tokyo Jungle release a build is for, and US -> EU guest address translation.

The port's hand-written guest addresses and the post-lift templates are written for the North
American release (NPUA80523 v1.00). The European release (NPEA00275 v1.00) is the same program:
same TOC (0x00359220), same .data/.bss layout, the same 7464 functions in the same order and the
same 18 SPU images, but parts of the code and of the read-only data sit at shifted addresses.
With TJ_REGION=EU in the environment, addr() and tr() apply those shifts; with US (the default)
they return their input unchanged.

The shifts were measured with scripts/region_map.py on the two decrypted EBOOTs; src/tj_region.h
holds the same table for the C/C++ side. Keep the two in step.
"""
import os
import re

REGION = os.environ.get("TJ_REGION", "US").upper()
if REGION not in ("US", "EU"):
    raise SystemExit(f"TJ_REGION must be US or EU, not {REGION!r}")

TITLE_ID = {"US": "NPUA80523", "EU": "NPEA00275"}[REGION]

# (first US address, end US address (exclusive), EU address - US address). Addresses outside every
# range are the same in both releases. The None range is a string pool whose entries move by
# different amounts: no hand-written address may point into it.
EU_SHIFTS = (
    (0x001A1FEC, 0x001CF384, -0x20),
    (0x001CF384, 0x001D3FE4, -0x0C),
    (0x001D3FE4, 0x001ED6E0, +0x08),
    (0x001ED6E0, 0x001ED9C8, -0x0C),
    (0x001ED9C8, 0x001F0848, +0x60),
    (0x001F0848, 0x0029CC60, +0xD0),
    (0x0029CC60, 0x0029D810, None),
    (0x0029D810, 0x002A2878, +0xD0),
    (0x002A2878, 0x00336268, +0x100),
)


# Addresses inside func_001E7404 (the title/menu state machine), which the EU release rewrote in
# many places: its inside doesn't follow EU_SHIFTS, so each address used there is mapped here,
# from an instruction-level alignment of the two functions (region_map.py check verifies them).
EU_EXACT = {
    0x001E9190: 0x001E9184,  # loc_ after the main-menu gate compare
    0x001E93E8: 0x001E9358,  # return address of its bl func_0011FF50 (title input poll)
}


def addr(us):
    """The current region's address for a US guest address."""
    if REGION == "US":
        return us
    if us in EU_EXACT:
        return EU_EXACT[us]
    if 0x001E7404 < us < 0x001ED6E0:
        raise ValueError(f"{us:#010x} is inside func_001E7404, which EU rewrote: add it to EU_EXACT")
    for lo, hi, delta in EU_SHIFTS:
        if lo <= us < hi:
            if delta is None:
                raise ValueError(f"{us:#010x} is in the EU string pool: it has no fixed EU address")
            return us + delta
    return us


# Addresses as the lifter writes them: 0x00XXXXXX, func_00XXXXXX, loc_00XXXXXX (8 upper-case hex
# digits), or a bare 8-digit key such as "0024DDC0".
_TOKEN = re.compile(r"(?<![0-9A-Za-z_])(0x|func_|loc_)?(00[0-9A-F]{6})(?![0-9A-Za-z_])")


def tr(value):
    """value with every lifter-style address shifted to the current region.

    Works on str, bytes, and lists, tuples, sets and dicts (keys too) of them; anything else is
    returned unchanged. A bare 8-digit token is only taken as an address when it is the whole
    string (dict keys like "0024DDC0"), so numbers inside code text stay as they are."""
    if REGION == "US":
        return value
    if isinstance(value, str):
        if re.fullmatch(r"00[0-9A-F]{6}", value):
            return f"{addr(int(value, 16)):08X}"
        return _TOKEN.sub(lambda m: m.group(0) if not m.group(1)
                          else f"{m.group(1)}{addr(int(m.group(2), 16)):08X}", value)
    if isinstance(value, bytes):
        return tr(value.decode("latin-1")).encode("latin-1")
    if isinstance(value, dict):
        return {tr(k): tr(v) for k, v in value.items()}
    if isinstance(value, (list, tuple, set, frozenset)):
        return type(value)(tr(v) for v in value)
    return value


def tr_module(namespace):
    """Apply tr() to a module's upper-case constants (call once, e.g. tr_module(globals()))."""
    for name, value in list(namespace.items()):
        if name.isupper() and not name.startswith("_"):
            namespace[name] = tr(value)


if __name__ == "__main__":
    # Self-check: python -I scripts/tj_region.py (with TJ_REGION=EU to test the shifts).
    assert addr(0x00010200) == 0x00010200
    if REGION == "EU":
        assert addr(0x0024DDC0) == 0x0024DE90
        assert addr(0x001AC41C) == 0x001AC3FC
        assert tr("ctx->lr = 0x001F0EBC; func_0017C0E4(ctx);") == "ctx->lr = 0x001F0F8C; func_0017C0E4(ctx);"
        assert tr({"0024DDC0": 1}) == {"0024DE90": 1}
        assert tr(b"goto loc_0025CA88;") == b"goto loc_0025CB58;"
        assert tr("x = 0x200000; y = 0x002B8900;") == "x = 0x200000; y = 0x002B8A00;"
    print(f"tj_region self-check OK ({REGION}, {TITLE_ID})")
