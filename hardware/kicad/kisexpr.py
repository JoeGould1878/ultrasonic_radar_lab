"""Minimal KiCad S-expression reader/writer for the symbol library.

Why: KiCad 9's library files are multi-line and tab-indented, so MC2's regex
extraction (spectrum_visualiser hardware/kicad/gen_kicad_sch.py, written for
KiCad 7's one-line style) no longer matches. This parses the library into
nested lists so a symbol can be copied whole and its pin positions read.

Atoms: quoted strings become Q (a str subclass), everything else plain str.
Written by Claude (Anthropic) for Joe Gould, 3 Dec 2026. No code adapted.
"""
import os

LIBDIR = os.environ.get("KICAD_SYMBOL_DIR", "/usr/share/kicad/symbols")


class Q(str):
    """A quoted string atom."""


def parse(text):
    out, stack, i, n = [], [], 0, len(text)
    cur = out
    while i < n:
        c = text[i]
        if c == "(":
            new = []
            cur.append(new)
            stack.append(cur)
            cur = new
            i += 1
        elif c == ")":
            cur = stack.pop()
            i += 1
        elif c.isspace():
            i += 1
        elif c == '"':
            j, buf = i + 1, []
            while text[j] != '"':
                if text[j] == "\\":
                    buf.append(text[j:j + 2])
                    j += 2
                else:
                    buf.append(text[j])
                    j += 1
            cur.append(Q("".join(buf)))
            i = j + 1
        else:
            j = i
            while j < n and not text[j].isspace() and text[j] not in '()"':
                j += 1
            cur.append(text[i:j])
            i = j
    return out[0]


def dump(x, ind=0):
    if isinstance(x, Q):
        return '"' + x + '"'
    if isinstance(x, str):
        return x
    pad = "\t" * ind
    if all(not isinstance(e, list) for e in x):
        return "(" + " ".join(dump(e) for e in x) + ")"
    parts = [dump(e) for e in x if not isinstance(e, list)]
    s = "(" + " ".join(parts)
    for e in x:
        if isinstance(e, list):
            s += "\n" + pad + "\t" + dump(e, ind + 1)
    return s + "\n" + pad + ")"


def find(x, head):
    """Child lists of x whose first atom is head."""
    return [e for e in x if isinstance(e, list) and e and e[0] == head]


_libs = {}


def lib_symbol(lib, name):
    if lib not in _libs:
        _libs[lib] = parse(open(os.path.join(LIBDIR, lib + ".kicad_sym")).read())
    for s in find(_libs[lib], "symbol"):
        if s[1] == name:
            if find(s, "extends"):
                raise SystemExit(f"{lib}:{name} is a derived symbol; not handled")
            return s
    raise SystemExit(f"{lib}:{name} not in {LIBDIR}")


def embedded(lib_id):
    """The library symbol renamed 'Lib:Name', ready for the schematic's lib_symbols."""
    lib, name = lib_id.split(":")
    s = [e for e in lib_symbol(lib, name)]
    s[1] = Q(lib_id)
    return s


def pins(lib_id):
    """{(unit, number): (x, y)} in library coordinates (y up). Unit 0 = all units."""
    lib, name = lib_id.split(":")
    out = {}
    for sub in find(lib_symbol(lib, name), "symbol"):
        unit = int(sub[1].rsplit("_", 2)[1])
        for p in find(sub, "pin"):
            at = find(p, "at")[0]
            num = find(p, "number")[0][1]
            out[(unit, str(num))] = (float(at[1]), float(at[2]))
    return out
